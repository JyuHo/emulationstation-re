#include "romm/RommCatalog.h"
#include "romm/RommCatalogConvert.h"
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
		return es_romm_catalog_get_known(view(path), &game, detail::setRemoteGameNative);
	}

	void RommCatalog::registerRemote(const std::string& path, const RemoteGame& game)
	{
		detail::NativeBacking backing;
		const EsRommRemoteGame native = detail::nativeRemote(game, backing);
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
		return es_romm_catalog_get_remote(view(path), &game, detail::setRemoteGameNative);
	}

	std::string RommCatalog::getBaseUrl()
	{
		std::string url;
		es_romm_catalog_base_url(&url, append);
		return url;
	}
}   // namespace Romm
