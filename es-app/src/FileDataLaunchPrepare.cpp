#include "FileData.h"
#include "es_rust.h"
#include "FileDataInternal.h"
#include "ControlCenter.h"
#include "GameLauncher.h"
#include "HotkeyExitWatcher.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommWork.h"
#include "PadToKey.h"
#include "StateHotkey.h"
#include "bezel/GameBezel.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "AudioManager.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Log.h"
#include "MameNames.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "SystemData.h"
#include "VolumeControl.h"
#include "Window.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include <assert.h>
#include "SystemConf.h"
#include "InputManager.h"
#include "scrapers/ThreadedScraper.h"
#include "Gamelist.h"
#include "ApiSystem.h"
#include <SDL3/SDL.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include "LangParser.h"
#include "resources/ResourceManager.h"
#include "RetroAchievements.h"
#include "SaveStateRepository.h"
#include "Genres.h"
#include "TextToSpeech.h"
#include "LocaleES.h"
#include "guis/GuiMsgBox.h"
#include "Paths.h"
#include "Settings.h"
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

// Prepares the command line for a launch: asks es-launcher for a command
// when it supports the emulator, otherwise falls back to the configured
// es_systems.cfg template. The prepared launch object is kept by the caller
// because it also owns the post-game hooks.
bool prepareGameLaunch(FileData* file, Window* window, LaunchGameOptions& options, std::unique_ptr<es::launcher::Launch>& launch, std::string& command, std::string& launchId,
    std::filesystem::path& bezelOverlay, bool& closeOnHotkey)
{
	if (launch)
	{
		try
		{
			es::launcher::Command prepared = launch->prepare();
			bezelOverlay = prepared.bezelOverlay;
			es_game_launch_id(static_cast<int32_t>(::getpid()), std::chrono::steady_clock::now().time_since_epoch().count(), &launchId,
			    Utils::RustText::append);
			prepared.env["ES_RE_LAUNCH_ID"] = launchId;

			const char* videoDriver = SDL_GetCurrentVideoDriver();
			if (es_game_use_x11_env(Settings::getInstance()->getBool("ControlCenter"),
			        Utils::RustText::view(videoDriver != nullptr ? videoDriver : ""), std::getenv("DISPLAY") != nullptr))
			{
				prepared.env["SDL_VIDEODRIVER"] = "x11";
				prepared.env["QT_QPA_PLATFORM"] = "xcb";
			}

			command = prepared.toShellLine();
			// "exithotkey=0" in the ES configuration turns it off
			closeOnHotkey = prepared.closeOnHotkey && launch->context().settings.getBool("exithotkey", true);
		}
		catch (const std::exception& e)   // es::launcher::LaunchError carries a message for the player
		{
			LOG(LogError) << "es-launcher: " << launch->context().emulator << ": " << e.what();
			window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED") + ":\r\n" + e.what(), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
			return false;
		}
	}
	else
		command = file->getlaunchCommand(options);

	return true;
}
