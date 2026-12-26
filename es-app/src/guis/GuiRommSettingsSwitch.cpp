#include "guis/GuiRommSettings.h"

#include "guis/GuiLoading.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"
#include "Window.h"

#include "romm/RommConfig.h"
#include "romm/RommSync.h"

#include <chrono>
#include <thread>

using namespace Romm;

// Stops the sync still writing to the previous server's cache, removes that cache (library snapshot,
// media, collections, firmware list), reloads the game lists without its games, then pairs again.
// Downloaded games live in the system folders and saves in their emulators' folders: both are kept.
void GuiRommSettings::switchServer(const std::string& previousUrl)
{
	Window* window = mWindow;

	RommSync::cancel();
	RommConfig::clearCredentials(true);
	replaceWith([window, previousUrl]
	    { removeLibrary(window, previousUrl); });
}

void GuiRommSettings::removeLibrary(Window* window, const std::string& previousUrl)
{
	window->pushGui(new GuiLoading<bool>(
	    window, _("REMOVING THE PREVIOUS LIBRARY..."),
	    [previousUrl](IGuiLoadingHandler*)
	    {
		    for (int i = 0; i < 100 && RommSync::isRunning(); i++)
			    std::this_thread::sleep_for(std::chrono::milliseconds(100));

		    const std::string cacheDir = getServerCacheDir(previousUrl);
		    if (Utils::FileSystem::isDirectory(cacheDir))
			    Utils::FileSystem::deleteDirectoryFiles(cacheDir, true);
		    return true;
	    },
	    [window](const bool&)
	    {
		    window->postToUiThread([window]
		        {
			        ViewController::reloadAllGames(window, false);

			        auto settings = new GuiRommSettings(window);
			        window->pushGui(settings);
			        settings->pairDevice(); });
	    }));
}
