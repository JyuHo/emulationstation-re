#include "romm/RommSyncRunInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommMedia.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <string>
#include <utility>
#include <vector>

namespace Romm
{
	namespace SyncRun
	{
		using Utils::RustText::text;
		using Utils::RustText::view;
		using Utils::RustText::views;

		namespace
		{
			struct CandidateOut
			{
				std::vector<int>* games;
				std::set<int>* pinned;
			};

			void addCandidate(void* out, int32_t rom, bool isPinned)
			{
				auto& target = *static_cast<CandidateOut*>(out);
				if (isPinned)
					target.pinned->insert(rom);
				else
					target.games->push_back(rom);
			}
		}   // namespace

		void removeStaleMedia(const std::unordered_map<int, CatalogRecord>& previous,
		    const std::unordered_map<int, CatalogRecord>& records, const std::string& baseUrl)
		{
			std::vector<RecordBacking> previousBacking, recordBacking;
			const std::vector<EsRommSyncSnapshotRecord> previousNative = nativeRecords(previous, previousBacking);
			const std::vector<EsRommSyncSnapshotRecord> recordNative = nativeRecords(records, recordBacking);

			std::vector<std::string> mediaDirs;
			for (const MediaInfo& media : allMedia())
				mediaDirs.push_back(getMediaCacheDir(baseUrl, media.type));
			const std::vector<EsText> dirViews = views(mediaDirs);
			std::vector<std::string> stale;
			es_romm_sync_stale_media(previousNative.data(), previousNative.size(), recordNative.data(), recordNative.size(),
			    { dirViews.data(), dirViews.size() },
			    [](EsText path) noexcept
			    { return Utils::FileSystem::isDirectory(text(path)); }, &stale,
			    [](void* out, EsText path)
			    { static_cast<std::vector<std::string>*>(out)->emplace_back(text(path)); });
			for (const std::string& file : stale)
				Utils::FileSystem::removeFile(file);
		}

		void selectMediaGames(const std::unordered_map<int, CatalogRecord>& records,
		    const std::set<std::string>& hiddenSystems, const std::set<std::string>& collections,
		    const std::string& snapshotPath, std::vector<const CatalogRecord*>& games, std::set<int>& pinned)
		{
			std::vector<RecordBacking> recordBacking;
			const std::vector<EsRommSyncSnapshotRecord> recordNative = nativeRecords(records, recordBacking);

			std::vector<EsText> hiddenViews;
			hiddenViews.reserve(hiddenSystems.size());
			for (const std::string& system : hiddenSystems)
				hiddenViews.push_back(view(system));
			std::vector<EsText> collectionViews;
			collectionViews.reserve(collections.size());
			for (const std::string& key : collections)
				collectionViews.push_back(view(key));

			std::vector<int> gameIds;
			CandidateOut out{ &gameIds, &pinned };
			es_romm_sync_candidates(recordNative.data(), recordNative.size(), { hiddenViews.data(), hiddenViews.size() },
			    { collectionViews.data(), collectionViews.size() }, view(snapshotPath), nullptr,
			    [](void* /*context*/, EsText system, void* out, EsAppend append) noexcept
			    {
				    const std::string path = RommCatalog::getSystemPath(text(system));
				    append(out, reinterpret_cast<const uint8_t*>(path.data()), path.size());
			    },
			    [](EsText path) noexcept
			    { return Utils::FileSystem::exists(text(path), false); }, &out, addCandidate);

			games.clear();
			games.reserve(gameIds.size());
			for (int rom : gameIds)
			{
				auto found = records.find(rom);
				if (found != records.cend())
					games.push_back(&found->second);
			}
		}
	}   // namespace SyncRun
}   // namespace Romm
