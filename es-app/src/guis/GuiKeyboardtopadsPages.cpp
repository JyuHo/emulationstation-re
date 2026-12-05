#include "guis/GuiKeyboardtopads.h"
#include "components/ImageComponent.h"
#include "components/OptionListComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "utils/StringUtil.h"

struct KeyboardtopadsInputStructure
{
	std::string code;
	std::string dispName;
	std::string icon;
};

struct hotkeyTargetDefinition
{
	std::string code;
	std::string name;
};

void GuiKeyboardtopads::loadPlayerPage(int n, const std::string& device_path)
{
	std::vector<KeyboardtopadsInputStructure> GUI_INPUT_CONFIG_LIST = {
		{ "btn:south", "SOUTH", ":/help/buttons_south.svg" },
		{ "btn:east", "EAST", ":/help/buttons_east.svg" },
		{ "btn:north", "NORTH", ":/help/buttons_north.svg" },
		{ "btn:west", "WEST", ":/help/buttons_west.svg" },

		{ "btn:start", "START", ":/help/button_start.svg" },
		{ "btn:select", "SELECT", ":/help/button_select.svg" },

		{ "abs:hat0y:-1", "D-PAD UP", ":/help/dpad_up.svg" },
		{ "abs:hat0y:1", "D-PAD DOWN", ":/help/dpad_down.svg" },
		{ "abs:hat0x:-1", "D-PAD LEFT", ":/help/dpad_left.svg" },
		{ "abs:hat0x:1", "D-PAD RIGHT", ":/help/dpad_right.svg" },

		{ "btn:tl", "LEFT SHOULDER", ":/help/button_l.svg" },
		{ "btn:tr", "RIGHT SHOULDER", ":/help/button_r.svg" },

		{ "btn:tl2", "LEFT TRIGGER", ":/help/button_lt.svg" },
		{ "btn:tr2", "RIGHT TRIGGER", ":/help/button_rt.svg" },
		{ "btn:thumbl", "LEFT STICK PRESS", ":/help/analog_thumb.svg" },
		{ "btn:thumbr", "RIGHT STICK PRESS", ":/help/analog_thumb.svg" },

		{ "btn:mode", "HOTKEY", ":/help/button_hotkey.svg" }
	};

	const auto& theme = ThemeData::getMenuTheme();
	Window* window = mWindow;

	KeyboardtopadDevice* device = getJoystickDevice(n - 1);

	if (device == nullptr)
		return;

	addInputTextRow(_("JOYSTICK NAME"), device->name, false, nullptr, [this, device](const std::string& new_value)
	    { this->m_need_save = true; device->name = new_value; });

	for (int i = 0; i < (int)GUI_INPUT_CONFIG_LIST.size(); i++)
	{
		ComponentListRow row;

		// icon
		auto icon = std::make_shared<ImageComponent>(mWindow);
		icon->setIsLinear(true);
		icon->setImage(GUI_INPUT_CONFIG_LIST[i].icon);
		icon->setColorShift(theme->Text.color);
		icon->setResize(0, Font::get(FONT_SIZE_MEDIUM)->getLetterHeight() * 1.25f);
		row.addElement(icon, false);

		// spacer between icon and text
		auto spacer = std::make_shared<GuiComponent>(mWindow);
		spacer->setSize(16, 0);
		row.addElement(spacer, false);

		auto text = std::make_shared<TextComponent>(mWindow, pgettext("joystick", GUI_INPUT_CONFIG_LIST[i].dispName.c_str()), theme->Text.font, theme->Text.color);
		row.addElement(text, true);

		auto mapping = std::make_shared<TextComponent>(mWindow, getNameForInput(device, GUI_INPUT_CONFIG_LIST[i].code), theme->Text.font, theme->Text.color);
		row.addElement(mapping, true);

		std::string code = GUI_INPUT_CONFIG_LIST[i].code;
		row.makeAcceptInputHandler([this, window, device_path, device, code, mapping]
		    { declareEvKey(window, device_path, [this, device, code, mapping, window, device_path](const std::string& key)
			      { mapping->setValue(key); setDeviceValue(device, key, code, window, device_path); }); });
		addRow(row);
	}

	// adding keys that are not in the defined list
	for (unsigned int i = 0; i < device->keys.size(); i++)
	{
		bool found = false;

		for (int x = 0; x < (int)GUI_INPUT_CONFIG_LIST.size(); x++)
			if (GUI_INPUT_CONFIG_LIST[x].code == device->keys[i].value)
				found = true;

		if (!found)
		{
			auto text = std::make_shared<TextComponent>(mWindow, device->keys[i].name, theme->Text.font, theme->Text.color);
			std::string code = device->keys[i].value;
			addWithLabel(device->keys[i].value, text, false, [this, window, device_path, device, text, code]
			    { declareEvKey(window, device_path, [this, device, text, code, window, device_path](const std::string& key)
				      { text->setValue(key); setDeviceValue(device, key, code, window, device_path); }); });
		}
	}
}

void GuiKeyboardtopads::loadHotkeysPage(const std::string& device_path)
{
	std::vector<hotkeyTargetDefinition> targets_labels = {
		{ "bezels", _("OVERLAYS") },
		{ "brightness-cycle", _("BRIGHTNESS CYCLE") },
		{ "controlcenter", _("CONTROL CENTER") },
		{ "exit", _("EXIT") },
		{ "pause", _("PAUSE") },
		{ "menu", _("MENU") },
		{ "files", _("FILES") },
		{ "coin", _("COIN") },
		{ "fastforward", _("FAST FORWARD") },
		{ "next_disk", _("NEXT DISK") },
		{ "next_slot", _("NEXT SLOT") },
		{ "previous_slot", _("PREVIOUS SLOT") },
		{ "reset", _("RESET") },
		{ "save_state", _("SAVE STATE") },
		{ "restore_state", _("RESTORE STATE") },
		{ "rewind", _("REWIND") },
		{ "screen_layout", _("SCREEN LAYOUT") },
		{ "screenshot", _("SCREENSHOT") },
		{ "swap_screen", _("SWAP SCREEN") },
		{ "translation", _("TRANSLATION") },
		{ "volumedown", _("VOLUME DOWN") },
		{ "volumeup", _("VOLUME UP") },
		{ "volumemute", _("VOLUME MUTE") },
		{ "recording-start", _("START RECORDING") },
		{ "recording-stop", _("STOP RECORDING") },
		{ "onscreen-keyboard", _("KEYBOARD TOGGLE") },
	};

	KeyboardtopadDevice* device = getHotkeyDevice();
	if (device == nullptr)
		return;

	Window* window = mWindow;

	std::vector<KeyboardtopadKey> key_values = ApiSystem::getInstance()->getKeyboardtopadKeyValues();
	const auto& theme = ThemeData::getMenuTheme();

	for (unsigned int i = 0; i < key_values.size(); i++)
	{
		std::string xlabel = key_values[i].value;
		for (unsigned int x = 0; x < targets_labels.size(); x++)
		{
			if (targets_labels[x].code == key_values[i].name)
			{
				xlabel = targets_labels[x].name;
				break;
			}
		}

		auto text = std::make_shared<TextComponent>(mWindow, getNameForInput(device, key_values[i].value), theme->Text.font, theme->Text.color);
		std::string code = key_values[i].value;
		addWithLabel(xlabel, text, false, [this, window, device_path, device, text, code]
		    { declareEvKey(window, device_path, [this, device, text, code, window, device_path](const std::string& key)
			      { text->setValue(key); this->updateSize(); setDeviceValue(device, key, code, window, device_path); }); });
	}
}
