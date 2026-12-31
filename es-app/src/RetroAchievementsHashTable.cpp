// The hash computed for a game file: the platform picks the console (rust/es-utils/src/platform_services.rs), the file is hashed with the algorithm of that console, and an archive is
// opened first when the system extracts hashes from its contents.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "ApiSystem.h"
#include "Log.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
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
	using Utils::RustText::append;
	using Utils::RustText::view;

	const bool fromZipContents = system->shouldExtractHashesFromArchives();

	std::vector<uint32_t> platforms;
	platforms.reserve(system->getPlatformIds().size());
	for (auto pid : system->getPlatformIds())
		platforms.push_back(static_cast<uint32_t>(pid));
	const int consoleId = es_ra_console_for_platforms(platforms.data(), platforms.size());

	const std::string extension = Utils::FileSystem::getExtension(fileName);
	const EsRaHashPlan plan = es_ra_hash_plan(consoleId, fromZipContents, view(extension));
	if (plan == ES_RA_HASH_MD5)
		return ApiSystem::getInstance()->getMD5(fileName, fromZipContents);
	if (plan == ES_RA_HASH_FILE)
		return getCheevosHashFromFile(consoleId, fileName);

	std::string contentFile = fileName;
	std::string tmpZipDirectory;
	std::string temp;
	es_ra_archive_temp_folder(view(Utils::FileSystem::getTempPath()), view(fileName), &temp, append);
	tmpZipDirectory = temp;
	Utils::FileSystem::deleteDirectoryFiles(tmpZipDirectory);

	if (ApiSystem::getInstance()->unzipFile(fileName, tmpZipDirectory))
	{
		const auto fileList = Utils::FileSystem::getDirContent(tmpZipDirectory, true);
		std::vector<EsText> views;
		views.reserve(fileList.size());
		for (const std::string& file : fileList)
			views.push_back(view(file));
		std::string chosen;
		if (es_ra_archive_content_file({ views.data(), views.size() }, &chosen, append))
			contentFile = chosen;
	}

	const std::string ret = getCheevosHashFromFile(consoleId, contentFile);
	if (!tmpZipDirectory.empty())
		Utils::FileSystem::deleteDirectoryFiles(tmpZipDirectory, true);

	return ret;
}
