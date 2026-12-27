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
#include "es_rust.h"
#include "utils/RustTexts.h"

#include <filesystem>
#include <stdlib.h>
#include <system_error>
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
bool ApiSystem::downloadFile(const std::string url, const std::string fileName, const std::string label, const std::function<void(const std::string)>& func)
{
	if (func != nullptr)
		func("Downloading " + label);

	HttpReq httpreq(url, fileName);
	while (httpreq.status() == HttpReq::REQ_IN_PROGRESS)
	{
		if (func != nullptr)
			func(std::string("Downloading " + label + " >>> " + std::to_string(httpreq.getPercent()) + " %"));

		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	}

	if (httpreq.status() != HttpReq::REQ_SUCCESS)
		return false;

	return true;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
int ApiSystem::formatDisk(const std::string disk, const std::string format, const std::function<void(const std::string)>& func)
{
	return executeScript("batocera-format format " + Utils::String::shellQuote(disk) + " " + Utils::String::shellQuote(format), func).second;
}

int ApiSystem::getPdfPageCount(const std::string& fileName)
{
	const auto lines = executeEnumerationCommand({ "pdfinfo", fileName });
	const auto views = Utils::RustText::views(lines);
	return static_cast<int>(es_pdf_page_count({ views.data(), views.size() }));
}

std::string ApiSystem::extractPdfPage(const std::string& fileName, int page, int dpi)
{
	std::vector<std::string> args = { "pdftoppm" };
	es_pdf_page(Utils::RustText::view(fileName), Utils::RustText::view(Utils::FileSystem::getPdfTempPath()), page, dpi, &args, Utils::RustText::addItem);
	const std::string picture = args.back();
	args.pop_back();
	executeEnumerationCommand(args);

	std::error_code error;
	return std::filesystem::exists(picture, error) ? picture : "";
}
