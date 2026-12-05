#include "GuiControllersSettings.h"
#include "GuiControllersSettingsInternal.h"

#include "ApiSystem.h"
#include "InputManager.h"
#include "Settings.h"
#include "SystemConf.h"
#include "components/SwitchComponent.h"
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
		    { openControllersSpecificSettings_sindengun(); });

	if (wiiguns_menu)
		addEntry(_("WIIMOTE GUN SETTINGS"), true, [this]
		    { openControllersSpecificSettings_wiigun(); });

	if (steamdeckguns_menu)
		addEntry(_("STEAMDECK MOUSE/GUN SETTINGS"), true, [this]
		    { openControllersSpecificSettings_steamdeckgun(); });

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

void GuiControllersSettings::setupDisplayOptions(int autoSel)
{
	Window* window = mWindow;

	addGroup(_("DISPLAY OPTIONS"));

	// CONTROLLER NOTIFICATION
	addSwitch(_("SHOW CONTROLLER NOTIFICATIONS"), "ShowControllerNotifications", true);

	// CONTROLLER ACTIVITY
	auto activity = std::make_shared<SwitchComponent>(mWindow);
	activity->setState(Settings::getInstance()->getBool("ShowControllerActivity"));
	addWithLabel(_("SHOW CONTROLLER ACTIVITY"), activity, autoSel == 1);
	activity->setOnChangedCallback([this, window, activity]
	    {
		if (Settings::getInstance()->setBool("ShowControllerActivity", activity->getState()))
		{
			Window* parent = window;
			delete this;
			openControllersSettings(parent, 1);
		} });

	if (Settings::getInstance()->getBool("ShowControllerActivity"))
		addSwitch(_("SHOW CONTROLLER BATTERY LEVEL"), "ShowControllerBattery", true);

	addSwitch(_("SHOW GUN NOTIFICATIONS"), "ShowGunsNotifications", true);
	addSwitch(_("DRAW GUN CROSSHAIR"), "DrawGunCrosshair", true);
}
