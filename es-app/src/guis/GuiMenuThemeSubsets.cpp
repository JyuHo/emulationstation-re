#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "es_rust_ui_finish.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

// Theme subset rows (colors, icons, menus and views).
//
// A subset becomes an option list whose entries are the values declared by the theme. Values
// identical to the theme default are saved as an empty string, which is what lets a later theme
// update change the default without touching the user's choice. Subsets that apply to specific
// views are grouped under "gamelist theme options"; the others go to "theme options".

void GuiMenuPages::addThemeSubsetOptions(ThemeConfigurationContext& context)
{
	Window* mWindow = context.window;
	GuiSettings* themeconfig = context.gui;
	SystemData* system = context.system;
	ThemeData* theme = context.theme.get();
	const std::string& systemTheme = context.systemTheme;
	const std::string& viewName = context.viewName;
	const auto& themeSubSets = context.themeSubSets;

	std::map<std::string, ThemeConfigOption> options;

	const auto subsetNames = theme->getSubSetNames(viewName);

	// The subsets with appliesTo come last
	std::vector<uint8_t> hasApplies(subsetNames.size(), 0);
	for (size_t i = 0; i < subsetNames.size(); ++i)
	{
		const auto sets = ThemeData::getSubSet(themeSubSets, subsetNames[i]);
		hasApplies[i] = !sets.empty() && !sets.cbegin()->appliesTo.empty();
	}
	std::vector<size_t> order;
	es_theme_subset_order(hasApplies.data(), hasApplies.size(), &order, [](void* out, size_t place)
	    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
	std::vector<std::string> ordered;
	ordered.reserve(subsetNames.size());
	for (size_t place : order)
		ordered.push_back(subsetNames[place]);

	bool hasThemeOptionGroup = false;
	bool hasApplyToGroup = false;
	for (const std::string& subset : ordered)
	{
		const EsText choice = Utils::RustText::view(subset);
		std::string settingName;
		es_theme_setting(choice, &settingName, Utils::RustText::append);
		std::string perSystemSettingName;
		if (!systemTheme.empty())
			es_theme_system_setting(Utils::RustText::view(systemTheme), choice, &perSystemSettingName, Utils::RustText::append);

		auto themeColorSets = ThemeData::getSubSet(themeSubSets, subset);

		if (themeColorSets.size() > 0)
		{
			std::string labelText;
			const bool labelIsTranslated = es_theme_subset_label(choice, Utils::RustText::view(themeColorSets.cbegin()->subSetDisplayName), &labelText, Utils::RustText::append);
			const std::string rowLabel = labelIsTranslated ? _(labelText.c_str()) : labelText;

			const std::string perSystemSettingValue = !perSystemSettingName.empty() ? Settings::getInstance()->getString(perSystemSettingName) : "";
			const std::string commonSettingValue = Settings::getInstance()->getString(settingName);
			std::vector<std::string> itemNames;
			itemNames.reserve(themeColorSets.size());
			for (const auto& set : themeColorSets)
				itemNames.push_back(set.name);
			const auto nameViews = Utils::RustText::views(itemNames);
			const int32_t selectedIndex = es_theme_subset_choice_index(!perSystemSettingName.empty(), Utils::RustText::view(perSystemSettingValue), Utils::RustText::view(commonSettingValue),
			    { nameViews.data(), nameViews.size() });

			std::shared_ptr<OptionListComponent<std::string>> item = std::make_shared<OptionListComponent<std::string>>(mWindow, rowLabel, false);
			item->setTag(!perSystemSettingName.empty() ? perSystemSettingName : settingName);

			std::string commonSetting, themeDefault;
			if (!systemTheme.empty())
			{
				commonSetting = Settings::getInstance()->getString(settingName);
				if (commonSetting.empty())
					themeDefault = system->getTheme()->getDefaultSubSetValue(subset);
			}

			std::string defaultName;
			for (size_t at = 0; at < themeColorSets.size(); ++at)
			{
				const auto& set = themeColorSets[at];
				const std::string& itemDisplayName = set.displayName;
				if (!systemTheme.empty())
				{
					std::string defaultText;
					if (es_theme_subset_default_name(true, Utils::RustText::view(commonSetting), Utils::RustText::view(themeDefault), Utils::RustText::view(set.name),
					        Utils::RustText::view(itemDisplayName), &defaultText, Utils::RustText::append))
						defaultName = defaultText;
				}
				item->add(itemDisplayName, set.name, static_cast<int32_t>(at) == selectedIndex);
			}

			if (selectedIndex < 0)
				item->selectFirstItem();

			if (!themeColorSets.empty())
			{
				const std::string& displayName = themeColorSets.cbegin()->subSetDisplayName;
				const bool hasDisplayName = !displayName.empty();
				const bool hasApplyToSubset = themeColorSets.cbegin()->appliesTo.size() > 0;
				std::string prefix;
				if (hasDisplayName && systemTheme.empty())
				{
					std::vector<std::string> viewNames;
					for (const auto& subsetName : themeColorSets.cbegin()->appliesTo)
						viewNames.push_back(theme->getViewDisplayName(subsetName));
					const auto viewNameViews = Utils::RustText::views(viewNames);
					es_theme_subset_prefix({ viewNameViews.data(), viewNameViews.size() }, &prefix, Utils::RustText::append);
				}

				const EsThemeSubsetGroup group = es_theme_subset_group(hasDisplayName, hasApplyToSubset, &hasThemeOptionGroup, &hasApplyToGroup);
				if (group == EsThemeSubsetGroup::GamelistThemeOptions)
					themeconfig->addGroup(_("GAMELIST THEME OPTIONS"));
				else if (group == EsThemeSubsetGroup::ThemeOptions)
					themeconfig->addGroup(_("THEME OPTIONS"));

				const EsThemeSubsetRowKind rowKind =
				    es_theme_subset_row_kind(Utils::RustText::view(displayName), Utils::RustText::view(prefix), Utils::RustText::view(defaultName), item->size());
				if (rowKind == EsThemeSubsetRowKind::Spacer)
				{
					ComponentListRow row;
					row.selectable = false;

					auto font = ThemeData::getMenuTheme()->TextSmall.font;
					auto text = std::make_shared<TextComponent>(mWindow, "", font, 0);
					text->setLineSpacing(1.0f);
					row.addElement(text, true);

					themeconfig->addRow(row);
				}
				else if (rowKind == EsThemeSubsetRowKind::Description)
				{
					if (!prefix.empty())
						themeconfig->addWithDescription(rowLabel, prefix, item);
					else
						themeconfig->addWithDescription(rowLabel, _("DEFAULT VALUE") + " : " + defaultName, item);
				}
				else
					themeconfig->addWithLabel(rowLabel, item);
			}

			ThemeConfigOption opt;
			opt.component = item;
			opt.subset = subset;
			opt.defaultSettingName = settingName;
			options[!perSystemSettingName.empty() ? perSystemSettingName : settingName] = opt;
		}
		else
		{
			ThemeConfigOption opt;
			opt.component = nullptr;
			options[!perSystemSettingName.empty() ? perSystemSettingName : settingName] = opt;
		}
	}

	context.options = std::move(options);
}
