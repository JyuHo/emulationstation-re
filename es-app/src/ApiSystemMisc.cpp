#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "Settings.h"
#include "Log.h"
#include "HttpReq.h"
#include "AudioManager.h"
#include "VolumeControl.h"
#include "InputManager.h"
#include "EmulationStation.h"
#include "SystemConf.h"
#include "Sound.h"
#include "utils/Platform.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ThreadPool.h"
#include "RetroAchievements.h"
#include "utils/ZipFile.h"
#include "Paths.h"
#include "utils/VectorEx.h"
#include "LocaleES.h"

#include <stdlib.h>
#include <sstream>
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <algorithm>
#include <fstream>
#include <SDL3/SDL.h>
#include <pugixml/src/pugixml.hpp>
#include <rapidjson/rapidjson.h>
#include <rapidjson/pointer.h>

#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <cerrno>
#include <unistd.h>

/*
#include "ApiSystemScripts.h"
*/

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::vector<std::string> ApiSystem::executeEnumerationScript(const std::string command)
{
	LOG(LogDebug) << "ApiSystem::executeEnumerationScript -> " << command;

	std::vector<std::string> res;

	// NOLINTNEXTLINE(bugprone-command-processor)
	FILE* pipe = popen(command.c_str(), "r");

	if (pipe == nullptr)
		return res;

	char line[1024];
	while (fgets(line, 1024, pipe))
	{
		strtok(line, "\n");
		res.push_back(std::string(line));
	}

	pclose(pipe);
	return res;
}

