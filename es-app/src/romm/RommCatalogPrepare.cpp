// Catalog preparation: read the system list before ES loads its systems and give it to the catalog in
// Rust (es-utils/src/romm_catalog_state.rs), which indexes the folders, extensions and full names and
// reads the library snapshot, the cached medias and the favorites. The collections guard writes (or
// clears) the ES collections on every path out of this function.
#include "romm/RommCatalog.h"

#include "GamesFolder.h"
#include "Log.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommMediaCache.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/XmlNode.h"

#include <map>
#include <string>
#include <vector>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;
	using Utils::RustText::views;

	void RommCatalog::prepare(const Utils::Xml::Node& systemList)
	{
		es_romm_catalog_begin();

		std::map<std::string, std::string> systemPaths;   // rom folder of every system, for the ES collections
		for (const auto& system : systemList.children("system"))
		{
			const std::string name = system.child("name").text();
			if (name.empty())
				continue;

			const std::string fullName = system.child("fullname").text();
			const std::string path = GamesFolder::ofSystem(system.child("path").text());
			if (!path.empty())
				systemPaths[name] = path;

			es_romm_catalog_add_system(view(name), view(fullName), view(path), view(system.child("extension").text()));
		}

		RommConfig config = RommConfig::load();
		const std::string baseUrl = config.baseUrl();

		// Paths of the media cache of this server, one per media type
		std::vector<std::string> mediaDirs;
		mediaDirs.reserve((size_t)Media::Count);
		for (const MediaInfo& m : allMedia())
			mediaDirs.push_back(getMediaCacheDir(baseUrl, m.type));
		const std::vector<EsText> mediaViews = views(mediaDirs);

		std::vector<EsText> hidden;
		hidden.reserve(config.hiddenSystems.size());
		for (const auto& system : config.hiddenSystems)
			hidden.push_back(view(system));

		Media image;
		const int imageMedia = config.imageMedia(image) ? (int)mediaIndex(image) : -1;
		const std::string libraryDir = getLibraryDir(baseUrl);
		const std::string collectionsSnapshot = getCollectionsSnapshotPath(baseUrl);

		const bool libraryPresent = es_romm_catalog_prepare_library(
		    config.isUsable(), view(baseUrl), view(libraryDir), view(collectionsSnapshot),
		    { mediaViews.data(), mediaViews.size() }, { hidden.data(), hidden.size() }, imageMedia, config.syncFavorites);

		configureOnDemand(config);   // media of a selected RomM game fetched when missing

		// RomM collections become ES collections on every path out of here (removed when RomM is not usable).
		applyEsCollections(config, libraryPresent, systemPaths);

		if (libraryPresent)
			LOG(LogInfo) << "RomM: library snapshot for " << es_romm_catalog_system_count() << " systems, "
			             << es_romm_catalog_cached_count(mediaIndex(Media::Cover)) << " cached covers";
	}
}   // namespace Romm
