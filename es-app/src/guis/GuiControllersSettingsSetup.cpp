#include "GuiControllersSettings.h"
#include "GuiControllersSettingsInternal.h"

#include "ApiSystem.h"
#include "InputManager.h"
#include "guis/GuiBluetoothDevices.h"
#include "guis/GuiDetectDevice.h"
#include "guis/GuiMsgBox.h"
#include "LocaleES.h"
#include "ThreadedBluetooth.h"

void GuiControllersSettings::setupMenuEntries()
{
	Window* window = mWindow;

	addGroup(_("SETTINGS"));

	// CONTROLLER CONFIGURATION
	addEntry(_("CONTROLLER MAPPING"), false, [window, this]
	    { window->pushGui(new GuiMsgBox(window, _("YOU ARE GOING TO MAP A CONTROLLER. MAP BASED ON THE BUTTON'S POSITION, "
		                                          "NOT ITS PHYSICAL LABEL. IF YOU DO NOT HAVE A SPECIAL BUTTON FOR HOTKEY, "
		                                          "USE THE SELECT BUTTON. SKIP ALL BUTTONS/STICKS YOU DO NOT HAVE BY "
		                                          "HOLDING ANY BUTTON. PRESS THE SOUTH BUTTON TO CONFIRM WHEN DONE."),
		      _("OK"), [window, this]
		      { window->pushGui(new GuiDetectDevice(window, false, [window, this]
			        { Window* parent = window; setSave(false); delete this; openControllersSettings(parent); })); }, _("CANCEL"), nullptr, GuiMsgBoxIcon::ICON_INFORMATION)); });

	bool sindenguns_menu = false;
	bool wiiguns_menu = false;
	bool steamdeckguns_menu = false;

	for (const auto& gun : InputManager::getInstance()->getGuns())
	{
		sindenguns_menu |= gun->needBorders();
		wiiguns_menu |= gun->name() == "Wii Gun calibrated";
		steamdeckguns_menu |= gun->name() == "Steam Gun";
	}

	for (const auto& joy : InputManager::getInstance()->getInputConfigs())
		wiiguns_menu |= joy->getDeviceName() == "Nintendo Wii Remote";

	for (const auto& mouse : InputManager::getInstance()->getMice())   // the Steam Mouse can be converted to a Steam Gun via options
		steamdeckguns_menu |= mouse == "Steam Mouse";

	if (sindenguns_menu)
		addEntry(_("SINDEN GUN SETTINGS"), true, [this]
		    { openGunSettings(EsSettingsPart::SindenGun); });

	if (wiiguns_menu)
		addEntry(_("WIIMOTE GUN SETTINGS"), true, [this]
		    { openGunSettings(EsSettingsPart::WiimoteGun); });

	if (steamdeckguns_menu)
		addEntry(_("STEAMDECK MOUSE/GUN SETTINGS"), true, [this]
		    { openGunSettings(EsSettingsPart::SteamDeckGun); });

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::BLUETOOTH))
	{
		addGroup(_("BLUETOOTH"));

		// PAIR A BLUETOOTH CONTROLLER
		addEntry(_("PAIR BLUETOOTH PADS AUTOMATICALLY"), false, [window]
		    { ThreadedBluetooth::start(window); });

		// FORGET BLUETOOTH CONTROLLERS OR BT AUDIO DEVICES
		addEntry(_("BLUETOOTH DEVICE LIST"), false, [window]
		    { window->pushGui(new GuiBluetoothDevices(window)); });
	}
}

// "chosen": the key of the row where the cursor is, when the page is made again
void GuiControllersSettings::setupDisplayOptions(const std::string& chosen)
{
	addPart(EsSettingsPart::ControllersDisplay, { .reopen = [this, window = mWindow](const std::string& key)
	                                                { replaceWith([window, key]
		                                                  { openControllersSettings(window, key); }); },
	                                                .chosen = chosen });
}

// Rust describes the rows of the guns: rust/es-utils/src/settings_page/controllers.rs
void GuiControllersSettings::openGunSettings(EsSettingsPart gun)
{
	auto page = new GuiSettings(mWindow, controllers_settings_label.c_str());
	page->addPart(gun);
	mWindow->pushGui(page);
}
