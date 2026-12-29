#include "MainInternal.h"

#include "ChosenFolders.h"
#include "LocaleES.h"
#include "Paths.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"

static void useDefaultFolders()
{
	ChosenFolders::forgetAbsent();
	Utils::Platform::quitES(Utils::Platform::QuitMode::RESTART);
}

void askAbsentFolders(Window& window)
{
	if (Paths::getAbsentFolders().empty())
		return;

	std::string text = _("A folder that you chose is absent or empty. Is its disk connected?") + "\n";
	for (const std::string& folder : Paths::getAbsentFolders())
		text += "\n" + Utils::FileSystem::getPreferredPath(folder);
	window.pushGui(new GuiMsgBox(&window, text, _("TRY AGAIN"), []
	    { Utils::Platform::quitES(Utils::Platform::QuitMode::RESTART); }, _("USUAL FOLDER"), useDefaultFolders, _("CONTINUE"), nullptr));
}
