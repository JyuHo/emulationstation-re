// Turning a RomM rom into a snapshot record: the file to launch, the metadata shown in the lists, the
// achievements identifiers, and the media names in the cache. The rules are in Rust
// (rust/es-utils/src/romm_record.rs, romm_packages.rs for the PS3 and the Switch). It runs on the
// fetch workers, so it only reads its arguments and the mapping.
#include "es_rust.h"
#include "romm/RommSyncInternal.h"

#include "romm/RommCatalog.h"

#include "Log.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Romm
{
	using Utils::RustText::text;
	using Utils::RustText::view;

#ifdef BATOCERA
	static constexpr bool HAS_PACKAGES = true;
#else
	static constexpr bool HAS_PACKAGES = false;
#endif

	static void setRecord(void* out, const EsRommRecord* from) noexcept
	{
		CatalogRecord& r = *static_cast<CatalogRecord*>(out);
		r.romId = from->game;
		r.fileId = from->file;
		r.size = from->size;
		r.fileName = text(from->fileName);
		r.kind = text(from->kind);
		r.folderName = text(from->folderName);
		r.discs = Utils::RustText::texts(from->discs);
		for (size_t i = 0; i < from->parts.count; ++i)
		{
			const EsRommPart& part = from->parts.items[i];
			r.parts.push_back({ part.id, text(part.path), part.size, 0 });
		}

		for (size_t i = 0; i < std::min(from->medias.count, (size_t)Media::Count); ++i)
		{
			const EsRommSlot& media = from->medias.items[i];
			r.mediaUrl[i] = text(media.url);
			r.mediaFile[i] = text(media.file);
			r.mediaSize[i] = media.size;
		}

		r.cheevosId = from->achievements;
		r.cheevosHash = text(from->achievementsHash);
		r.name = text(from->name);
		r.desc = text(from->description);
		r.releaseDate = text(from->releaseDate);
		r.developer = text(from->developer);
		r.publisher = text(from->publisher);
		r.genre = text(from->genre);
		r.players = text(from->players);
		r.rating = text(from->rating);
	}

	static bool findStored(const void* context, EsText path, int64_t* size) noexcept
	{
		const StoredMedia& stored = *static_cast<const StoredMedia*>(context);
		const auto file = stored.find(text(path));
		if (file == stored.cend())
			return false;

		*size = file->second;
		return true;
	}

	bool toRecord(const Utils::Json::Value& rom, const std::map<int, std::string>& mapping, CatalogRecord& r, long long& updatedEpoch,
	    const StoredMedia* stored)
	{
		r.platformId = Json::smallInteger(rom, "platform_id", 0);
		r.updatedAt = Json::str(rom, "updated_at");
		updatedEpoch = parseIsoUtc(r.updatedAt);

		const auto system = mapping.find(r.platformId);
		if (system == mapping.cend() || !rom.exists())
			return false;

		r.system = system->second;
		const std::set<std::string> extensions = RommCatalog::getSystemExtensions(r.system);
		const std::vector<EsText> accepted = Utils::RustText::views(extensions);
		const EsRommStored files = { stored, findStored };
		const EsRommShown shown = es_romm_record(rom.document(), rom.index(), view(r.system), { accepted.data(), accepted.size() },
		    HAS_PACKAGES, stored != nullptr ? &files : nullptr, &r, setRecord);
		if (shown == ES_ROMM_UNSUPPORTED)
			LOG(LogInfo) << "RomM: " << Json::str(rom, "fs_name") << " (" << r.system << "): multi-file game this system cannot show, skipped";

		return shown == ES_ROMM_SHOWN;
	}
}   // namespace Romm
