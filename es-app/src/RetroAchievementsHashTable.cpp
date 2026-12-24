// The hash computed for a game file: the platform picks the console (rust/es-utils/src/platform_services.rs), the file is hashed with the algorithm of that console, and an archive is
// opened first when the system extracts hashes from its contents.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "ApiSystem.h"
#include "Log.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <libcheevos/cheevos.h>

#include <algorithm>
#include <string>
#include <vector>

// The library returns the hash of the file, and a failure still yields the zero hash: a game
// without achievements is better than a game that cannot start.
std::string RetroAchievements::getCheevosHashFromFile(int consoleId, const std::string& fileName)
{
	LOG(LogDebug) << "getCheevosHashFromFile : " << fileName;

	try
	{
		char hash[33];
		if (generateHashFromFile(hash, consoleId, fileName.c_str()))
			return hash;
	}
	catch (...)
	{
	}

	LOG(LogWarning) << "cheevos -> Unable to extract hash from file :" << fileName;
	return "00000000000000000000000000000000";
}

// The console comes from the platform ids of the system; arcade games are hashed with the console
// algorithm, a few consoles expose MD5 hashes directly, and an archive is opened first when the
// system extracts hashes from its contents. When the archive holds a single content file, that
// file is hashed instead of the archive.
std::string RetroAchievements::getCheevosHash(SystemData* system, const std::string& fileName)
{
	bool fromZipContents = system->shouldExtractHashesFromArchives();

	int consoleId = 0;

	for (auto pid : system->getPlatformIds())
	{
		consoleId = es_platform_console(pid);
		if (consoleId != 0)
			break;
	}

	if (consoleId == RC_CONSOLE_ARCADE)
		return getCheevosHashFromFile(consoleId, fileName);

	if (consoleId == 0 || es_console_uses_md5(consoleId))
		return ApiSystem::getInstance()->getMD5(fileName, fromZipContents);

	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(fileName));
	if (ext != ".zip" && ext != ".7z")
		return getCheevosHashFromFile(consoleId, fileName);

	std::string contentFile = fileName;
	std::string ret;
	std::string tmpZipDirectory;

	if (fromZipContents)
	{
		tmpZipDirectory = Utils::FileSystem::combine(Utils::FileSystem::getTempPath(), Utils::FileSystem::getStem(fileName));
		Utils::FileSystem::deleteDirectoryFiles(tmpZipDirectory);

		if (ApiSystem::getInstance()->unzipFile(fileName, tmpZipDirectory))
		{
			auto fileList = Utils::FileSystem::getDirContent(tmpZipDirectory, true);

			std::vector<std::string> res;
			std::copy_if(fileList.cbegin(), fileList.cend(), std::back_inserter(res), [](const std::string& file)
			    { return Utils::FileSystem::getExtension(file) != ".txt"; });

			if (res.size() == 1)
				contentFile = *res.cbegin();
		}
	}

	if (consoleId != 0)
		ret = getCheevosHashFromFile(consoleId, contentFile);
	else
		ret = ApiSystem::getInstance()->getMD5(contentFile, false);

	if (!tmpZipDirectory.empty())
		Utils::FileSystem::deleteDirectoryFiles(tmpZipDirectory, true);

	return ret;
}
