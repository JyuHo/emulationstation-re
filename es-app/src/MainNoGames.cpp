#include "MainInternal.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiMenuPages.h"
#include "guis/GuiMsgBox.h"
#include "utils/Platform.h"

void showNoGames(Window* window, const std::string& message)
{
	const auto chooseFolders = [window, message]
	{
		GuiMenuPages(window).openFolderSettings([window, message]
		    { showNoGames(window, message); });
	};
	window->pushGui(new GuiMsgBox(window, message, _("QUIT"), []
	    { Utils::Platform::quitES(); }, _("FOLDERS"), chooseFolders));
}
