#include "Paths.h"
#include "Log.h"
#include "PathsSystem.h"
#include <iostream>
#include <fstream>
#include <map>
#include <set>
#include <algorithm>
#include <sys/stat.h>

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

Paths* Paths::_instance = nullptr;

// Resolves the Batocera directory layout: install, config, ROM and state roots,
// with per-user overrides read by loadCustomConfiguration() (PathsConfig.cpp)
// and file lookups in PathsLookup.cpp. Directory candidates are tried in
// priority order and the first existing one wins, so a portable install can sit
// next to the executable while user data lives under $HOME. Relative paths in
// the configuration file are resolved against the config directory first.
#define SETTINGS_FILENAME "emulationstation.ini"

static bool homePathOverridden = false;

static std::string firstExistingDirectory(const std::vector<std::string>& roots, const std::string& name)
{
	for (const auto& root : roots)
	{
		std::string path = root + "/" + name;
		if (Utils::FileSystem::isDirectory(path))
			return path;
	}

	return std::string();
}

Paths::Paths()
{
	const PathsSystem::UserFolders user = PathsSystem::userFolders(getHomePath(), homePathOverridden);
	mConfigPath = user.config;
	mDataPath = user.data;
	mCachePath = user.cache;
	mStatePath = user.state;
	mRuntimePath = PathsSystem::runtimeFolder(user.state);

	mSystemConfigPaths = PathsSystem::configFolders();
	mSystemDataPaths = PathsSystem::dataFolders();

	mEmulationStationPath = getExePath();
	mRootPath = getHomePath();

	mLogPath = mStatePath;
	mUserThemesPath = mDataPath + "/themes";
	mThemesPath = firstExistingDirectory(mSystemDataPaths, "themes");
	mUserMusicPath = mDataPath + "/music";
	mMusicPath = firstExistingDirectory(mSystemDataPaths, "music");
	mKeyboardMappingsPath = mConfigPath + "/padtokey";
	mUserKeyboardMappingsPath = mConfigPath + "/padtokey";
	mBiosPath = mDataPath + "/bios";
	mScreenShotsPath = mDataPath + "/screenshots";
	mSaveStatesPath = mDataPath + "/saves";
	mUserRetroachivementSounds = mDataPath + "/sounds/retroachievements";
	mUserManualPath = mDataPath + "/notice.pdf";

	// RetroArch shader presets of the player (system ones: "system.shaders" in the paths file)
	mUserShadersPath = mDataPath + "/shaders";
	// Decoration sets (RetroArch overlays, The Bezel Project...), one folder per set
	mUserDecorationsPath = mDataPath + "/decorations";
	mDecorationsPath = firstExistingDirectory(mSystemDataPaths, "decorations");
	if (mDecorationsPath.empty())
		mDecorationsPath = firstExistingDirectory(mSystemDataPaths, "resources/decorations");   // installed resources tree
	if (mDecorationsPath.empty())
	{
		const std::string localDecorations = mEmulationStationPath + "/resources/decorations";
		if (Utils::FileSystem::isDirectory(localDecorations))
			mDecorationsPath = localDecorations;
	}

	// RetroArch's video filters: the player's own, then the ones the distribution's RetroArch ships
	mUserVideoFiltersPath = mDataPath + "/videofilters";
	for (const auto& dir : PathsSystem::videoFilterFolders())
	{
		if (Utils::FileSystem::isDirectory(dir))
		{
			mVideoFiltersPath = dir;
			break;
		}
	}

	loadCustomConfiguration(false);   // Try to detect alternate paths ( Decorations, Shaders... ) without loading overrides
	loadCustomConfiguration(true);    // Load paths overrides from emulationstation.ini file
}

