#include "guis/GuiMenuInternal.h"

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

	if (feat.preset == "shaders" || feat.preset == "shaderset")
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
	else if (feat.preset == "videofilters")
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
	else if (feat.preset == "decorations" || feat.preset == "bezel")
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
	else if (feat.preset == "videomodes" || feat.preset == "videomode")
	{
		auto fillModes = [storedValue](OptionListComponent<std::string>* list, const std::vector<std::string>& modes)
		{
			list->add(_("AUTO"), "auto", storedValue.empty() || storedValue == "auto");

			for (const auto& videoMode : modes)
			{
				std::vector<std::string> tokens = Utils::String::split(videoMode, ':');
				if (tokens.size() == 0)
					continue;

				std::string vname;
				for (unsigned int i = 1; i < tokens.size(); i++)
				{
					if (i > 1)
						vname += ':';

					vname += tokens.at(i);
				}

				list->add(_(vname.c_str()), tokens.at(0), storedValue == tokens.at(0));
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
	else if (feat.preset == "runners")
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

	std::string desc = pgettext("game_options", feat.description.c_str());

	if (!inheritedValue.empty())
	{
		auto displayName = item->getItemDisplayName(inheritedValue);
		if (!displayName.empty())
		{
			if (desc.empty())
				desc = _("Current setting") + " : " + displayName;
			else
				desc = desc + "\r\n" + _("Current setting") + " : " + displayName;
		}
	}

	if (!desc.empty())
		settings->addWithDescription(pgettext("game_options", feat.name.c_str()), desc, item);
	else
		settings->addWithLabel(pgettext("game_options", feat.name.c_str()), item);

	settings->addSaveFunc([item, storageName]
	    { SystemConf::getInstance()->set(storageName, item->getSelected()); });
}
