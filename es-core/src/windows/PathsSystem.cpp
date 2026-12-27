// The folders of Windows: the settings are in AppData/Roaming, the rest in AppData/Local, and what
// ES brings is next to emulationstation.exe.
#include "PathsSystem.h"

#include "utils/FileSystemUtil.h"
#include "windows/WindowsText.h"

#include <windows.h>

#include <array>
#include <cstdlib>

namespace
{
	const std::string APP = "/emulationstation";

	std::string folder(const wchar_t* var, const std::string& fallback)
	{
		const wchar_t* value = _wgetenv(var);
		return value != nullptr && value[0] != 0 ? Utils::FileSystem::getGenericPath(Windows::toUtf8(value)) : fallback;
	}

	std::string localFolder(const std::string& home)
	{
		return folder(L"LOCALAPPDATA", home + "/AppData/Local") + APP;
	}
}   // namespace

// The command may only have the name of ES, that Windows found by itself
std::string PathsSystem::program(const std::string& command)
{
	std::array<wchar_t, 32768> file{};
	if (GetModuleFileNameW(nullptr, file.data(), static_cast<DWORD>(file.size())) == 0)
		return command;
	return Utils::FileSystem::getGenericPath(Windows::toUtf8(file.data()));
}

// Released, ES has emulationstation.exe alone, data/ and libs/ (see packaging/windows/gather.sh)
std::string PathsSystem::filesFolder(const std::string& programFolder)
{
	const std::string data = programFolder + "/data";
	return Utils::FileSystem::isDirectory(data) ? data : programFolder;
}

std::string PathsSystem::home()
{
	return folder(L"USERPROFILE", "");
}

PathsSystem::UserFolders PathsSystem::userFolders(const std::string& home, bool isHomeChosen)
{
	if (isHomeChosen)
		return { home + APP + "/config", home + APP + "/data", home + APP + "/cache", home + APP + "/state" };

	const std::string local = localFolder(home);
	return { folder(L"APPDATA", home + "/AppData/Roaming") + APP, local + "/data", local + "/cache", local + "/state" };
}

std::string PathsSystem::runtimeFolder()
{
	return localFolder(home()) + "/run";
}

std::vector<std::string> PathsSystem::configFolders()
{
	return { folder(L"PROGRAMDATA", "C:/ProgramData") + APP };
}

// Near the program, or in the tree "cmake --install" makes
std::vector<std::string> PathsSystem::dataFolders()
{
	const std::string program = Utils::FileSystem::getParent(PathsSystem::program("."));
	return { filesFolder(program), Utils::FileSystem::getParent(program) + "/share" + APP };
}

std::vector<std::string> PathsSystem::videoFilterFolders()
{
	return { "C:/RetroArch-Win64/filters/video" };
}
