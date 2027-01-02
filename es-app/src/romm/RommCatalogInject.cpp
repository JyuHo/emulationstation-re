// Injection of the RomM library into a system: the rules are in Rust
// (rust/es-utils/src/romm_catalog_inject.rs); this file gives it the games and their metadata of ES.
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

#include <string>
#include <unordered_map>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	namespace
	{
		struct InjectContext
		{
			SystemData* system;
			std::unordered_map<std::string, FileData*>& fileMap;
		};

		uint8_t existingKind(void* context, EsText path) noexcept
		{
			auto& ctx = *static_cast<InjectContext*>(context);
			auto existing = ctx.fileMap.find(text(path));
			if (existing == ctx.fileMap.cend())
				return 0;
			return existing->second->getType() == GAME ? 2 : 1;
		}

		void* gameOf(void* context, EsText path) noexcept
		{
			auto& ctx = *static_cast<InjectContext*>(context);
			auto existing = ctx.fileMap.find(text(path));
			if (existing == ctx.fileMap.cend() || existing->second->getType() != GAME)
				return nullptr;
			return existing->second;
		}

		void* createGame(void* context, EsText path)
		{
			auto& ctx = *static_cast<InjectContext*>(context);
			return findOrCreateGame(ctx.system, text(path), ctx.fileMap);
		}

		bool fileExists(void* /*context*/, EsText path) noexcept
		{
			return Utils::FileSystem::exists(text(path), false);
		}

		void setRemote(void* /*context*/, void* game) noexcept
		{
			static_cast<FileData*>(game)->setRemote(true);
		}

		void setMetadata(void* /*context*/, void* game, int32_t field, EsText value)
		{
			MetaDataList& md = static_cast<FileData*>(game)->getMetadata();
			md.set(static_cast<MetaDataId>(field), text(value));
		}

		void getMetadata(void* /*context*/, void* game, int32_t field, void* out, EsAppend append) noexcept
		{
			const std::string value = static_cast<FileData*>(game)->getMetadata().get(static_cast<MetaDataId>(field));
			append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
		}

		bool wasChanged(void* /*context*/, void* game) noexcept
		{
			return static_cast<FileData*>(game)->getMetadata().wasChanged();
		}

		void resetChanged(void* /*context*/, void* game) noexcept
		{
			static_cast<FileData*>(game)->getMetadata().resetChangedFlag();
		}

		void convertGenre(void* /*context*/, void* game)
		{
			Genres::convertGenreToGenreIds(&static_cast<FileData*>(game)->getMetadata());
		}
	}   // namespace

	void RommCatalog::inject(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap, bool afterGamelist)
	{
		if (!hasGamesFor(system->getName()))
			return;

		const std::string systemName = system->getName();
		const std::string snapshotPath = getLibraryDir(getBaseUrl()) + "/" + systemName + ".xml";

		InjectContext context{ system, fileMap };
		const EsRommInjectHost host = { &context, existingKind, gameOf, createGame, fileExists, setRemote, setMetadata,
			getMetadata, wasChanged, resetChanged, convertGenre };
		EsRommInjectResult result{};
		es_romm_catalog_inject(view(systemName), view(system->getStartPath()), view(snapshotPath), afterGamelist,
		    view(getCacheRoot()), &host, &result);

		if (!result.parsed)
		{
			LOG(LogError) << "RomM: unable to parse " << snapshotPath;
			return;
		}

		LOG(LogInfo) << "RomM: " << systemName << " : " << result.added << " remote games added";
	}
}   // namespace Romm
