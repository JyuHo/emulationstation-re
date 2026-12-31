#include "FileData.h"
#include "FileDataInternal.h"
#include "es_rust.h"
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
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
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
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

// Builds the launch command line from the emulator/configuration settings.
// The command can include controller configuration snippets and is kept in
// the exact order the launcher expects; percent tokens are expanded with the
// system and game names. The message table below maps emulator exit codes to
// the localized errors shown to the user.
std::string FileData::getMessageFromExitCode(int exitCode)
{
	switch (static_cast<EsLaunchExit>(es_launch_exit(exitCode)))
	{
	case ES_LAUNCH_EXIT_UNEXPECTED:
		return _("THE EMULATOR EXITED UNEXPECTEDLY");
	case ES_LAUNCH_EXIT_BAD_ARGUMENTS:
		return _("BAD COMMAND LINE ARGUMENTS");
	case ES_LAUNCH_EXIT_INVALID_CONFIGURATION:
		return _("INVALID CONFIGURATION");
	case ES_LAUNCH_EXIT_UNKNOWN_EMULATOR:
		return _("UNKNOWN EMULATOR");
	case ES_LAUNCH_EXIT_MISSING_EMULATOR:
		return _("EMULATOR IS MISSING");
	case ES_LAUNCH_EXIT_MISSING_CORE:
		return _("CORE IS MISSING");
	case ES_LAUNCH_EXIT_MESSAGE_FILE:
	{
		std::string messageFile = Paths::getRuntimePath() + "/launch_error.log";
		if (Utils::FileSystem::exists(messageFile))
		{
			auto message = Utils::FileSystem::readAllText(messageFile);
			Utils::FileSystem::removeFile(messageFile);

			if (!message.empty())
				return message;
		}
		break;
	}
	default:
		break;
	}

	return _("UKNOWN ERROR") + " : " + std::to_string(exitCode);
}