// The distribution can ship default ROM entries in <datadir>/emulationstation/<folder>
// (port scripts, emulator shortcuts). Copy them to the folder of the games on the first start,
// when the folder does not exist yet: a user who removes an entry later does not get it
// back on every launch.
static void installDefaultRoms(const std::string& romsFolder, const std::string& folder, const std::string& kind)
{
	const std::string destinationRoot = Utils::FileSystem::combine(romsFolder, folder);
	if (Utils::FileSystem::isDirectory(destinationRoot))
		return;

	Utils::FileSystem::createDirectory(destinationRoot);
	if (!Utils::FileSystem::isDirectory(destinationRoot))
		return;

	std::set<std::string> copied;
	for (const auto& root : Paths::getSystemDataPaths())
	{
		const std::string defaults = Utils::FileSystem::combine(root, folder);
		if (!Utils::FileSystem::isDirectory(defaults))
			continue;

		for (const auto& file : Utils::FileSystem::getDirContent(defaults, false, false))
		{
			if (Utils::FileSystem::isDirectory(file))
				continue;

			const std::string name = Utils::FileSystem::getFileName(file);
			if (!copied.insert(name).second)
				continue;

			const std::string destination = Utils::FileSystem::combine(destinationRoot, name);
			if (Utils::FileSystem::exists(destination))
				continue;

			if (!Utils::FileSystem::copyFile(file, destination))
			{
				std::cerr << "Could not install " << kind << " \"" << destination << "\"\n";
				continue;
			}

			chmod(destination.c_str(), name.ends_with(".xml") ? 0644 : 0755);
		}
	}
}

void Paths::installDefaultGames(const std::string& romsFolder)
{
	installDefaultRoms(romsFolder, "ports", "port");
	installDefaultRoms(romsFolder, "emulators", "emulator shortcut");
}

std::string Paths::getRomsPath()
{
	return getChosenRomsPath().empty() ? getHomePath() + "/ROMs" : getChosenRomsPath();
}

bool Paths::isAbsent(const std::string& path)
{
	return std::ranges::find(getAbsentFolders(), path) != getAbsentFolders().cend();
}

bool Paths::createUserDirectories()
{
	bool ok = true;

	// The XDG roots are required: without them ES cannot store anything.
	for (const auto& dir : { getConfigPath(), getDataPath(), getCachePath(), getStatePath(), getRuntimePath() })
	{
		if (Utils::FileSystem::isDirectory(dir))
			continue;

		Utils::FileSystem::createDirectory(dir);
		if (!Utils::FileSystem::isDirectory(dir))
		{
			std::cerr << "Could not create directory \"" << dir << "\"\n";
			ok = false;
		}
	}

	// Everything a new install needs: the folders the menus and launchers write
	// to, and the default ROM folder of the shipped es_systems.cfg. A home
	// directory that does not allow one of them (a file named ROMs, a read-only
	// media folder...) must not stop ES from starting.
	const std::vector<std::string> optional = {
		getBiosPath(),
		getSavesPath(),
		getScreenShotPath(),
		getUserThemesPath(),
		getUserMusicPath(),
		getUserShadersPath(),
		getUserDecorationsPath(),
		getUserVideoFilters(),
		getUserKeyboardMappingsPath(),
		getUserRetroachivementSounds(),
		getDataPath() + "/gamelists",
		getDataPath() + "/collections",
		getDataPath() + "/emulators",
		getDataPath() + "/cores",
		getConfigPath() + "/emulators",
		getRomsPath(),
	};

	for (const auto& dir : optional)
	{
		if (dir.empty() || isAbsent(dir) || Utils::FileSystem::isDirectory(dir))
			continue;

		Utils::FileSystem::createDirectory(dir);
		if (!Utils::FileSystem::isDirectory(dir))
			std::cerr << "Could not create directory \"" << dir << "\"\n";
	}

	if (!isAbsent(getRomsPath()))
		installDefaultGames(getRomsPath());

	// The runtime dir holds flag files and must stay private (XDG spec: mode 0700)
	chmod(getRuntimePath().c_str(), S_IRWXU);
	return ok;
}

static std::string homePath;

std::string& Paths::getHomePath()
{
	if (homePath.length())
		return homePath;

	homePath = Utils::FileSystem::getGenericPath(PathsSystem::home());

	// no homepath found, fall back to current working directory
	if (!homePath.length())
		homePath = Utils::FileSystem::getCWDPath();

	homePath = Utils::FileSystem::getGenericPath(homePath);

	// return constructed homepath
	return homePath;

}   // getHomePath

void Paths::setHomePath(const std::string& _path)
{
	homePathOverridden = true;
	homePath = Utils::FileSystem::getGenericPath(_path);
}

static std::string exePath;

std::string& Paths::getExePath()
{
	return exePath;
}

void Paths::setExePath(const std::string& _path)
{
	std::string path = Utils::FileSystem::getCanonicalPath(_path);
	if (Utils::FileSystem::isRegularFile(path))
		path = Utils::FileSystem::getParent(path);

	exePath = PathsSystem::filesFolder(Utils::FileSystem::getGenericPath(path));
}
