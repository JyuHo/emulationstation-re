#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

// Custom feature grouping and submenu summaries.
//
// Features are filtered by availability, grouped by their group tag and inserted in the order
// the definitions declare. A feature that names a submenu becomes a row that opens a smaller
// settings page; its description lists the current value of each item so the group can be read
// without opening it. The cached entry is refreshed when the submenu closes, which keeps the
// summary in sync without rebuilding the parent page.

static std::string getFeatureMenuDescription(const std::string& configName, const VectorEx<CustomFeature>& items)
{
	std::vector<std::vector<EsFeatureSummaryChoice>> choices;
	std::vector<EsFeatureSummaryItem> summary;
	choices.reserve(items.size());
	summary.reserve(items.size());
	for (const auto& item : items)
	{
		auto& itemChoices = choices.emplace_back();
		itemChoices.reserve(item.choices.size());
		for (const auto& choice : item.choices)
			itemChoices.push_back({ Utils::RustText::view(choice.name), Utils::RustText::view(choice.value) });
		summary.push_back({ Utils::RustText::view(pgettext("game_options", item.name.c_str())), Utils::RustText::view(item.value), Utils::RustText::view(item.preset), itemChoices.data(), itemChoices.size() });
	}

	const auto get = [](EsText name, void* out, EsAppend append)
	{
		const std::string value = SystemConf::getInstance()->get(Utils::RustText::text(name));
		append(out, Utils::RustText::view(value).data, value.size());
	};
	const std::string on = _("ON");
	const std::string off = _("OFF");
	std::string description;
	es_feature_summary(Utils::RustText::view(configName), summary.data(), summary.size(), get, Utils::RustText::view(on), Utils::RustText::view(off), &description, Utils::RustText::append);
	return description;
}

void GuiMenuPages::addFeatures(const VectorEx<CustomFeature>& allFeatures, Window* window, GuiSettings* settings, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core, const std::string& defaultGroupName, bool addDefaultGroupOnlyIfNotFirst)
{
	bool firstGroup = true;

	auto features = allFeatures.where([](const auto& x)
	    { return x.isAvailable(); });

	auto groups = features.groupBy([](const auto& x)
	    { return x.group; });
	for (const auto& group : groups)
	{
		settings->removeLastRowIfGroup();

		if (!group.first.empty())
			settings->addGroup(pgettext("game_options", group.first.c_str()));
		else if (!defaultGroupName.empty())
		{
			if (!addDefaultGroupOnlyIfNotFirst || !firstGroup)
				settings->addGroup(defaultGroupName);   // _("DEFAULT GLOBAL SETTINGS")
		}

		firstGroup = false;

		std::set<std::string> processed;

		for (auto feat : group.second)
		{
			if (feat.submenu.empty())
			{
				addFeatureItem(window, settings, feat, configName, system, emulator, core);
				continue;
			}

			if (processed.find(feat.submenu) != processed.cend())
				continue;

			processed.insert(feat.submenu);

			auto items = features.where([feat](const auto& x)
			    { return x.preset != "hidden" && x.submenu == feat.submenu; });
			if (items.size() > 0)
			{
				std::string label = Utils::String::toUpper(pgettext("game_options", feat.submenu.c_str()));
				std::string description = getFeatureMenuDescription(configName, items);

				std::shared_ptr<MultiLineMenuEntry> entry = std::make_shared<MultiLineMenuEntry>(window, label, description, true);

				ComponentListRow row;
				row.addElement(entry, true);

				auto arrow = makeArrow(window);
				if (EsLocale::isRTL())
					arrow->setFlipX(true);
				row.addElement(arrow, false);

				row.makeAcceptInputHandler([window, configName, feat, items, system, emulator, core, settings, entry]
				    {
					GuiSettings* groupSettings = new GuiSettings(window, pgettext("game_options", feat.submenu.c_str()));

					for (const auto& feat : items)
						addFeatureItem(window, groupSettings, feat, configName, system, emulator, core);

					groupSettings->addSaveFunc([settings, entry, configName, items]
					{
						if (entry != nullptr)
						{
							std::string newDesc = getFeatureMenuDescription(configName, items);
							if (newDesc != entry->getDescription())
							{
								entry->setDescription(newDesc);
								settings->updateSize();
							}
						}
					});

					window->pushGui(groupSettings); });

				settings->addRow(row);
			}
		}
	}
}
