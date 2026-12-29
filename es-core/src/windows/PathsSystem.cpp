// The folders of Windows: when the folder of emulationstation.exe is writable, as in C:/ES-RE, ES is portable and
// keeps everything there: config, library (games, saves, BIOS...), emulators, media and runtime. If ES cannot write
// there, as in C:/Program Files, it uses the folders of the user.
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

	// The folders of the user when the portable layout does not apply: media, emulators and cores are in data
	PathsSystem::UserFolders userDataFolders(const std::string& config, const std::string& data, const std::string& cache, const std::string& state, const std::string& games)
	{
		return { config, data, cache, state, data, data + "/emulators", data + "/cores", games };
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
	const std::string data = programFolder + "/runtime/data";
	return Utils::FileSystem::isDirectory(data) ? data : programFolder;
}

std::string PathsSystem::home()
{
	return Windows::portableFolder().empty() ? folder(L"USERPROFILE", "") : Windows::portableFolder();
}

PathsSystem::UserFolders PathsSystem::userFolders(const std::string& home, bool isHomeChosen)
{
	if (isHomeChosen)
		return userDataFolders(home + APP + "/config", home + APP + "/data", home + APP + "/cache", home + APP + "/state", home + "/ROMs");

	if (const std::string& own = Windows::portableFolder(); !own.empty())
		return { own + "/config", own + "/library", own + "/config/cache", own + "/config",
			own + "/media", own + "/emulators/standalone", own + "/emulators/cores", own + "/library/roms" };

	const std::string local = folder(L"LOCALAPPDATA", home + "/AppData/Local") + APP;
	return userDataFolders(folder(L"APPDATA", home + "/AppData/Roaming") + APP, local + "/data", local + "/cache", local + "/state", home + "/ROMs");
}

std::string PathsSystem::runtimeFolder(const std::string& state)
{
	return state + "/run";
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
