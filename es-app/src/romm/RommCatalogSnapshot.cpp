// Snapshot files of the RomM library: one XML per system, with one <rom> per game. The attributes
// carry the RomM-only data (ids, parts, media URLs and cache files) that must not be copied into
// the user's gamelist.xml; it is plain XML, so the file stays readable. The XML is read and written
// in Rust (rust/es-utils/src/romm_catalog.rs).
#include "romm/RommCatalog.h"

#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace Romm
{
	namespace
	{
		struct Backing
		{
			std::vector<EsRommCatalogPart> parts;
			std::vector<EsRommCatalogMedia> medias;
			std::vector<EsText> discs;
		};
	}   // namespace

	bool writeSnapshotFile(const std::string& path, const std::string& system, const std::vector<CatalogRecord>& records)
	{
		using Utils::RustText::view;
		std::vector<Backing> backing;
		std::vector<EsRommCatalogRecord> native;
		backing.reserve(records.size());
		native.reserve(records.size());

		for (const CatalogRecord& r : records)
		{
			Backing b;
			b.parts.reserve(r.parts.size());
			for (const auto& part : r.parts)
				b.parts.push_back({ part.id, view(part.path), part.size, part.romId });

			b.medias.reserve(static_cast<size_t>(Media::Count));
			for (size_t i = 0; i < static_cast<size_t>(Media::Count); i++)
				b.medias.push_back({ view(r.mediaUrl[i]), view(r.mediaFile[i]), r.mediaSize[i] });

			b.discs.reserve(r.discs.size());
			for (const auto& disc : r.discs)
				b.discs.push_back(view(disc));

			backing.push_back(std::move(b));
			const Backing& own = backing.back();

			EsRommCatalogRecord n{};
			n.romId = r.romId;
			n.platformId = r.platformId;
			n.fileId = r.fileId;
			n.size = r.size;
			n.system = view(r.system);
			n.fileName = view(r.fileName);
			n.updatedAt = view(r.updatedAt);
			n.inPlaylist = r.inPlaylist;
			n.kind = view(r.kind);
			n.folderName = view(r.folderName);
			n.parts = own.parts.data();
			n.partsCount = own.parts.size();
			n.discs = { own.discs.data(), own.discs.size() };
			n.medias = own.medias.data();
			n.mediasCount = own.medias.size();
			n.cheevosId = r.cheevosId;
			n.cheevosHash = view(r.cheevosHash);
			n.name = view(r.name);
			n.description = view(r.desc);
			n.releaseDate = view(r.releaseDate);
			n.developer = view(r.developer);
			n.publisher = view(r.publisher);
			n.genre = view(r.genre);
			n.players = view(r.players);
			n.rating = view(r.rating);
			native.push_back(n);
		}

		const bool isSaved = es_romm_catalog_write(view(path), view(system), native.data(), native.size());
		if (!isSaved)
			LOG(LogError) << "RomM: unable to write " << path;

		return isSaved;
	}

	bool readSnapshotFile(const std::string& path, std::vector<CatalogRecord>& records)
	{
		using Utils::RustText::text;
		const bool isRead = es_romm_catalog_read(Utils::RustText::view(path), &records, [](void* out, const EsRommCatalogRecord* record)
		    {
			    auto& list = *static_cast<std::vector<CatalogRecord>*>(out);
			    CatalogRecord r;
			    r.romId = record->romId;
			    r.platformId = record->platformId;
			    r.fileId = record->fileId;
			    r.size = record->size;
			    r.system = text(record->system);
			    r.fileName = text(record->fileName);
			    r.updatedAt = text(record->updatedAt);
			    r.inPlaylist = record->inPlaylist;
			    r.kind = text(record->kind);
			    r.folderName = text(record->folderName);

			    for (size_t i = 0; i < record->partsCount; ++i)
			    {
				    const EsRommCatalogPart& part = record->parts[i];
				    r.parts.push_back({ part.id, text(part.path), part.size, part.romId });
			    }

			    for (size_t i = 0; i < record->discs.count; ++i)
				    r.discs.emplace_back(text(record->discs.items[i]));

			    for (size_t i = 0; i < record->mediasCount && i < static_cast<size_t>(Media::Count); ++i)
			    {
				    const EsRommCatalogMedia& media = record->medias[i];
				    r.mediaUrl[i] = text(media.url);
				    r.mediaFile[i] = text(media.file);
				    r.mediaSize[i] = media.size;
			    }

			    r.cheevosId = record->cheevosId;
			    r.cheevosHash = text(record->cheevosHash);
			    r.name = text(record->name);
			    r.desc = text(record->description);
			    r.releaseDate = text(record->releaseDate);
			    r.developer = text(record->developer);
			    r.publisher = text(record->publisher);
			    r.genre = text(record->genre);
			    r.players = text(record->players);
			    r.rating = text(record->rating);
			    list.push_back(std::move(r)); });

		if (!isRead)
			LOG(LogError) << "RomM: unable to parse " << path;

		return isRead;
	}
}   // namespace Romm
