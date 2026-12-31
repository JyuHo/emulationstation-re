#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"
#include "romm/RommCollections.h"
#include "romm/RommMediaCache.h"

#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <string>
#include <vector>

// The state of the catalog, its systems and its remote games are in Rust (es-utils/src/romm_catalog_state.rs):
// this file only converts between the structures of C++ and the texts of the interface.

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	namespace
	{
		struct NativeBacking
		{
			std::vector<EsRommCatalogPart> parts;
			std::vector<EsRommCatalogMedia> medias;
			std::vector<EsText> discs;
		};

		EsRommRemoteGame nativeRemote(const RemoteGame& game, NativeBacking& backing)
		{
			backing.parts.reserve(game.parts.size());
			for (const auto& part : game.parts)
				backing.parts.push_back({ part.id, view(part.path), part.size, part.romId });

			backing.medias.reserve((size_t)Media::Count);
			for (size_t i = 0; i < (size_t)Media::Count; i++)
				backing.medias.push_back({ view(game.mediaUrl[i]), view(game.mediaFile[i]), 0 });

			backing.discs.reserve(game.discs.size());
			for (const auto& disc : game.discs)
				backing.discs.push_back(view(disc));

			EsRommRemoteGame native{};
			native.romId = game.romId;
			native.fileId = game.fileId;
			native.size = game.size;
			native.fileName = view(game.fileName);
			native.kind = view(game.kind);
			native.folderName = view(game.folderName);
			native.parts = backing.parts.data();
			native.partsCount = backing.parts.size();
			native.discs = { backing.discs.data(), backing.discs.size() };
			native.medias = backing.medias.data();
			native.mediasCount = backing.medias.size();
			return native;
		}

		void setRemoteGame(void* out, const EsRommRemoteGame* from) noexcept
		{
			RemoteGame& game = *static_cast<RemoteGame*>(out);
			game.romId = from->romId;
			game.fileId = from->fileId;
			game.size = from->size;
			game.fileName = text(from->fileName);
			game.kind = text(from->kind);
			game.folderName = text(from->folderName);
			game.parts.clear();
			for (size_t i = 0; i < from->partsCount; ++i)
			{
				const EsRommCatalogPart& part = from->parts[i];
				game.parts.push_back({ part.id, text(part.path), part.size, part.romId });
			}
			game.discs = Utils::RustText::texts(from->discs);
			const size_t medias = std::min(from->mediasCount, (size_t)Media::Count);
			for (size_t i = 0; i < medias; ++i)
			{
				game.mediaUrl[i] = text(from->medias[i].url);
				game.mediaFile[i] = text(from->medias[i].file);
			}
		}
	}   // namespace

	std::string getLibraryDir(const std::string& baseUrl)
	{
		return getServerCacheDir(baseUrl) + "/library";
	}

	bool RommCatalog::isActive()
	{
		return es_romm_catalog_active();
	}

	bool RommCatalog::hasGamesFor(const std::string& systemName)
	{
		return es_romm_catalog_has_games(view(systemName));
	}

	std::set<std::string> RommCatalog::getDefinedSystems()
	{
		std::set<std::string> systems;
		es_romm_catalog_defined_systems(&systems, [](void* out, EsText system) noexcept
		    { static_cast<std::set<std::string>*>(out)->insert(text(system)); });
		return systems;
	}

	std::string RommCatalog::getSystemFullName(const std::string& systemName)
	{
		std::string name;
		es_romm_catalog_system_full_name(view(systemName), &name, append);
		return name;
	}

	bool RommCatalog::getKnownGame(const std::string& path, RemoteGame& game)
	{
		return es_romm_catalog_get_known(view(path), &game, setRemoteGame);
	}

	void RommCatalog::registerRemote(const std::string& path, const RemoteGame& game)
	{
		NativeBacking backing;
		const EsRommRemoteGame native = nativeRemote(game, backing);
		es_romm_catalog_register_remote(view(path), &native);
	}

	int RommCatalog::getRomId(const std::string& path)
	{
		return es_romm_catalog_rom_id(view(path));
	}

	std::string RommCatalog::getSystemPath(const std::string& systemName)
	{
		std::string path;
		es_romm_catalog_system_path(view(systemName), &path, append);
		return path;
	}

	std::set<std::string> RommCatalog::getSystemExtensions(const std::string& systemName)
	{
		std::set<std::string> extensions;
		es_romm_catalog_system_extensions(view(systemName), &extensions, [](void* out, EsText extension) noexcept
		    { static_cast<std::set<std::string>*>(out)->insert(text(extension)); });
		return extensions;
	}

	bool RommCatalog::getRemoteGame(const std::string& path, RemoteGame& game)
	{
		return es_romm_catalog_get_remote(view(path), &game, setRemoteGame);
	}

	std::string RommCatalog::getBaseUrl()
	{
		std::string url;
		es_romm_catalog_base_url(&url, append);
		return url;
	}
}   // namespace Romm
