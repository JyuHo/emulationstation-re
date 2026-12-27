#include "guis/GuiMenuInternal.h"

// The option lists that the computer fills: the video modes, and the shaders and filters that are installed.
// The global settings, the systems and the games share them; "configName" is the start of their keys.

void GuiMenuPages::openLatencyReductionConfiguration(Window* mWindow, const std::string& configName)
{
	auto page = new GuiSettings(mWindow, _("LATENCY REDUCTION").c_str());
	page->addPart(EsSettingsPart::Latency, { .prefix = configName });
	mWindow->pushGui(page);
}

void GuiMenuPages::addVideoModeOption(Window* window, GuiSettings* page, const std::string& configName)
{
	auto modes = createVideoResolutionModeOptionList(window, configName);
	page->addWithDescription(_("VIDEO MODE"), _("Sets the display's resolution. Does not affect the rendering resolution."), modes);
	page->addSaveFunc([modes, configName]
	    { SystemConf::getInstance()->set(configName + ".videomode", modes->getSelected()); });
}

// "label": translated. "key": where the chosen name is kept. There is no row if nothing is installed
void GuiMenuPages::addInstalledOption(Window* window, GuiSettings* page, const std::string& label, const std::string& key, const std::vector<std::string>& names)
{
	if (names.empty())
		return;

	const std::string current = SystemConf::getInstance()->get(key);
	auto choices = std::make_shared<OptionListComponent<std::string>>(window, label, false);
	choices->add(_("AUTO"), "auto", current.empty() || current == "auto");
	choices->add(_("NONE"), "none", current == "none");
	for (const auto& name : names)
		choices->add(_(Utils::String::toUpper(name).c_str()), name, current == name);
	if (!choices->hasSelection())
		choices->selectFirstItem();

	page->addWithLabel(label, choices);
	page->addSaveFunc([choices, key]
	    { SystemConf::getInstance()->set(key, choices->getSelected()); });
}

// The empty names are for all the systems
void GuiMenuPages::addShaderOption(Window* window, GuiSettings* page, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core)
{
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::SHADERS))
		addInstalledOption(window, page, _("SHADER SET"), configName + ".shaderset", ApiSystem::getInstance()->getShaderList(system, emulator, core));
}

void GuiMenuPages::addVideoFilterOption(Window* window, GuiSettings* page, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core)
{
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::VIDEOFILTERS))
		addInstalledOption(window, page, _("VIDEO FILTER"), configName + ".videofilters", ApiSystem::getInstance()->getVideoFilterList(system, emulator, core));
}

std::shared_ptr<OptionListComponent<std::string>> GuiMenuPages::createVideoResolutionModeOptionList(Window* window, const std::string& configname, const std::string& configoptname, const std::string& output)
{
	auto videoResolutionMode_choice = std::make_shared<OptionListComponent<std::string>>(window, _("VIDEO MODE"), false);

	std::string currentVideoMode = SystemConf::getInstance()->get(configname + "." + configoptname);
	if (currentVideoMode.empty())
		currentVideoMode = std::string("auto");

	auto fillModes = [currentVideoMode](OptionListComponent<std::string>* list, const std::vector<std::string>& videoResolutionModeMap)
	{
		list->add(_("AUTO"), "auto", currentVideoMode == "auto");
		for (auto videoMode = videoResolutionModeMap.begin(); videoMode != videoResolutionModeMap.end(); videoMode++)
		{
			std::vector<std::string> tokens = Utils::String::split(*videoMode, ':');

			// concatenat the ending words
			std::string vname;
			for (unsigned int i = 1; i < tokens.size(); i++)
			{
				if (i > 1)
					vname += ':';

				vname += tokens.at(i);
			}

			list->add(_(vname.c_str()), tokens.at(0), currentVideoMode == tokens.at(0));
		}
	};

	// Listing the modes is slow, so the current one stands in until they arrive.
	fillModes(videoResolutionMode_choice.get(), {});
	if (currentVideoMode != "auto")
		videoResolutionMode_choice->add(currentVideoMode, currentVideoMode, true);

	videoResolutionMode_choice->populateAsync<std::vector<std::string>>([output]
	    { return ApiSystem::getInstance()->getVideoModes(output); }, fillModes);

	return videoResolutionMode_choice;
}
