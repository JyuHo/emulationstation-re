#include "Paths.h"
#include "Log.h"
#include <iostream>
#include <fstream>
#include <map>
#include <set>
#include <algorithm>
#include <sys/stat.h>
#include <unistd.h>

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
#define APP_DIR "emulationstation"

static bool homePathOverridden = false;

// $VAR/emulationstation if VAR holds an absolute path, else ~/fallback/emulationstation
static std::string getUserDirectory(const char* var, const char* fallback)
{
	if (!homePathOverridden)
	{
		const char* value = getenv(var);
		if (value != nullptr && value[0] == '/')
			return Utils::FileSystem::getGenericPath(value) + "/" APP_DIR;
	}

	return Paths::getHomePath() + "/" + fallback + "/" APP_DIR;
}

// Each absolute entry of the colon separated list $VAR (or fallback), with /emulationstation appended
static void addSystemDirectories(std::vector<std::string>& list, const char* var, const char* fallback)
{
	const char* value = getenv(var);
	std::string dirs = (value != nullptr && value[0] != 0) ? value : fallback;

	for (const auto& dir : Utils::String::split(dirs, ':', true))
	{
		if (dir.empty() || dir[0] != '/')
			continue;

		std::string path = Utils::FileSystem::getGenericPath(dir) + "/" APP_DIR;
		if (std::find(list.cbegin(), list.cend(), path) == list.cend())
			list.push_back(path);
	}
}

static std::string getRuntimeDirectory()
{
	const char* value = getenv("XDG_RUNTIME_DIR");
	if (value != nullptr && value[0] == '/')
		return Utils::FileSystem::getGenericPath(value) + "/" APP_DIR;

	// No session runtime dir (started outside a login session): use a private folder in /tmp
	return "/tmp/" APP_DIR "-" + std::to_string(getuid());
}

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
	mConfigPath = getUserDirectory("XDG_CONFIG_HOME", ".config");
	mDataPath = getUserDirectory("XDG_DATA_HOME", ".local/share");
	mCachePath = getUserDirectory("XDG_CACHE_HOME", ".cache");
	mStatePath = getUserDirectory("XDG_STATE_HOME", ".local/state");
	mRuntimePath = getRuntimeDirectory();

	addSystemDirectories(mSystemConfigPaths, "XDG_CONFIG_DIRS", "/etc/xdg");
	addSystemDirectories(mSystemDataPaths, "XDG_DATA_DIRS", "/usr/local/share:/usr/share");
#ifdef ES_INSTALL_DATADIR
	addSystemDirectories(mSystemDataPaths, "", ES_INSTALL_DATADIR);
#endif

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
	for (const char* dir : { "/usr/lib/retroarch/filters/video", "/usr/lib/x86_64-linux-gnu/retroarch/filters/video", "/usr/lib/aarch64-linux-gnu/retroarch/filters/video" })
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
// (port scripts, emulator shortcuts). Copy them to ~/ROMs/<folder> on the first start,
// when the folder does not exist yet: a user who removes an entry later does not get it
// back on every launch.
static void installDefaultRoms(const std::string& folder, const std::string& kind)
{
	const std::string destinationRoot = Utils::FileSystem::combine(Paths::getHomePath() + "/ROMs", folder);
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
		getHomePath() + "/ROMs",
	};

	for (const auto& dir : optional)
	{
		if (dir.empty() || Utils::FileSystem::isDirectory(dir))
			continue;

		Utils::FileSystem::createDirectory(dir);
		if (!Utils::FileSystem::isDirectory(dir))
			std::cerr << "Could not create directory \"" << dir << "\"\n";
	}

	installDefaultRoms("ports", "port");
	installDefaultRoms("emulators", "emulator shortcut");

	// The runtime dir holds flag files and must stay private (XDG spec: mode 0700)
	chmod(getRuntimePath().c_str(), S_IRWXU);
	return ok;
}

static std::string homePath;

std::string& Paths::getHomePath()
{
	if (homePath.length())
		return homePath;

	char* envHome = getenv("HOME");
	if (envHome)
		homePath = Utils::FileSystem::getGenericPath(envHome);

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

	exePath = Utils::FileSystem::getGenericPath(path);
}
