#include "guis/GuiMenuInternal.h"

#include "es_rust_choices.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// Per-system and per-game configuration entry points.
//
// The rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu. The context carries the selected system, the
// game (when the page is opened from a game) and the current emulator/core so the helpers can
// stay short. Emulator changes rebuild the page on the spot, exactly like the original menu.

void GuiMenu::popSystemConfigurationGui(Window* mWindow, SystemData* systemData)
{
	popSpecificConfigurationGui(mWindow,
	    systemData->getFullName(),
	    systemData->getName(),
	    systemData,
	    nullptr);
}

void GuiMenu::popGameConfigurationGui(Window* mWindow, FileData* fileData)
{
	popSpecificConfigurationGui(mWindow,
	    fileData->getName(),
	    fileData->getConfigurationName(),
	    fileData->getSourceFileData()->getSystem(),
	    fileData);
}

// The context lives as long as the entries of the page: they open other pages later.
// Rust describes the rows: rust/es-utils/src/settings_page/emulation.rs. The rows that need more than a list are in
// GuiMenuConfigurationRows.cpp
void GuiMenuPages::popSpecificConfigurationGui(Window* mWindow, const std::string& title, const std::string& configName, SystemData* systemData, FileData* fileData)
{
	auto context = std::make_shared<ConfigurationContext>();
	context->window = mWindow;
	context->gui = new GuiSettings(mWindow, title.c_str());
	context->title = title;
	context->configName = configName;
	context->systemData = systemData;
	context->fileData = fileData;

	if (fileData != nullptr)
		context->gui->setSubTitle(systemData->getFullName());

	context->currentEmulator = fileData != nullptr ? fileData->getEmulator(false) : systemData->getEmulator(false);
	context->currentCore = fileData != nullptr ? fileData->getCore(false) : systemData->getCore(false);
	context->customFeatures = systemData->getCustomFeatures(context->currentEmulator, context->currentCore);

	// Shader presets, video filters and decorations (overlays) are RetroArch's
	context->launchedEmulator = context->currentEmulator.empty() ? systemData->getEmulator(true) : context->currentEmulator;
	context->isRetroArch = GuiMenuInternal::isRetroArchEmulator(context->launchedEmulator);

	context->gui->addPart(EsSettingsPart::Configuration, { .open = [context](EsRowAction action)
	                                                         { addConfigurationRow(*context, action); },
	                                                         .prefix = configName,
	                                                         .has = [context](const EsSettingsNeed& need)
	                                                         { return hasConfigurationNeed(*context, need); } });
	mWindow->pushGui(context->gui);
}

// The emulators of the system with their cores, as "emulator/core": an empty value is the default one of the system.
// The choice is written at once, because the other rows depend on it, and the page is made again. A game keeps its choice
// in its own data; a system keeps it in the configuration
void GuiMenuPages::addConfigurationEmulatorChoice(const ConfigurationContext& context)
{
	Window* mWindow = context.window;
	GuiSettings* systemConfiguration = context.gui;
	const std::string& title = context.title;
	const std::string& configName = context.configName;
	SystemData* systemData = context.systemData;
	FileData* fileData = context.fileData;
	const std::string& currentEmulator = context.currentEmulator;
	const std::string& currentCore = context.currentCore;

	if (systemData->hasEmulatorSelection())
	{
		auto emulChoice = std::make_shared<OptionListComponent<std::string>>(mWindow, _("Emulator"), false);

		const auto& systemEmulators = systemData->getEmulators();
		std::vector<std::vector<EsText>> coreViews(systemEmulators.size());
		std::vector<EsConfigEmulatorChoice> emulators;
		emulators.reserve(systemEmulators.size());
		for (size_t i = 0; i < systemEmulators.size(); ++i)
		{
			for (const auto& core : systemEmulators[i].cores)
				coreViews[i].push_back(Utils::RustText::view(core.name));
			emulators.push_back({ Utils::RustText::view(systemEmulators[i].name), { coreViews[i].data(), coreViews[i].size() } });
		}

		es_configuration_emulator_choices({ emulators.data(), emulators.size() }, Utils::RustText::view(currentEmulator), Utils::RustText::view(currentCore), emulChoice.get(),
		    [](void* out, const EsRowLabel* label, EsText value, bool isChosen)
		    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(*label), Utils::RustText::text(value), isChosen); });

		if (!emulChoice->hasSelection())
			emulChoice->selectFirstItem();

		emulChoice->setSelectedChangedCallback([mWindow, title, systemConfiguration, systemData, fileData, configName](const std::string& selected)
		    {
			    EsText emulator;
			    EsText core;
			    es_split_emulator_choice(Utils::RustText::view(selected), &emulator, &core);
			    std::string newEmul = Utils::RustText::text(emulator);
			    std::string newCore = Utils::RustText::text(core);

			    if (fileData != nullptr)
			    {
				    fileData->setEmulator(newEmul);
				    fileData->setCore(newCore);
			    }
			    else
			    {
				    SystemConf::getInstance()->set(configName + ".emulator", newEmul);
				    SystemConf::getInstance()->set(configName + ".core", newCore);
			    }

			    // The other rows depend on the emulator, and are not written for the new one
			    systemConfiguration->setSave(false);
			    systemConfiguration->replaceWith([mWindow, title, configName, systemData, fileData]
			        { popSpecificConfigurationGui(mWindow, title, configName, systemData, fileData); }); });

		systemConfiguration->addWithLabel(_("Emulator"), emulChoice);
	}
}
