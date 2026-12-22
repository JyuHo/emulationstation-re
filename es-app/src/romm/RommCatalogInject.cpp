// Injection of the RomM library into a system: the snapshot records become remote games in the
// file map, with their metadata, cached media, favorite flag and achievements. The injected data
// is flagged remote and never written to gamelist.xml.
#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"

#include "FileData.h"
#include "Genres.h"
#include "Log.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <string>
#include <unordered_map>
#include <vector>

// Defined in Gamelist.cpp (not exposed in Gamelist.h)
FileData* findOrCreateFile(SystemData* system, const std::string& path, FileType type, std::unordered_map<std::string, FileData*>& fileMap);

namespace Romm
{
	void RommCatalog::inject(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap, bool afterGamelist)
	{
		if (!hasGamesFor(system->getName()))
			return;

		std::vector<CatalogRecord> records;
		if (!readSnapshotFile(getLibraryDir(sBaseUrl) + "/" + system->getName() + ".xml", records))
			return;

		const std::string startPath = system->getStartPath();
		const std::string systemName = system->getName();

		// RomM favorite, for RomM games and for the same games already on the device.
		// Never written to gamelist.xml: re-applied at every load (RomM is the source).
		auto applyExtras = [&](FileData* game, const CatalogRecord& r, const std::string& fileName)
		{
			MetaDataList& md = game->getMetadata();
			bool changed = false;

			if (!sFavoriteKeys.empty() && sFavoriteKeys.find(systemName + "/" + fileName) != sFavoriteKeys.cend())
			{
				md.set(MetaDataId::Favorite, "true");
				changed = true;
			}

			if (changed)
				md.resetChangedFlag();
		};

		// Media cached from the library; IMAGE SHOWN: the chosen media is the ES image when the game
		// has it (else the cover). stale: a gamelist.xml entry (ParseGamelistOnly), only replaced when
		// empty or another file of RomM's cache, so the user's own pictures stay.
		auto applyMedia = [&](MetaDataList& md, const CatalogRecord& r, bool stale)
		{
			std::string cache = getCacheRoot() + "/";
			auto setMedia = [&](MetaDataId id, size_t i)
			{
				if (r.mediaFile[i].empty() || sCachedMedia[i].find(r.mediaFile[i]) == sCachedMedia[i].cend())
					return;

				std::string current = md.get(id);
				if (!stale || current.empty() || Utils::String::startsWith(current, cache))
					md.set(id, sMediaDir[i] + "/" + r.mediaFile[i]);
			};

			for (auto& m : allMedia())
				if (!m.imageOnly)
					setMedia(m.metadata, mediaIndex(m.type));

			if (sImageMedia >= 0)
				setMedia(MetaDataId::Image, (size_t)sImageMedia);
		};

		std::unordered_map<std::string, RemoteGame> registered;
		std::unordered_map<std::string, int> romIds;
		std::unordered_map<std::string, RemoteGame> known;
		int added = 0;

		for (auto& r : records)
		{
			// A disc listed by a loose playlist: the playlist is the game
			if (r.inPlaylist > 0)
				continue;

			// Never let a server-provided name escape the system folder
			std::string fileName = Utils::FileSystem::getFileName(r.fileName);
			if (fileName.empty() || fileName == "." || fileName == "..")
				continue;

			std::string path = Utils::FileSystem::getGenericPath(startPath + "/" + fileName);   // NOLINT(performance-inefficient-string-concatenation)

			RemoteGame remote;
			remote.romId = r.romId;
			remote.fileId = r.fileId;
			remote.size = r.size;
			remote.fileName = fileName;
			for (size_t i = 0; i < (size_t)Media::Count; i++)
			{
				remote.mediaUrl[i] = r.mediaUrl[i];
				remote.mediaFile[i] = r.mediaFile[i];
			}

			remote.kind = r.kind;
			remote.folderName = r.folderName;
			remote.parts = r.parts;
			remote.discs = r.discs;

			auto existing = fileMap.find(path);
			if (existing != fileMap.cend())
			{
				// Normal mode: this entry comes from the disk scan, the local file wins.
				// ParseGamelistOnly mode: it may come from a gamelist.xml entry (user data saved
				// on a remote game) : keep its metadata, flag it remote if the file is missing.
				if (afterGamelist && existing->second->getType() == GAME && !Utils::FileSystem::exists(path, false))
				{
					existing->second->setRemote(true);
					registered[path] = remote;

					MetaDataList& md = existing->second->getMetadata();
					bool changed = md.wasChanged();
					applyMedia(md, r, true);
					if (!changed)
						md.resetChangedFlag();
				}

				if (existing->second->getType() == GAME)
				{
					applyExtras(existing->second, r, fileName);
					romIds[path] = r.romId;   // a RomM game already on the device
					known[path] = remote;
				}

				continue;
			}

			// In ParseGamelistOnly mode the disk is not scanned: a local file absent from gamelist.xml stays local
			if (afterGamelist && Utils::FileSystem::exists(path, false))
				continue;

			FileData* game = findOrCreateFile(system, path, GAME, fileMap);
			if (game == nullptr)
				continue;   // unknown extension for this system, or outside its folder

			if (game->getParent() == nullptr)
			{
				// Arcade asset (bios, device...) : findOrCreateFile did not attach it to the tree
				delete game;
				continue;
			}

			game->setRemote(true);

			MetaDataList& md = game->getMetadata();
			if (!r.name.empty())
				md.set(MetaDataId::Name, r.name);
			if (!r.desc.empty())
				md.set(MetaDataId::Desc, r.desc);
			if (!r.releaseDate.empty())
				md.set(MetaDataId::ReleaseDate, r.releaseDate);
			if (!r.developer.empty())
				md.set(MetaDataId::Developer, r.developer);
			if (!r.publisher.empty())
				md.set(MetaDataId::Publisher, r.publisher);
			if (!r.genre.empty())
				md.set(MetaDataId::Genre, r.genre);
			if (!r.players.empty())
				md.set(MetaDataId::Players, r.players);
			if (!r.rating.empty())
				md.set(MetaDataId::Rating, r.rating);

			// RetroAchievements: trophy icon, "has achievements" filter, saved to gamelist.xml after download
			if (r.cheevosId > 0)
				md.set(MetaDataId::CheevosId, std::to_string(r.cheevosId));
			if (!r.cheevosHash.empty())
				md.set(MetaDataId::CheevosHash, r.cheevosHash);

			applyMedia(md, r, false);

			applyExtras(game, r, fileName);

			Genres::convertGenreToGenreIds(&md);

			// Injected data must never be written into the user's gamelist.xml
			md.resetChangedFlag();

			registered[path] = remote;
			romIds[path] = r.romId;
			known[path] = remote;
			added++;
		}

		{
			std::unique_lock<std::mutex> lock(sMutex);
			for (auto& item : registered)
				sRemoteGames[item.first] = item.second;

			for (auto& item : romIds)
				sRomIds[item.first] = item.second;

			for (auto& item : known)
				sKnownGames[item.first] = item.second;
		}

		LOG(LogInfo) << "RomM: " << system->getName() << " : " << added << " remote games added";
	}
}   // namespace Romm
