#include "online/OnlineKeyboard.h"

#include "Settings.h"
#include "Window.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"

void OnlineKeyboard::ask(Window* window, const std::string& title, const std::string& text, const std::function<void(const std::string&)>& done)
{
	if (Settings::getInstance()->getBool("UseOSK"))
		window->pushGui(new GuiTextEditPopupKeyboard(window, title, text, done, false));
	else
		window->pushGui(new GuiTextEditPopup(window, title, text, done, false));
}
