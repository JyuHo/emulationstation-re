// Injection of the RomM library into a system: the snapshot records become remote games in the
// file map, with their metadata, cached media, favorite flag and achievements. The injected data
// is flagged remote and never written to gamelist.xml. The state of the catalog is in Rust:
// rust/es-utils/src/romm_catalog_state.rs.
#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"

#include "FileData.h"
#include "Gamelist.h"
#include "Genres.h"
#include "Log.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace Romm
{
	namespace
	{
		EsRommRemoteGame nativeRemote(const CatalogRecord& r, const std::string& fileName, std::vector<EsRommCatalogPart>& parts,
		    std::vector<EsRommCatalogMedia>& medias, std::vector<EsText>& discs)
		{
			using Utils::RustText::view;
			parts.reserve(r.parts.size());
			for (const auto& part : r.parts)
				parts.push_back({ part.id, view(part.path), part.size, part.romId });
			medias.reserve((size_t)Media::Count);
			for (size_t i = 0; i < (size_t)Media::Count; i++)
				medias.push_back({ view(r.mediaUrl[i]), view(r.mediaFile[i]), r.mediaSize[i] });
			discs.reserve(r.discs.size());
			for (const auto& disc : r.discs)
				discs.push_back(view(disc));

			EsRommRemoteGame remote{};
			remote.romId = r.romId;
			remote.fileId = r.fileId;
			remote.size = r.size;
			remote.fileName = view(fileName);
			remote.kind = view(r.kind);
			remote.folderName = view(r.folderName);
			remote.parts = parts.data();
			remote.partsCount = parts.size();
			remote.discs = { discs.data(), discs.size() };
			remote.medias = medias.data();
			remote.mediasCount = medias.size();
			return remote;
		}
	}   // namespace

	void RommCatalog::inject(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap, bool afterGamelist)
	{
		if (!hasGamesFor(system->getName()))
			return;

		std::vector<CatalogRecord> records;
		if (!readSnapshotFile(getLibraryDir(getBaseUrl()) + "/" + system->getName() + ".xml", records))
			return;

		const std::string startPath = system->getStartPath();
		const std::string systemName = system->getName();
		const int imageMedia = es_romm_catalog_image_media();

		std::string mediaDirs[(size_t)Media::Count];
		for (size_t i = 0; i < (size_t)Media::Count; i++)
			es_romm_catalog_media_dir(i, &mediaDirs[i], Utils::RustText::append);

		// RomM favorite, for RomM games and for the same games already on the device.
		// Never written to gamelist.xml: re-applied at every load (RomM is the source).
		auto applyExtras = [&](FileData* game, const CatalogRecord& /*r*/, const std::string& fileName)
		{
			MetaDataList& md = game->getMetadata();
			bool changed = false;

			if (es_romm_catalog_is_favorite(Utils::RustText::view(systemName), Utils::RustText::view(fileName)))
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
				if (r.mediaFile[i].empty() || !es_romm_catalog_is_cached(i, Utils::RustText::view(r.mediaFile[i])))
					return;

				std::string current = md.get(id);
				if (!stale || current.empty() || Utils::String::startsWith(current, cache))
					md.set(id, mediaDirs[i] + "/" + r.mediaFile[i]);
			};

			for (auto& m : allMedia())
				if (!m.imageOnly)
					setMedia(m.metadata, mediaIndex(m.type));

			if (imageMedia >= 0)
				setMedia(MetaDataId::Image, (size_t)imageMedia);
		};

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

			std::vector<EsRommCatalogPart> parts;
			std::vector<EsRommCatalogMedia> medias;
			std::vector<EsText> discs;
			const EsRommRemoteGame remote = nativeRemote(r, fileName, parts, medias, discs);

			auto existing = fileMap.find(path);
			if (existing != fileMap.cend())
			{
				// Normal mode: this entry comes from the disk scan, the local file wins.
				// ParseGamelistOnly mode: it may come from a gamelist.xml entry (user data saved
				// on a remote game) : keep its metadata, flag it remote if the file is missing.
				if (afterGamelist && existing->second->getType() == GAME && !Utils::FileSystem::exists(path, false))
				{
					existing->second->setRemote(true);
					es_romm_catalog_register_remote(Utils::RustText::view(path), &remote);

					MetaDataList& md = existing->second->getMetadata();
					bool changed = md.wasChanged();
					applyMedia(md, r, true);
					if (!changed)
						md.resetChangedFlag();
				}

				if (existing->second->getType() == GAME)
				{
					applyExtras(existing->second, r, fileName);
					es_romm_catalog_set_known(Utils::RustText::view(path), &remote, r.romId);
				}

				continue;
			}

			// In ParseGamelistOnly mode the disk is not scanned: a local file absent from gamelist.xml stays local
			if (afterGamelist && Utils::FileSystem::exists(path, false))
				continue;

			FileData* game = findOrCreateGame(system, path, fileMap);
			if (game == nullptr)
				continue;   // unknown extension for this system, outside its folder, or arcade asset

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

			es_romm_catalog_register_remote(Utils::RustText::view(path), &remote);
			es_romm_catalog_set_known(Utils::RustText::view(path), &remote, r.romId);
			added++;
		}

		LOG(LogInfo) << "RomM: " << system->getName() << " : " << added << " remote games added";
	}
}   // namespace Romm
