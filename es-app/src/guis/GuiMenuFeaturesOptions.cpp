#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "es_rust_ui_finish.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// Custom feature rows backed by an option list.
//
// The choices come from the feature definition, or from the running system for shaders, video
// filters, decorations, video modes and runners. The inherited value is shown in the
// description so a per-game page explains what the system or global setting currently
// provides. Slow lists are populated asynchronously and keep the stored and inherited values
// selectable until the real entries arrive.

namespace
{
	bool addFeatureChoices(OptionListComponent<std::string>* item, EsFeatureChoiceKind kind, const std::string& stored, const std::string& inherited,
	    const std::vector<std::pair<std::string, std::string>>& entries, bool initial)
	{
		std::vector<EsFeatureChoiceItem> items;
		items.reserve(entries.size());
		for (const auto& [label, value] : entries)
			items.push_back({ Utils::RustText::view(label), Utils::RustText::view(value) });
		return es_feature_choices(kind, Utils::RustText::view(stored), Utils::RustText::view(inherited), items.data(), items.size(), initial, item,
		    [](void* out, EsRowLabel label, EsText value, bool isChosen)
		    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(label), Utils::RustText::text(value), isChosen); });
	}
}   // namespace

void GuiMenuPages::addFeatureChoiceField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue, const std::string& inheritedValue)
{
	Window* window = context.window;
	GuiSettings* settings = context.settings;
	const std::string& configName = context.configName;
	const std::string& system = context.system;
	const std::string& emulator = context.emulator;
	const std::string& core = context.core;

	auto item = std::make_shared<OptionListComponent<std::string>>(window, pgettext("game_options", feat.name.c_str()));

	const EsFeatureControl control = es_feature_control(Utils::RustText::view(feat.preset));
	bool needsFirst = false;
	if (control == EsFeatureControl::Shaders)
	{
		auto shaders = ApiSystem::getInstance()->getShaderList(configName != "global" ? system : "", configName != "global" ? emulator : "", configName != "global" ? core : "");
		std::vector<std::pair<std::string, std::string>> entries;
		entries.reserve(shaders.size());
		for (const auto& shader : shaders)
			entries.emplace_back(pgettext("game_options", Utils::String::toUpper(shader).c_str()), shader);
		needsFirst = addFeatureChoices(item.get(), EsFeatureChoiceKind::Shaders, storedValue, inheritedValue, entries, false);
	}
	else if (control == EsFeatureControl::VideoFilters)
	{
		auto videofilters = ApiSystem::getInstance()->getVideoFilterList(configName != "global" ? system : "", configName != "global" ? emulator : "", configName != "global" ? core : "");
		std::vector<std::pair<std::string, std::string>> entries;
		entries.reserve(videofilters.size());
		for (const auto& videofilter : videofilters)
			entries.emplace_back(pgettext("game_options", Utils::String::toUpper(videofilter).c_str()), videofilter);
		needsFirst = addFeatureChoices(item.get(), EsFeatureChoiceKind::VideoFilters, storedValue, inheritedValue, entries, false);
	}
	else if (control == EsFeatureControl::Decorations)
	{
		auto sets = GuiMenu::getDecorationsSets(ViewController::get()->getSelectedSystem());
		std::vector<std::pair<std::string, std::string>> entries;
		if (sets.size() > 0)
		{
			item->setRowTemplate([window, sets](const std::string& data, ComponentListRow& row)
			    { createDecorationItemTemplate(window, sets, data, row); });
			entries.reserve(sets.size());
			for (const auto& set : sets)
				entries.emplace_back(set.name, set.name);
		}
		needsFirst = addFeatureChoices(item.get(), EsFeatureChoiceKind::Decorations, storedValue, inheritedValue, entries, false);
	}
	else if (control == EsFeatureControl::VideoModes)
	{
		auto fillModes = [storedValue, inheritedValue](OptionListComponent<std::string>* list, const std::vector<std::string>& modes)
		{
			std::vector<std::pair<std::string, std::string>> entries;
			for (const auto& videoMode : modes)
			{
				EsText id;
				EsText name;
				if (!es_feature_video_mode(Utils::RustText::view(videoMode), &id, &name))
					continue;

				const std::string value = Utils::RustText::text(id);
				entries.emplace_back(_(Utils::RustText::text(name).c_str()), value);
			}
			addFeatureChoices(list, EsFeatureChoiceKind::VideoModes, storedValue, inheritedValue, entries, false);
		};

		// Listing the modes is slow, so the stored and inherited ones stand in until they arrive.
		needsFirst = addFeatureChoices(item.get(), EsFeatureChoiceKind::VideoModes, storedValue, inheritedValue, {}, true);
		item->populateAsync<std::vector<std::string>>([]
		    { return ApiSystem::getInstance()->getVideoModes(); }, fillModes);
	}
	else if (control == EsFeatureControl::Runners)
	{
		auto runners = ApiSystem::getInstance()->getCustomRunners();
		std::vector<std::pair<std::string, std::string>> entries;
		entries.reserve(runners.size());
		for (const auto& customRunner : runners)
			entries.emplace_back(_(customRunner.c_str()), customRunner);
		needsFirst = addFeatureChoices(item.get(), EsFeatureChoiceKind::Runners, storedValue, inheritedValue, entries, false);
	}
	else
	{
		std::vector<std::pair<std::string, std::string>> entries;
		for (const auto& fval : feat.availableChoices())
			entries.emplace_back(pgettext("game_options", fval.name.c_str()), fval.value);
		needsFirst = addFeatureChoices(item.get(), EsFeatureChoiceKind::Default, storedValue, inheritedValue, entries, false);
	}

	if (needsFirst)
		item->selectFirstItem();

	const std::string initial = pgettext("game_options", feat.description.c_str());
	const std::string displayName = inheritedValue.empty() ? "" : item->getItemDisplayName(inheritedValue);
	const std::string current = _("Current setting");
	std::string desc;
	es_feature_description(Utils::RustText::view(initial), Utils::RustText::view(inheritedValue), Utils::RustText::view(displayName), Utils::RustText::view(current), &desc, Utils::RustText::append);

	if (!desc.empty())
		settings->addWithDescription(pgettext("game_options", feat.name.c_str()), desc, item);
	else
		settings->addWithLabel(pgettext("game_options", feat.name.c_str()), item);

	settings->addSaveFunc([item, storageName]
	    { SystemConf::getInstance()->set(storageName, item->getSelected()); });
}
