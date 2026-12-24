#pragma once
#ifndef ES_APP_ONLINE_ONLINE_KEYBOARD_H
#define ES_APP_ONLINE_ONLINE_KEYBOARD_H

#include <functional>
#include <string>

class Window;

namespace OnlineKeyboard
{
	// Asks for a line of text, with the keyboard on the screen when the player chose it in the settings
	void ask(Window* window, const std::string& title, const std::string& text, const std::function<void(const std::string&)>& done);
}   // namespace OnlineKeyboard

#endif   // ES_APP_ONLINE_ONLINE_KEYBOARD_H
