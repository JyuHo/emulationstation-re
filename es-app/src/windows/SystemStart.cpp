#include "SystemStart.h"

#include "PathsSystem.h"
#include "utils/Environment.h"
#include "utils/FileSystemUtil.h"

#include <winsock2.h>
#include <windows.h>

#include <cstdio>
#include <cstdlib>

// A program with a window has no console of its own: the texts of --help go to the one it was started
// from, unless they are already sent to a file.
static void useConsole()
{
	if (GetStdHandle(STD_OUTPUT_HANDLE) != nullptr || AttachConsole(ATTACH_PARENT_PROCESS) == FALSE)
		return;

	std::freopen("CONOUT$", "w", stdout);
	std::freopen("CONOUT$", "w", stderr);
}

// VLC cannot find its plugins by itself
static void findVideoPlugins()
{
	const std::string plugins = Utils::FileSystem::getParent(PathsSystem::program(".")) + "/libs/vlc";
	if (std::getenv("VLC_PLUGIN_PATH") == nullptr && Utils::FileSystem::isDirectory(plugins))
		Utils::setEnvironment("VLC_PLUGIN_PATH", plugins);
}

void SystemStart::prepare()
{
	useConsole();
	findVideoPlugins();

	// The network, until ES stops
	WSADATA data;
	WSAStartup(MAKEWORD(2, 2), &data);
}
