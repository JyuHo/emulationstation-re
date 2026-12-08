#include "guis/GuiKeyMappingEditor.h"
#include "InputConfig.h"

void GuiKeyMappingEditor::initMappingNames()
{
	// name, displayed label, icon, and the second icon for combinations.
	// The display names of the face buttons come from the mapping database so
	// they follow the controller naming used elsewhere.
	mMappingNames = {
		{ "up", "D-PAD UP", ":/help/dpad_up.svg" },
		{ "down", "D-PAD DOWN", ":/help/dpad_down.svg" },
		{ "left", "D-PAD LEFT", ":/help/dpad_left.svg" },
		{ "right", "D-PAD RIGHT", ":/help/dpad_right.svg" },
		{ "start", "START", ":/help/button_start.svg" },
		{ "select", "SELECT", ":/help/button_select.svg" },

		{ "a", InputConfig::buttonDisplayName("a"), InputConfig::buttonImage("a") },
		{ "b", InputConfig::buttonDisplayName("b"), InputConfig::buttonImage("b") },

		{ "x", "NORTH", ":/help/buttons_north.svg" },
		{ "y", "WEST", ":/help/buttons_west.svg" },

		{ "joystick1up", "LEFT ANALOG UP", ":/help/analog_up.svg" },
		{ "joystick1down", "LEFT ANALOG DOWN", ":/help/analog_down.svg" },
		{ "joystick1left", "LEFT ANALOG LEFT", ":/help/analog_left.svg" },
		{ "joystick1right", "LEFT ANALOG RIGHT", ":/help/analog_right.svg" },

		{ "joystick2up", "RIGHT ANALOG UP", ":/help/analog_up.svg" },
		{ "joystick2down", "RIGHT ANALOG DOWN", ":/help/analog_down.svg" },
		{ "joystick2left", "RIGHT ANALOG LEFT", ":/help/analog_left.svg" },
		{ "joystick2right", "RIGHT ANALOG RIGHT", ":/help/analog_right.svg" },
		{ "pageup", "LEFT SHOULDER", ":/help/button_l.svg" },
		{ "pagedown", "RIGHT SHOULDER", ":/help/button_r.svg" },
		{ "l2", "LEFT TRIGGER", ":/help/button_lt.svg" },
		{ "r2", "RIGHT TRIGGER", ":/help/button_rt.svg" },
		{ "l3", "LEFT STICK PRESS", ":/help/analog_thumb.svg" },
		{ "r3", "RIGHT STICK PRESS", ":/help/analog_thumb.svg" },

		// Hotkey combinations are edited as their own actions; the bare hotkey
		// is not listed because it cannot be mapped on its own.
		{ "hotkey + start", "HOTKEY + START", ":/help/button_hotkey.svg", ":/help/button_start.svg" },

		{ "hotkey + a", "HOTKEY + " + InputConfig::buttonDisplayName("a"), ":/help/button_hotkey.svg", InputConfig::buttonImage("a") },
		{ "hotkey + b", "HOTKEY + " + InputConfig::buttonDisplayName("b"), ":/help/button_hotkey.svg", InputConfig::buttonImage("b") },
		{ "hotkey + x", "HOTKEY + NORTH", ":/help/button_hotkey.svg", ":/help/buttons_north.svg" },
		{ "hotkey + y", "HOTKEY + WEST", ":/help/button_hotkey.svg", ":/help/buttons_west.svg" }
	};
}
