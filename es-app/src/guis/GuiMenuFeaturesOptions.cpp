#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

// Custom feature rows backed by an option list.
//
// The choices come from the feature definition, or from the running system for shaders, video
// filters, decorations, video modes and runners. The inherited value is shown in the
// description so a per-game page explains what the system or global setting currently
// provides. Slow lists are populated asynchronously and keep the stored and inherited values
// selectable until the real entries arrive.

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
	if (control == EsFeatureControl::Shaders)
	{
		item->add(_("AUTO"), "auto", storedValue.empty() || storedValue == "auto");

		auto shaders = ApiSystem::getInstance()->getShaderList(configName != "global" ? system : "", configName != "global" ? emulator : "", configName != "global" ? core : "");
		if (shaders.size() > 0)
		{
			item->add(_("NONE"), "none", storedValue == "none");

			for (const auto& shader : shaders)
				item->add(pgettext("game_options", Utils::String::toUpper(shader).c_str()), shader, storedValue == shader);
		}
	}
	else if (control == EsFeatureControl::VideoFilters)
	{
		item->add(_("AUTO"), "auto", storedValue.empty() || storedValue == "auto");

		auto videofilters = ApiSystem::getInstance()->getVideoFilterList(configName != "global" ? system : "", configName != "global" ? emulator : "", configName != "global" ? core : "");
		if (videofilters.size() > 0)
		{
			item->add(_("NONE"), "none", storedValue == "none");

			for (const auto& videofilter : videofilters)
				item->add(pgettext("game_options", Utils::String::toUpper(videofilter).c_str()), videofilter, storedValue == videofilter);
		}
	}
	else if (control == EsFeatureControl::Decorations)
	{
		item->add(_("AUTO"), "auto", storedValue.empty() || storedValue == "auto");

		auto sets = GuiMenu::getDecorationsSets(ViewController::get()->getSelectedSystem());
		if (sets.size() > 0)
		{
			item->setRowTemplate([window, sets](const std::string& data, ComponentListRow& row)
			    { createDecorationItemTemplate(window, sets, data, row); });
			item->add(_("NONE"), "none", storedValue == "none");

			for (const auto& set : sets)
				item->add(set.name, set.name, storedValue == set.name);
		}
	}
	else if (control == EsFeatureControl::VideoModes)
	{
		auto fillModes = [storedValue](OptionListComponent<std::string>* list, const std::vector<std::string>& modes)
		{
			list->add(_("AUTO"), "auto", storedValue.empty() || storedValue == "auto");

			for (const auto& videoMode : modes)
			{
				EsText id;
				EsText name;
				if (!es_feature_video_mode(Utils::RustText::view(videoMode), &id, &name))
					continue;

				const std::string value = Utils::RustText::text(id);
				list->add(_(Utils::RustText::text(name).c_str()), value, storedValue == value);
			}
		};

		// Listing the modes is slow, so the stored and inherited ones stand in until they arrive.
		fillModes(item.get(), {});
		if (!storedValue.empty() && storedValue != "auto")
			item->add(storedValue, storedValue, true);
		if (!inheritedValue.empty() && inheritedValue != "auto" && inheritedValue != storedValue)
			item->add(inheritedValue, inheritedValue, false);

		item->populateAsync<std::vector<std::string>>([]
		    { return ApiSystem::getInstance()->getVideoModes(); }, fillModes);
	}
	else if (control == EsFeatureControl::Runners)
	{
		item->add(_("AUTO"), "auto", storedValue.empty() || storedValue == "auto");

		auto runners = ApiSystem::getInstance()->getCustomRunners();
		for (const auto& customRunner : runners)
		{
			item->add(_(customRunner.c_str()), customRunner, storedValue == customRunner);
		}
	}
	else
	{
		item->add(_("AUTO"), "", storedValue.empty() || storedValue == "auto");

		for (const auto& fval : feat.availableChoices())
			item->add(pgettext("game_options", fval.name.c_str()), fval.value, storedValue == fval.value);
	}

	if (!item->hasSelection())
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
