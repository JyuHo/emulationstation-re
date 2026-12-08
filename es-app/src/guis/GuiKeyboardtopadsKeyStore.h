#pragma once
#ifndef ES_APP_GUIS_GUI_KEYBOARDTOPADS_KEY_STORE_H
#define ES_APP_GUIS_GUI_KEYBOARDTOPADS_KEY_STORE_H

#include "ApiSystem.h"

#include <string>
#include <vector>

// KeyboardtopadDevice key list operations used by GuiKeyboardtopads.
namespace KeyboardtopadKeys
{
	// Removes the key from the other devices (or the old value from the same
	// device) and tells whether a reload is needed for a changed value.
	bool removeFromOtherDevices(std::vector<KeyboardtopadDevice>& devices, KeyboardtopadDevice* target,
	    const std::string& key, const std::string& value, bool& needReload);

	void remove(KeyboardtopadDevice* device, const std::string& value);
	void assign(KeyboardtopadDevice* device, const std::string& key, const std::string& value);
}   // namespace KeyboardtopadKeys

#endif
