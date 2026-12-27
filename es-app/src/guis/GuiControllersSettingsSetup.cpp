// What the page of the controllers opens: their buttons, the guns and Bluetooth.
#include "guis/GuiControllersSettings.h"

#include "ApiSystem.h"
#include "GunManager.h"
#include "InputManager.h"
#include "LocaleES.h"
#include "ThreadedBluetooth.h"
#include "Window.h"
#include "es_rust_collections_page.h"
#include "guis/GuiBluetoothDevices.h"
#include "guis/GuiDetectDevice.h"
#include "guis/GuiMsgBox.h"
#include "guis/SettingsRow.h"
#include "utils/RustTexts.h"

#include <utility>
#include <vector>

void GuiControllersSettings::addMapping()
{
	// the pads of the players change with the new buttons: the page is made again, without what it had
	const auto detect = [this, window = mWindow]
	{
		window->pushGui(new GuiDetectDevice(window, false, [this, window]
		    {
			setSave(false);
			delete this;
			openControllersSettings(window); }));
	};
	addEntry(_("CONTROLLER MAPPING"), false, [window = mWindow, detect]
	    { window->pushGui(new GuiMsgBox(window, _("YOU ARE GOING TO MAP A CONTROLLER. MAP BASED ON THE BUTTON'S POSITION, "
		                                          "NOT ITS PHYSICAL LABEL. IF YOU DO NOT HAVE A SPECIAL BUTTON FOR HOTKEY, "
		                                          "USE THE SELECT BUTTON. SKIP ALL BUTTONS/STICKS YOU DO NOT HAVE BY "
		                                          "HOLDING ANY BUTTON. PRESS THE SOUTH BUTTON TO CONFIRM WHEN DONE."),
		      _("OK"), detect, _("CANCEL"), nullptr, GuiMsgBoxIcon::ICON_INFORMATION)); });
}

// The pages of the guns that can be used
void GuiControllersSettings::addGuns()
{
	auto* inputs = InputManager::getInstance();
	std::vector<std::string> names, pads;
	for (Gun* gun : inputs->getGuns())
		names.push_back(gun->name());
	for (InputConfig* pad : inputs->getInputConfigs())
		pads.push_back(pad->getDeviceName());
	const std::vector<std::string> mice = inputs->getMice();

	std::vector<EsPluggedGun> guns;
	for (size_t i = 0; i < names.size(); ++i)
		guns.push_back({ Utils::RustText::view(names[i]), inputs->getGuns()[i]->needBorders() });
	const auto padNames = Utils::RustText::views(pads), mouseNames = Utils::RustText::views(mice);

	es_gun_pages({ guns.data(), guns.size() }, { padNames.data(), padNames.size() }, { mouseNames.data(), mouseNames.size() }, this, [](void* out, EsSettingsPart part, EsRowLabel label)
	    {
		auto* page = static_cast<GuiControllersSettings*>(out);
		page->addEntry(settingsRowText(label), true, [window = page->mWindow, part]
		    {
			auto* gun = new GuiSettings(window, getControllersSettingsLabel());
			gun->addPart(part);
			window->pushGui(gun); }); });
}

void GuiControllersSettings::addBluetooth()
{
	if (!ApiSystem::getInstance()->isScriptingSupported(ApiSystem::BLUETOOTH))
		return;

	addGroup(_("BLUETOOTH"));
	addEntry(_("PAIR BLUETOOTH PADS AUTOMATICALLY"), false, [window = mWindow]
	    { ThreadedBluetooth::start(window); });
	addEntry(_("BLUETOOTH DEVICE LIST"), false, [window = mWindow]
	    { window->pushGui(new GuiBluetoothDevices(window)); });
}
