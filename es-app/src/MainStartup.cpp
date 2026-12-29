// Startup helpers of EmulationStation that do not depend on the event loop: the home folder check,
// the systems configuration load, the locale, the signal handler and the optional boot game.
#include "MainInternal.h"

#include "ChosenFolders.h"
#include "InputManager.h"
#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "catalog/CatalogInstaller.h"
#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"
#include "utils/StringUtil.h"
#if defined(_WIN32)
#include "windows/WindowsLayout.h"
#endif

#include <csignal>
#include <iostream>
#include <string>

bool verifyHomeFolderExists()
{
	std::string legacyDir = Paths::getHomePath() + "/.emulationstation";
	if (!Utils::FileSystem::exists(Paths::getConfigPath()) && Utils::FileSystem::isDirectory(legacyDir))
		std::cerr << "Found " << legacyDir << ", which is no longer read. Move its content to " << Paths::getConfigPath() << " (settings) and " << Paths::getDataPath() << " (themes, music, gamelists, collections).\n";

#if defined(_WIN32)
	WindowsLayout::migrate();
#endif
	ChosenFolders::use();
	return Paths::createUserDirectories();
}

// Returns true if everything is OK,
// The configuration load is the point where a missing or invalid es_systems.cfg is turned into a
// message the UI can show; an empty system list is treated the same way, since ES would have
// nothing to display. The stop watch keeps the load time in the debug log.
bool loadSystemConfigFile(Window* window, std::string& error)
{
	StopWatch stopWatch("loadSystemConfigFile :", LogDebug);
	CatalogInstaller::followMovedFolder();

	if (!SystemData::loadConfig(window))
	{
		LOG(LogError) << "Error while parsing systems configuration file!";
		const std::string log = Utils::FileSystem::getPreferredPath(Paths::getLogPath() + "/es_log.txt");
		error = Utils::String::format(_("The list of the consoles cannot be read. The log says why:\n%s").c_str(), log.c_str());
		return false;
	}

	if (SystemData::sSystemVector.empty())
	{
		LOG(LogError) << "No systems found! Does at least one system have a game present? (check that extensions match!)\n(Also, make sure you've updated your es_systems.cfg for XML!)";
		const std::string folder = Utils::FileSystem::getPreferredPath(Paths::getRomsPath() + "/nes");
		error = Utils::String::format(_("No game was found.\nPut your games in the folder of their console, then start EmulationStation again.\n\nFor the NES:\n%s").c_str(), folder.c_str());
		return false;
	}

	return true;
}

// called on exit, assuming we get far enough to have the log initialized
void onExit()
{
	Log::close();
}

// A build run from its build folder keeps its compiled translations next to the executable, which
// lets a developer test a translation without installing it; an installed build uses the locale
// directory compiled into it.
int setLocale(char* argv1)
{
	// A build run from its build folder has its compiled translations next to the executable
	const std::string language = SystemConf::getInstance()->get("system.language");
	EsLocale::language();   // read before init() changes the environment
	std::string localDir = Paths::getExePath() + "/locale";
	if (Utils::FileSystem::isDirectory(localDir))
		EsLocale::init(language, localDir);
	else
		EsLocale::init(language, ES_INSTALL_LOCALEDIR);

	// The names of the days and months, when the system has this language
	if (language.empty() || setlocale(LC_TIME, (language + ".UTF-8").c_str()) == nullptr)
		setlocale(LC_TIME, "");

	return 0;
}

void signalHandler(int signum)
{
	if (signum == SIGSEGV)
		LOG(LogError) << "Interrupt signal SIGSEGV received.\n";
	else if (signum == SIGFPE)
		LOG(LogError) << "Interrupt signal SIGFPE received.\n";
	else if (signum == SIGFPE)
		LOG(LogError) << "Interrupt signal SIGFPE received.\n";
	else
		LOG(LogError) << "Interrupt signal (" << signum << ") received.\n";

	Log::flush();

	// Die with the signal: exit() would run the static destructors over a crashed or
	// half-running ES, and they release textures and fonts the renderer no longer has.
	signal(signum, SIG_DFL);
	raise(signum);
}

void launchStartupGame()
{
	auto gamePath = SystemConf::getInstance()->get("global.bootgame.path");
	if (gamePath.empty() || !Utils::FileSystem::exists(gamePath))
		return;

	auto command = SystemConf::getInstance()->get("global.bootgame.cmd");
	if (!command.empty())
	{
		InputManager::getInstance()->init();
		command = Utils::String::replace(command, "%CONTROLLERSCONFIG%", InputManager::getInstance()->configureEmulators());
		Utils::Platform::ProcessStartInfo(command).run();
	}
}
