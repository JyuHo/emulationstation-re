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

namespace
{
	struct FeatureLayoutPage
	{
		Window* window;
		GuiSettings* settings;
		const std::string* configName;
		const std::string* system;
		const std::string* emulator;
		const std::string* core;
		const VectorEx<CustomFeature>* features;
	};

	void addFeatureLayoutRow(void* context, const EsFeatureLayoutRow* row)
	{
		const auto& page = *static_cast<FeatureLayoutPage*>(context);
		const std::string title = Utils::RustText::text(row->title);
		switch (row->kind)
		{
		case EsFeatureLayoutKind::Group:
			page.settings->removeLastRowIfGroup();
			if (row->hasTitle)
				page.settings->addGroup(row->isDefault ? title : pgettext("game_options", title.c_str()));
			break;
		case EsFeatureLayoutKind::Item:
			GuiMenuPages::addFeatureItem(page.window, page.settings, (*page.features)[row->index], *page.configName, *page.system, *page.emulator, *page.core);
			break;
		case EsFeatureLayoutKind::Submenu:
		{
			VectorEx<CustomFeature> items;
			for (size_t i = 0; i < row->itemCount; ++i)
				items.push_back((*page.features)[row->items[i]]);

			std::string label = Utils::String::toUpper(pgettext("game_options", title.c_str()));
			std::string description = getFeatureMenuDescription(*page.configName, items);

			std::shared_ptr<MultiLineMenuEntry> entry = std::make_shared<MultiLineMenuEntry>(page.window, label, description, true);

			ComponentListRow listRow;
			listRow.addElement(entry, true);

			auto arrow = makeArrow(page.window);
			if (EsLocale::isRTL())
				arrow->setFlipX(true);
			listRow.addElement(arrow, false);

			listRow.makeAcceptInputHandler([window = page.window, configName = *page.configName, submenu = title, items, system = *page.system, emulator = *page.emulator, core = *page.core, settings = page.settings, entry]
			    {
				GuiSettings* groupSettings = new GuiSettings(window, pgettext("game_options", submenu.c_str()));

				for (const auto& feat : items)
					GuiMenuPages::addFeatureItem(window, groupSettings, feat, configName, system, emulator, core);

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

			page.settings->addRow(listRow);
			break;
		}
		}
	}
}   // namespace

void GuiMenuPages::addFeatures(const VectorEx<CustomFeature>& allFeatures, Window* window, GuiSettings* settings, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core, const std::string& defaultGroupName, bool addDefaultGroupOnlyIfNotFirst)
{
	auto features = allFeatures.where([](const auto& x)
	    { return x.isAvailable(); });

	std::vector<EsFeatureInfo> infos;
	infos.reserve(features.size());
	for (const auto& feat : features)
		infos.push_back({ Utils::RustText::view(feat.group), Utils::RustText::view(feat.submenu), Utils::RustText::view(feat.preset) });

	FeatureLayoutPage page = { window, settings, &configName, &system, &emulator, &core, &features };
	es_feature_layout(infos.data(), infos.size(), Utils::RustText::view(defaultGroupName), addDefaultGroupOnlyIfNotFirst, &page, addFeatureLayoutRow);
}
