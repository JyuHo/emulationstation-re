#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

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
			auto selectedColorSet = themeColorSets.end();
			auto selectedName = !perSystemSettingName.empty() ? Settings::getInstance()->getString(perSystemSettingName) : Settings::getInstance()->getString(settingName);

			if (!perSystemSettingName.empty() && selectedName.empty())
				selectedName = Settings::getInstance()->getString(settingName);

			for (auto it = themeColorSets.begin(); it != themeColorSets.end() && selectedColorSet == themeColorSets.end(); it++)
				if (it->name == selectedName)
					selectedColorSet = it;

			std::string displayName;
			if (!themeColorSets.empty())
				displayName = themeColorSets.cbegin()->subSetDisplayName;

			std::shared_ptr<OptionListComponent<std::string>> item = std::make_shared<OptionListComponent<std::string>>(mWindow, displayName.empty() ? _(("THEME " + Utils::String::toUpper(subset)).c_str()) : displayName, false);
			item->setTag(!perSystemSettingName.empty() ? perSystemSettingName : settingName);

			std::string defaultName;
			for (auto it = themeColorSets.begin(); it != themeColorSets.end(); it++)
			{
				std::string displayName = it->displayName;

				if (!systemTheme.empty())
				{
					std::string defaultValue = Settings::getInstance()->getString(settingName);
					if (defaultValue.empty())
						defaultValue = system->getTheme()->getDefaultSubSetValue(subset);

					if (it->name == defaultValue)
					{
						defaultName = Utils::String::toUpper(displayName);
						// displayName = displayName + " (" + _("DEFAULT") + ")";
					}
				}

				item->add(displayName, it->name, it == selectedColorSet);
			}

			if (selectedColorSet == themeColorSets.end())
				item->selectFirstItem();

			if (!themeColorSets.empty())
			{
				if (!displayName.empty())
				{
					bool hasApplyToSubset = themeColorSets.cbegin()->appliesTo.size() > 0;

					std::string prefix;

					if (systemTheme.empty())
					{
						for (const auto& subsetName : themeColorSets.cbegin()->appliesTo)
						{
							std::string pfx = theme->getViewDisplayName(subsetName);
							if (!pfx.empty())
							{
								if (prefix.empty())
									prefix = pfx;
								else
								{
									prefix += ", ";
									prefix += pfx;
								}
							}
						}

						prefix = Utils::String::toUpper(prefix);
					}

					if (hasApplyToSubset && !hasApplyToGroup)
					{
						hasApplyToGroup = true;
						themeconfig->addGroup(_("GAMELIST THEME OPTIONS"));
					}
					else if (!hasApplyToSubset && !hasThemeOptionGroup)
					{
						hasThemeOptionGroup = true;
						themeconfig->addGroup(_("THEME OPTIONS"));
					}

					if (displayName == "-" && item->size() <= 1)
					{
						ComponentListRow row;
						row.selectable = false;

						auto font = ThemeData::getMenuTheme()->TextSmall.font;
						auto text = std::make_shared<TextComponent>(mWindow, "", font, 0);
						text->setLineSpacing(1.0f);
						row.addElement(text, true);

						themeconfig->addRow(row);
					}
					else if (!prefix.empty())
						themeconfig->addWithDescription(displayName, prefix, item);
					else if (!defaultName.empty())
						themeconfig->addWithDescription(displayName, _("DEFAULT VALUE") + " : " + defaultName, item);
					else
						themeconfig->addWithLabel(displayName + prefix, item);
				}
				else
				{
					if (!hasThemeOptionGroup)
					{
						hasThemeOptionGroup = true;
						themeconfig->addGroup(_("THEME OPTIONS"));
					}

					themeconfig->addWithLabel(_(("THEME " + Utils::String::toUpper(subset)).c_str()), item);
				}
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
