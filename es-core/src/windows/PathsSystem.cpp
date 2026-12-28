// The folders of Windows: everything is with emulationstation.exe, as in C:/ES-RE, and can be moved with
// it. If ES cannot write there, as in C:/Program Files, it uses the folders of the user.
#include "PathsSystem.h"

#include "utils/FileSystemUtil.h"
#include "windows/PortableFolder.h"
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

std::string PathsSystem::program(const std::string& command)
{
	std::array<wchar_t, 32768> file{};
	if (GetModuleFileNameW(nullptr, file.data(), static_cast<DWORD>(file.size())) == 0)
		return command;
	return Utils::FileSystem::getGenericPath(Windows::toUtf8(file.data()));
}

std::string PathsSystem::filesFolder(const std::string& programFolder)
{
	const std::string data = programFolder + "/data";
	return Utils::FileSystem::isDirectory(data) ? data : programFolder;
}

std::string PathsSystem::home()
{
	return Windows::portableFolder().empty() ? folder(L"USERPROFILE", "") : Windows::portableFolder();
}

PathsSystem::UserFolders PathsSystem::userFolders(const std::string& home, bool isHomeChosen)
{
	if (isHomeChosen)
		return { home + APP + "/config", home + APP + "/data", home + APP + "/cache", home + APP + "/state" };

	if (const std::string& own = Windows::portableFolder(); !own.empty())
		return { own + "/config", own, own + "/config/cache", own + "/config" };

	const std::string local = localFolder(home);
	return { folder(L"APPDATA", home + "/AppData/Roaming") + APP, local + "/data", local + "/cache", local + "/state" };
}

std::string PathsSystem::runtimeFolder()
{
	return Windows::portableFolder().empty() ? localFolder(home()) + "/run" : Windows::portableFolder() + "/config/run";
}

std::vector<std::string> PathsSystem::configFolders()
{
	return { folder(L"PROGRAMDATA", "C:/ProgramData") + APP };
}

std::vector<std::string> PathsSystem::dataFolders()
{
	const std::string program = Utils::FileSystem::getParent(PathsSystem::program("."));
	return { filesFolder(program), Utils::FileSystem::getParent(program) + "/share" + APP };
}

std::vector<std::string> PathsSystem::videoFilterFolders()
{
	return { "C:/RetroArch-Win64/filters/video" };
}
