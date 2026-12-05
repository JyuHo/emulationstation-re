#include "GuiControllersSettingsHotkeys.h"
#include "LocaleES.h"

std::vector<hotkeyInputDefinition> getHotkeyInputDefinitions()
{
	// Controller buttons offered for joystick hotkeys, in display order.
	return std::vector<hotkeyInputDefinition>{
		{ "b", _("SOUTH") },
		{ "a", _("EAST") },
		{ "x", _("NORTH") },
		{ "y", _("WEST") },
		{ "start", _("START") },
		{ "select", _("SELECT") },
		{ "up", _("D-PAD UP") },
		{ "down", _("D-PAD DOWN") },
		{ "left", _("D-PAD LEFT") },
		{ "right", _("D-PAD RIGHT") },
		{ "pageup", _("LEFT SHOULDER") },
		{ "pagedown", _("RIGHT SHOULDER") },
		{ "l2", _("LEFT TRIGGER") },
		{ "r2", _("RIGHT TRIGGER") },
		{ "l3", _("LEFT STICK PRESS") },
		{ "r3", _("RIGHT STICK PRESS") }
	};
}

std::vector<hotkeyTargetDefinition> getHotkeyTargetDefinitions()
{
	// Actions shared by joystick and global hotkeys.
	return std::vector<hotkeyTargetDefinition>{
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
		{ "onscreen-keyboard", _("KEYBOARD TOGGLE") }
	};
}
