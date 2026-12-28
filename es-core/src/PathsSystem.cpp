// The folders of the XDG Base Directory specification (see Paths.h).
#include "PathsSystem.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdlib>
#include <unistd.h>

#define APP_DIR "emulationstation"

namespace
{
	// $VAR/emulationstation if VAR holds an absolute path, else home/fallback/emulationstation
	std::string userFolder(const char* var, const std::string& home, const char* fallback, bool isHomeChosen)
	{
		if (!isHomeChosen)
		{
			const char* value = getenv(var);
			if (value != nullptr && value[0] == '/')
				return Utils::FileSystem::getGenericPath(value) + "/" APP_DIR;
		}

		return home + "/" + fallback + "/" APP_DIR;
	}

	// Each absolute entry of the colon separated list $VAR (or fallback), with /emulationstation appended
	void addSystemFolders(std::vector<std::string>& list, const char* var, const char* fallback)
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
}   // namespace

std::string PathsSystem::program(const std::string& command)
{
	return command;
}

std::string PathsSystem::filesFolder(const std::string& programFolder)
{
	return programFolder;
}

std::string PathsSystem::home()
{
	const char* value = getenv("HOME");
	return value != nullptr ? Utils::FileSystem::getGenericPath(value) : "";
}

PathsSystem::UserFolders PathsSystem::userFolders(const std::string& home, bool isHomeChosen)
{
	UserFolders folders;
	folders.config = userFolder("XDG_CONFIG_HOME", home, ".config", isHomeChosen);
	folders.data = userFolder("XDG_DATA_HOME", home, ".local/share", isHomeChosen);
	folders.cache = userFolder("XDG_CACHE_HOME", home, ".cache", isHomeChosen);
	folders.state = userFolder("XDG_STATE_HOME", home, ".local/state", isHomeChosen);
	folders.media = folders.data;
	folders.emulators = folders.data + "/emulators";
	folders.cores = folders.data + "/cores";
	folders.games = home + "/ROMs";
	return folders;
}

std::string PathsSystem::runtimeFolder(const std::string& /*state*/)
{
	const char* value = getenv("XDG_RUNTIME_DIR");
	if (value != nullptr && value[0] == '/')
		return Utils::FileSystem::getGenericPath(value) + "/" APP_DIR;

	// No session runtime dir (started outside a login session): use a private folder in /tmp
	return "/tmp/" APP_DIR "-" + std::to_string(getuid());
}

std::vector<std::string> PathsSystem::configFolders()
{
	std::vector<std::string> folders;
	addSystemFolders(folders, "XDG_CONFIG_DIRS", "/etc/xdg");
	return folders;
}

std::vector<std::string> PathsSystem::dataFolders()
{
	std::vector<std::string> folders;
	addSystemFolders(folders, "XDG_DATA_DIRS", "/usr/local/share:/usr/share");
#ifdef ES_INSTALL_DATADIR
	addSystemFolders(folders, "", ES_INSTALL_DATADIR);
#endif
	return folders;
}

std::vector<std::string> PathsSystem::videoFilterFolders()
{
	return { "/usr/lib/retroarch/filters/video", "/usr/lib/x86_64-linux-gnu/retroarch/filters/video", "/usr/lib/aarch64-linux-gnu/retroarch/filters/video" };
}
