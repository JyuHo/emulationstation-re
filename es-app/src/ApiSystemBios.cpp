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
#include "utils/RustTexts.h"
#include "es_rust_small_lists.h"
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

#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <arpa/inet.h>

/*
#include "ApiSystemScripts.h"
*/

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::vector<BiosSystem> ApiSystem::getBiosInformations(const std::string system)
{
	std::string command = "batocera-systems";
	if (!system.empty())
		command += " --filter " + Utils::String::shellQuote(system);

	using Utils::RustText::text;
	std::vector<BiosSystem> systems;
	const auto lines = executeEnumerationScript(command);
	const auto texts = Utils::RustText::views(lines);
	es_missing_bios(
	    { texts.data(), texts.size() }, &systems, [](void* systems, EsText name)
	    { static_cast<std::vector<BiosSystem>*>(systems)->push_back({ text(name), {} }); },
	    [](void* systems, const EsMissingBios* file)
	    { static_cast<std::vector<BiosSystem>*>(systems)->back().bios.push_back({ text(file->status), text(file->md5), text(file->path) }); });
	return systems;
}

std::string ApiSystem::getRootPassword()
{
	LOG(LogDebug) << "ApiSystem::getRootPassword";

	std::ostringstream oss;
	oss << "batocera-config getRootPassword";
	// NOLINTNEXTLINE(bugprone-command-processor)
	FILE* pipe = popen(oss.str().c_str(), "r");
	char line[1024];

	if (pipe == nullptr)
	{
		return "";
	}

	if (fgets(line, 1024, pipe))
	{
		strtok(line, "\n");
		pclose(pipe);
		return std::string(line);
	}
	return oss.str().c_str();
}
