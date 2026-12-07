// Catalog preparation: read the system list before ES loads its systems and remember the folders,
// extensions and full names to use for RomM games. The library snapshot and the collections
// snapshot are read here as well, so the rest of the catalog works from memory.
#include "romm/RommCatalog.h"

#include "Paths.h"
#include "Log.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommMediaCache.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <pugixml.hpp>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace Romm
{
	// Runs before ES loads its systems. The system folders, extensions and full names come from the
	// same XML, the cached covers and the collections snapshot from the RomM cache directory, and the
	// collections guard writes (or clears) the ES collections on every path out of this function.
	void RommCatalog::prepare(pugi::xml_node& systemList)
	{
		sActive = false;
		sBaseUrl.clear();
		sSystemsWithGames.clear();
		for (size_t i = 0; i < (size_t)Media::Count; i++)
		{
			sMediaDir[i].clear();
			sCachedMedia[i].clear();
		}
		sFavoriteKeys.clear();

		std::map<std::string, std::string> systemPaths;   // rom folder of every system, for media and downloads
		std::map<std::string, std::set<std::string>> systemExtensions;

		{
			std::unique_lock<std::mutex> lock(sMutex);
			sRemoteGames.clear();
			sRomIds.clear();
			sKnownGames.clear();
			sDefinedSystems.clear();
			sSystemFullNames.clear();

			for (pugi::xml_node system = systemList.child("system"); system; system = system.next_sibling("system"))
			{
				std::string name = system.child("name").text().get();
				if (name.empty())
					continue;

				sDefinedSystems.insert(name);

				std::string fullName = system.child("fullname").text().get();
				sSystemFullNames[name] = fullName.empty() ? name : fullName;

				// Normalized exactly like SystemData::loadSystem, so collection lines match the games' paths
				std::string path = Utils::FileSystem::getGenericPath(system.child("path").text().get());
				if (!path.empty() && path[0] == '~')
				{
					path.erase(0, 1);
					path.insert(0, Paths::getHomePath());
					path = Utils::FileSystem::getCanonicalPath(path);
				}

				if (!path.empty())
					systemPaths[name] = path;

				// ".cue .CUE .m3u" -> { ".cue", ".m3u" }
				for (auto& ext : Utils::String::splitAny(system.child("extension").text().get(), " \t\r\n,", true))
					systemExtensions[name].insert(Utils::String::toLower(ext));
			}
		}

		{
			std::unique_lock<std::mutex> lock(sMutex);
			sSystemPaths = systemPaths;
			sSystemExtensions = systemExtensions;
		}

		RommConfig config = RommConfig::load();

		// RomM collections become ES collections, on every path out of here (removed when RomM is not usable).
		// This runs before ES loads its collections (loadConfig calls prepare first).
		bool libraryPresent = false;
		struct CollectionsGuard
		{
			const RommConfig& config;
			const bool& present;
			const std::map<std::string, std::string>& paths;

			~CollectionsGuard()
			{
				applyEsCollections(config, present, paths);
			}
		} collectionsGuard{ config, libraryPresent, systemPaths };

		if (!config.isUsable())
			return;

		sBaseUrl = config.baseUrl();

		std::string libraryDir = getLibraryDir(sBaseUrl);
		if (!Utils::FileSystem::isDirectory(libraryDir))
			return;

		libraryPresent = true;   // NOLINT(clang-analyzer-deadcode.DeadStores)

		for (const auto& file : Utils::FileSystem::getDirContent(libraryDir, false, false))
		{
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
				continue;

			std::string system = Utils::FileSystem::getStem(file);
			if (config.hiddenSystems.find(system) == config.hiddenSystems.cend())   // hidden in the RomM menu
				sSystemsWithGames.insert(system);
		}

		{
			Media image;
			sImageMedia = config.imageMedia(image) ? (int)mediaIndex(image) : -1;
		}

		configureOnDemand(config);   // media of a selected RomM game fetched when missing

		// Media already in the cache (shown for RomM games not on the device)
		for (auto& m : allMedia())
		{
			size_t i = mediaIndex(m.type);
			sMediaDir[i] = getMediaCacheDir(sBaseUrl, m.type);

			if (Utils::FileSystem::isDirectory(sMediaDir[i]))
				for (const auto& file : Utils::FileSystem::getDirContent(sMediaDir[i], false, false))
					sCachedMedia[i].insert(Utils::FileSystem::getFileName(file));
		}

		// RomM favorites (the user's own favorites collection) become ES favorites
		if (config.syncFavorites)
		{
			std::vector<RommCollection> collections;
			readCollectionsSnapshot(getCollectionsSnapshotPath(sBaseUrl), collections);

			for (auto& c : collections)
				if (c.favorite)
					for (auto& g : c.games)
						sFavoriteKeys.insert(g.first + "/" + g.second);
		}

		sActive = sSystemsWithGames.size() > 0;

		LOG(LogInfo) << "RomM: library snapshot for " << sSystemsWithGames.size() << " systems, " << sCachedMedia[mediaIndex(Media::Cover)].size() << " cached covers";
	}
}   // namespace Romm
