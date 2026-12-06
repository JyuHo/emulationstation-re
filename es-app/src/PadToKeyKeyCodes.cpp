#include "PadToKey.h"

#include <linux/input-event-codes.h>

#include <string_view>
#include <utility>

namespace
{
// The key names the .keys editor writes, as Linux input event codes.
#define KEY_MAP(name) { #name, name }
	// The table follows the Linux input names used by .keys files. Comments
	// group the rows so the table stays easy to scan.
	constexpr std::pair<std::string_view, int> keyCodes[] = {
		KEY_MAP(KEY_ESC),
		KEY_MAP(KEY_1),
		KEY_MAP(KEY_2),
		KEY_MAP(KEY_3),
		KEY_MAP(KEY_4),
		KEY_MAP(KEY_5),
		KEY_MAP(KEY_6),
		KEY_MAP(KEY_7),
		KEY_MAP(KEY_8),
		KEY_MAP(KEY_9),
		KEY_MAP(KEY_0),
		KEY_MAP(KEY_MINUS),
		KEY_MAP(KEY_EQUAL),
		KEY_MAP(KEY_BACKSPACE),
		KEY_MAP(KEY_TAB),
		KEY_MAP(KEY_Q),
		KEY_MAP(KEY_W),
		KEY_MAP(KEY_E),
		KEY_MAP(KEY_R),
		KEY_MAP(KEY_T),
		KEY_MAP(KEY_Y),
		KEY_MAP(KEY_U),
		KEY_MAP(KEY_I),
		KEY_MAP(KEY_O),
		KEY_MAP(KEY_P),
		KEY_MAP(KEY_LEFTBRACE),
		KEY_MAP(KEY_RIGHTBRACE),
		KEY_MAP(KEY_ENTER),
		KEY_MAP(KEY_LEFTCTRL),
		KEY_MAP(KEY_A),
		KEY_MAP(KEY_S),
		KEY_MAP(KEY_D),
		KEY_MAP(KEY_F),
		KEY_MAP(KEY_G),
		KEY_MAP(KEY_H),
		KEY_MAP(KEY_J),
		KEY_MAP(KEY_K),
		KEY_MAP(KEY_L),
		KEY_MAP(KEY_SEMICOLON),
		KEY_MAP(KEY_APOSTROPHE),
		KEY_MAP(KEY_GRAVE),
		KEY_MAP(KEY_LEFTSHIFT),
		KEY_MAP(KEY_BACKSLASH),
		KEY_MAP(KEY_Z),
		KEY_MAP(KEY_X),
		KEY_MAP(KEY_C),
		KEY_MAP(KEY_V),
		KEY_MAP(KEY_B),
		KEY_MAP(KEY_N),
		KEY_MAP(KEY_M),
		KEY_MAP(KEY_COMMA),
		KEY_MAP(KEY_DOT),
		KEY_MAP(KEY_SLASH),
		KEY_MAP(KEY_RIGHTSHIFT),
		KEY_MAP(KEY_KPASTERISK),
		KEY_MAP(KEY_LEFTALT),
		KEY_MAP(KEY_SPACE),
		KEY_MAP(KEY_CAPSLOCK),
		// Function keys and the keypad.
		KEY_MAP(KEY_F1),
		KEY_MAP(KEY_F2),
		KEY_MAP(KEY_F3),
		KEY_MAP(KEY_F4),
		KEY_MAP(KEY_F5),
		KEY_MAP(KEY_F6),
		KEY_MAP(KEY_F7),
		KEY_MAP(KEY_F8),
		KEY_MAP(KEY_F9),
		KEY_MAP(KEY_F10),
		KEY_MAP(KEY_NUMLOCK),
		KEY_MAP(KEY_SCROLLLOCK),
		KEY_MAP(KEY_KP7),
		KEY_MAP(KEY_KP8),
		KEY_MAP(KEY_KP9),
		KEY_MAP(KEY_KPMINUS),
		KEY_MAP(KEY_KP4),
		KEY_MAP(KEY_KP5),
		KEY_MAP(KEY_KP6),
		KEY_MAP(KEY_KPPLUS),
		KEY_MAP(KEY_KP1),
		KEY_MAP(KEY_KP2),
		KEY_MAP(KEY_KP3),
		KEY_MAP(KEY_KP0),
		KEY_MAP(KEY_KPDOT),
		KEY_MAP(KEY_F11),
		KEY_MAP(KEY_F12),
		KEY_MAP(KEY_KPENTER),
		KEY_MAP(KEY_RIGHTCTRL),
		KEY_MAP(KEY_KPSLASH),
		KEY_MAP(KEY_RIGHTALT),
		// Navigation and editing keys.
		KEY_MAP(KEY_HOME),
		KEY_MAP(KEY_UP),
		KEY_MAP(KEY_PAGEUP),
		KEY_MAP(KEY_LEFT),
		KEY_MAP(KEY_RIGHT),
		KEY_MAP(KEY_END),
		KEY_MAP(KEY_DOWN),
		KEY_MAP(KEY_PAGEDOWN),
		KEY_MAP(KEY_INSERT),
		KEY_MAP(KEY_DELETE),
		KEY_MAP(KEY_PAUSE),
		KEY_MAP(KEY_PRINT),
		KEY_MAP(KEY_MENU),
		KEY_MAP(KEY_LEFTMETA),
		KEY_MAP(KEY_RIGHTMETA),
		// Mouse buttons are valid targets too.
		KEY_MAP(BTN_LEFT),
		KEY_MAP(BTN_RIGHT),
		KEY_MAP(BTN_MIDDLE),
	};
#undef KEY_MAP
}   // namespace

int PadToKey::keyCode(const std::string& name)
{
	for (const auto& [keyName, code] : keyCodes)
		if (keyName == name)
			return code;

	return 0;
}
