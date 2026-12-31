#include "guis/GuiMenuInternal.h"

#include "es_rust_choices.h"
#include "utils/RustText.h"

// System settings page: language, devices, restrictions and audio output.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::openSystemSettings()
{
	Window* window = mWindow;

	auto s = new GuiSettings(mWindow, _("SYSTEM SETTINGS").c_str());
	s->addPart(EsSettingsPart::System, { .open = [this, s](EsRowAction action)
	                                       { addSystemRow(s, action); } });

	auto pthis = this;
	s->onFinalize([s, pthis, window]
	    {
		if (s->getVariable("exitreboot") && Settings::getInstance()->getBool("ExitOnRebootRequired"))
		{
			Utils::Platform::quitES(Utils::Platform::QuitMode::QUIT);
			return;
		}

		if (s->getVariable("reboot") || s->getVariable("exitreboot"))
			window->displayNotificationMessage(_U("\uF011  ") + _("REBOOT REQUIRED TO APPLY THE NEW CONFIGURATION"));

		if (s->getVariable("reloadGuiMenu"))
		{
			delete pthis;
			window->pushGui(new GuiMenu(window, false));
		} });

	mWindow->pushGui(s);
}

// The rows that Rust does not make, and the pages that the entries open
void GuiMenuPages::addSystemRow(GuiSettings* s, EsRowAction action)
{
	switch (action)
	{
	case EsRowAction::Information:
		openSystemInformations();
		break;
	case EsRowAction::Folders:
		openFolderSettings();
		break;
	case EsRowAction::Language:
		addSystemLanguageOptions(s);
		break;
	case EsRowAction::Keyboard:
		addSystemKeyboardOptions(s);
		break;
	case EsRowAction::TimeZone:
		addSystemTimezoneOptions(s);
		break;
	case EsRowAction::PowerSaver:
		addSystemPowerOptions(s);
		break;
	case EsRowAction::InterfaceMode:
		addSystemUIModeOptions(s);
		break;
	case EsRowAction::Brightness:
		addSystemBrightnessOptions(s);
		break;
	case EsRowAction::AudioOutput:
		addSystemAudioOptions(s);
		break;
	case EsRowAction::MissingBios:
		openMissingBiosSettings();
		break;
	case EsRowAction::Developer:
		openDeveloperSettings();
		break;
	default:
		break;
	}
}

void GuiMenuPages::addSystemUIModeOptions(GuiSettings* s)
{
	Window* window = mWindow;

	// UI RESTRICTIONS
	auto UImodeSelection = std::make_shared<OptionListComponent<std::string>>(mWindow, _("USER INTERFACE MODE"), false);
	std::vector<std::string> UImodes = UIModeController::getInstance()->getUIModes();
	for (auto it = UImodes.cbegin(); it != UImodes.cend(); it++)
		UImodeSelection->add(_(it->c_str()), *it, Settings::getInstance()->getString("UIMode") == *it);

	s->addWithDescription(_("USER INTERFACE MODE"), _("Lock down certain config menus for use with guest users/kids."), UImodeSelection);
	s->addSaveFunc([UImodeSelection, window]
	    {
		if (UImodeSelection->changed())
		{
			std::string selectedMode = UImodeSelection->getSelected();
			if (!es_ui_mode_needs_confirmation(Utils::RustText::view(selectedMode)))
				Settings::getInstance()->setString("UIMode", selectedMode);
			else
			{
				std::string msg = _("You are changing the user interface to a restricted mode:\nThis will hide most menu options to prevent changes to the system.\nTo unlock and return to the full user interface, enter this code:") + "\n";
				msg += "\"" + UIModeController::getInstance()->getFormattedPassKeyStr() + "\"\n\n";
				msg += _("Do you want to proceed?");
				window->pushGui(new GuiMsgBox(window, msg,
					_("YES"), [selectedMode] {
					LOG(LogDebug) << "Setting user interface mode to " << selectedMode;
					Settings::getInstance()->setString("UIMode", selectedMode);
					Settings::getInstance()->saveFile();
				}, _("NO"), nullptr));
			}
		} });

	// KODI SETTINGS
#ifdef _ENABLE_KODI_
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::KODI))
	{
		s->addEntry(_("KODI SETTINGS"), true, [this]
		    {
			GuiSettings* kodiGui = new GuiSettings(mWindow, _("KODI SETTINGS").c_str());
			kodiGui->addSwitch(_("ENABLE KODI"), "kodi.enabled", false);
			kodiGui->addSwitch(_("LAUNCH KODI AT BOOT"), "kodi.atstartup", false);
			mWindow->pushGui(kodiGui); });
	}
#endif
}