std::vector<std::string> ApiSystem::executeEnumerationCommand(const std::vector<std::string>& args)
{
	LOG(LogDebug) << "ApiSystem::executeEnumerationCommand -> " << Utils::String::join(args, " ");

	std::vector<std::string> res;
	if (args.empty())
		return res;

	// argv is built before fork(): the child of a threaded process should not allocate
	std::vector<char*> argv;
	for (const auto& arg : args)
		argv.push_back(const_cast<char*>(arg.c_str()));
	argv.push_back(nullptr);

	int fds[2];
	if (pipe2(fds, O_CLOEXEC) != 0)
		return res;

	pid_t pid = fork();
	if (pid == 0)
	{
		dup2(fds[1], STDOUT_FILENO);
		execvp(argv[0], argv.data());
		_exit(127);
	}

	close(fds[1]);
	if (pid < 0)
	{
		close(fds[0]);
		return res;
	}

	FILE* output = fdopen(fds[0], "r");
	if (output == nullptr)
		close(fds[0]);
	else
	{
		char line[1024];
		while (fgets(line, 1024, output))
		{
			strtok(line, "\n");
			res.push_back(std::string(line));
		}
		fclose(output);
	}

	while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR)
		;

	return res;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::pair<std::string, int> ApiSystem::executeScript(const std::string command, const std::function<void(const std::string)>& func)
{
	LOG(LogInfo) << "ApiSystem::executeScript -> " << command;

	// NOLINTNEXTLINE(bugprone-command-processor)
	FILE* pipe = popen(command.c_str(), "r");
	if (pipe == nullptr)
	{
		LOG(LogError) << "Error executing " << command;
		return std::pair<std::string, int>("Error starting command : " + command, -1);
	}

	char line[1024];
	while (fgets(line, 1024, pipe))
	{
		strtok(line, "\n");

		if (func != nullptr)
			func(std::string(line));
	}

	int exitCode = WEXITSTATUS(pclose(pipe));
	return std::pair<std::string, int>(line, exitCode);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::executeScript(const std::string command)
{
	LOG(LogInfo) << "Running " << command;

	// NOLINTNEXTLINE(bugprone-command-processor)
	if (system(command.c_str()) == 0)
		return true;

	LOG(LogError) << "Error executing " << command;
	return false;
}

bool ApiSystem::isScriptingSupported(ScriptId script)
{
	std::vector<std::string> executables;

	switch (script)
	{
	case ApiSystem::THEMESDOWNLOADER:
		return true;
	case ApiSystem::RETROACHIVEMENTS:
#ifdef CHEEVOS_DEV_LOGIN
		return true;
#endif
		break;
	case ApiSystem::KODI:
		executables.push_back("kodi");
		break;
	case ApiSystem::WIFI:
		return SystemServices::Wifi::isAvailable();
	case ApiSystem::BLUETOOTH:
		return SystemServices::Bluetooth::isAvailable();
	case ApiSystem::RESOLUTION:
		executables.push_back("batocera-resolution");
		break;
	case ApiSystem::BIOSINFORMATION:
		executables.push_back("batocera-systems");
		break;
	case ApiSystem::NETPLAY:
		executables.push_back("7zr");
		break;
	case ApiSystem::PDFEXTRACTION:
		executables.push_back("pdftoppm");
		executables.push_back("pdfinfo");
		break;
	case ApiSystem::PADSINFO:
		executables.push_back("batocera-padsinfo");
		break;
	case ApiSystem::EVMAPY:
		executables.push_back("evmapy");
		break;
	case ApiSystem::TIMEZONES:
		return SystemServices::TimeZone::isAvailable();
	case ApiSystem::AUDIODEVICE:
		return SystemServices::Audio::isAvailable();
	case ApiSystem::SUSPEND:
		return (Utils::FileSystem::exists("/usr/sbin/pm-suspend") && Utils::FileSystem::exists("/usr/bin/pm-is-supported") && executeScript("/usr/bin/pm-is-supported --suspend"));
	case ApiSystem::VERSIONINFO:
		executables.push_back("batocera-version");
		break;
	case ApiSystem::READPLANEMODE:
		executables.push_back("batocera-planemode");
		break;
	case ApiSystem::NFC:
		executables.push_back("batocera-nfc");
		break;
	default:
		break;
	}

	if (executables.size() == 0)
		return true;

	for (const auto& executable : executables)
		if (!Utils::FileSystem::exists("/usr/bin/" + executable))
			return false;

	return true;
}

// Ready flags are polled by the launcher; they are intentionally simple
// atomics so a starting frontend never blocks on a script.
void ApiSystem::setReadyFlag(bool ready)
{
	if (!ready)
	{
		Utils::FileSystem::removeFile(Paths::getRuntimePath() + "/emulationstation.ready");
		return;
	}

	FILE* fd = fopen((Paths::getRuntimePath() + "/emulationstation.ready").c_str(), "w");
	if (fd != nullptr)
		fclose(fd);
}

bool ApiSystem::isReadyFlagSet()
{
	return Utils::FileSystem::exists(Paths::getRuntimePath() + "/emulationstation.ready");
}

bool ApiSystem::emuKill()
{
	LOG(LogDebug) << "ApiSystem::emuKill";
	return executeScript("batocera-es-swissknife --emukill");
}

void ApiSystem::suspend()
{
	LOG(LogDebug) << "ApiSystem::suspend";
	executeScript("/usr/bin/batocera-shutdown gui");
}

void ApiSystem::replugControllers_sindenguns()
{
	LOG(LogDebug) << "ApiSystem::replugControllers_sindenguns";
	executeScript("/usr/bin/virtual-sindenlightgun-remap");
}

void ApiSystem::replugControllers_wiimotes()
{
	LOG(LogDebug) << "ApiSystem::replugControllers_wiimotes";
	executeScript("/usr/bin/virtual-wii-mouse-bar-remap");
}

void ApiSystem::replugControllers_steamdeckguns()
{
	LOG(LogDebug) << "ApiSystem::replugControllers_steamdeckguns";
	executeScript("/usr/bin/steamdeckgun-remap");
}

bool ApiSystem::isPlaneMode()
{
	auto res = executeEnumerationScript("batocera-planemode status");
	if (res.size() > 0)
		return res[0] == "on";

	return false;
}

bool ApiSystem::isReadPlaneModeSupported()
{
	return isScriptingSupported(READPLANEMODE);
}
