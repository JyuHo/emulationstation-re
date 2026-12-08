#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"
#include "romm/RommCollections.h"
#include "romm/RommMediaCache.h"

#include "FileData.h"
#include "SystemData.h"
#include "Gamelist.h"
#include "Genres.h"
#include "Settings.h"
#include "Log.h"
#include "Paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <pugixml.hpp>
#include <cstdlib>

// Defined in Gamelist.cpp (not exposed in Gamelist.h)
FileData* findOrCreateFile(SystemData* system, const std::string& path, FileType type, std::unordered_map<std::string, FileData*>& fileMap);

namespace Romm
{
bool RommCatalog::sActive = false;
std::string RommCatalog::sBaseUrl;
std::string RommCatalog::sMediaDir[(size_t)Media::Count];
std::unordered_set<std::string> RommCatalog::sSystemsWithGames;
std::unordered_set<std::string> RommCatalog::sCachedMedia[(size_t)Media::Count];
int RommCatalog::sImageMedia = -1;
std::map<std::string, std::string> RommCatalog::sSystemPaths;
std::map<std::string, std::set<std::string>> RommCatalog::sSystemExtensions;
std::unordered_set<std::string> RommCatalog::sFavoriteKeys;
std::mutex RommCatalog::sMutex;
std::unordered_map<std::string, RemoteGame> RommCatalog::sRemoteGames;
std::unordered_map<std::string, int> RommCatalog::sRomIds;
std::unordered_map<std::string, RemoteGame> RommCatalog::sKnownGames;
std::set<std::string> RommCatalog::sDefinedSystems;
std::map<std::string, std::string> RommCatalog::sSystemFullNames;

std::string getLibraryDir(const std::string& baseUrl)
{
	return getServerCacheDir(baseUrl) + "/library";
}

bool RommCatalog::hasGamesFor(const std::string& systemName)
{
	return sActive && sSystemsWithGames.find(systemName) != sSystemsWithGames.cend();
}

std::set<std::string> RommCatalog::getDefinedSystems()
{
	std::unique_lock<std::mutex> lock(sMutex);
	return sDefinedSystems;
}

std::string RommCatalog::getSystemFullName(const std::string& systemName)
{
	std::unique_lock<std::mutex> lock(sMutex);

	auto it = sSystemFullNames.find(systemName);
	return it == sSystemFullNames.cend() ? systemName : it->second;
}

bool RommCatalog::getKnownGame(const std::string& path, RemoteGame& game)
{
	std::unique_lock<std::mutex> lock(sMutex);

	auto it = sKnownGames.find(path);
	if (it == sKnownGames.cend())
		return false;

	game = it->second;
	return true;
}

void RommCatalog::registerRemote(const std::string& path, const RemoteGame& game)
{
	std::unique_lock<std::mutex> lock(sMutex);
	sRemoteGames[path] = game;
}

int RommCatalog::getRomId(const std::string& path)
{
	std::unique_lock<std::mutex> lock(sMutex);

	auto it = sRomIds.find(path);
	return it == sRomIds.cend() ? 0 : it->second;
}

std::string RommCatalog::getSystemPath(const std::string& systemName)
{
	std::unique_lock<std::mutex> lock(sMutex);

	auto it = sSystemPaths.find(systemName);
	return it == sSystemPaths.cend() ? "" : it->second;
}

std::set<std::string> RommCatalog::getSystemExtensions(const std::string& systemName)
{
	std::unique_lock<std::mutex> lock(sMutex);

	auto it = sSystemExtensions.find(systemName);
	return it == sSystemExtensions.cend() ? std::set<std::string>() : it->second;
}

size_t RommCatalog::getInjectedCount()
{
	std::unique_lock<std::mutex> lock(sMutex);
	return sRemoteGames.size();
}

bool RommCatalog::getRemoteGame(const std::string& path, RemoteGame& game)
{
	std::unique_lock<std::mutex> lock(sMutex);

	auto it = sRemoteGames.find(path);
	if (it == sRemoteGames.cend())
		return false;

	game = it->second;
	return true;
}
}   // namespace Romm
