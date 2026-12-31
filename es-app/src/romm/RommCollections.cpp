#include "romm/RommCollections.h"
#include "romm/RommConfig.h"

#include "Log.h"
#include "GamesFolder.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>

// The rules that turn the selected collections into ES collections are in Rust
// (rust/es-utils/src/romm_collections.rs): this file reads and writes the snapshot and gives the
// settings and the lines of the games to Rust.

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::string getCollectionsSnapshotPath(const std::string& baseUrl)
	{
		return getServerCacheDir(baseUrl) + "/collections.xml";
	}

	bool writeCollectionsSnapshot(const std::string& path, const std::vector<RommCollection>& collections)
	{
		std::vector<EsRommSnapshotCollection> native;
		std::vector<std::vector<EsRommSnapshotGame>> games;
		native.reserve(collections.size());
		games.reserve(collections.size());
		for (const auto& c : collections)
		{
			std::vector<EsRommSnapshotGame> collectionGames;
			collectionGames.reserve(c.games.size());
			for (const auto& g : c.games)
				collectionGames.push_back({ view(g.first), view(g.second) });
			games.push_back(std::move(collectionGames));
			const auto& own = games.back();
			native.push_back({ view(c.key), c.smart, c.favorite, c.mine, view(c.owner), view(c.name), view(c.updatedAt), own.data(), own.size() });
		}
		return es_romm_collections_write(view(path), native.data(), native.size());
	}

	bool readCollectionsSnapshot(const std::string& path, std::vector<RommCollection>& collections)
	{
		if (!Utils::FileSystem::exists(path, false))
			return false;

		const bool isRead = es_romm_collections_read(view(path), &collections, [](void* out, const EsRommSnapshotCollection* collection)
		    {
			    auto& list = *static_cast<std::vector<RommCollection>*>(out);
			    RommCollection c;
			    c.key = text(collection->key);
			    c.smart = collection->smart;
			    c.favorite = collection->favorite;
			    c.mine = collection->mine;
			    c.owner = text(collection->owner);
			    c.name = text(collection->name);
			    c.updatedAt = text(collection->updated);
			    for (size_t i = 0; i < collection->count; ++i)
				    c.games.emplace_back(text(collection->games[i].system), text(collection->games[i].file));
			    list.push_back(std::move(c)); });
		if (!isRead)
			LOG(LogError) << "RomM: unable to parse " << path;
		return isRead;
	}

	namespace
	{
		struct ApplyContext
		{
			std::vector<std::string> keys;
			std::vector<std::string> hidden;
			std::vector<std::string> systems;
			std::vector<std::string> paths;
			std::vector<EsRommCollectionSystemPath> nativePaths;
			std::vector<EsText> keyViews;
			std::vector<EsText> hiddenViews;
		};

		void lineOfGame(void* /*context*/, EsText path, void* out, EsAppend append) noexcept
		{
			const std::string line = GamesFolder::lineOfGame(text(path));
			append(out, reinterpret_cast<const uint8_t*>(line.data()), line.size());
		}

		void getSetting(void* /*context*/, EsText name, void* out, EsAppend append) noexcept
		{
			const std::string value = Settings::getInstance()->getString(text(name));
			append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
		}

		void setSetting(void* /*context*/, EsText name, EsText value) noexcept
		{
			Settings::getInstance()->setString(text(name), text(value));
		}

		void saveSettings(void* /*context*/) noexcept
		{
			Settings::getInstance()->saveFile();
		}

		void logInfo(void* /*context*/, EsText message) noexcept
		{
			LOG(LogInfo) << text(message);
		}
	}   // namespace

	void applyEsCollections(const RommConfig& config, bool active, const std::map<std::string, std::string>& systemPaths)
	{
		ApplyContext context;
		context.keys.assign(config.collections.cbegin(), config.collections.cend());
		context.hidden.assign(config.hiddenSystems.cbegin(), config.hiddenSystems.cend());
		for (const auto& item : systemPaths)
		{
			context.systems.push_back(item.first);
			context.paths.push_back(item.second);
		}
		for (size_t i = 0; i < context.systems.size(); i++)
			context.nativePaths.push_back({ view(context.systems[i]), view(context.paths[i]) });
		for (const auto& key : context.keys)
			context.keyViews.push_back(view(key));
		for (const auto& system : context.hidden)
			context.hiddenViews.push_back(view(system));

		const EsRommCollectionsHost host = { &context, lineOfGame, getSetting, setSetting, saveSettings, logInfo };
		const std::string baseUrl = config.baseUrl();
		const std::string collectionsFolder = Utils::FileSystem::getGenericPath(Paths::getDataPath() + "/collections");
		const std::string ownedManifest = getConfigDirectory() + "/collections-owned.txt";
		const std::string snapshot = getCollectionsSnapshotPath(baseUrl);
		const std::string configDir = getConfigDirectory();

		es_romm_apply_es_collections(active, view(snapshot), view(collectionsFolder), view(ownedManifest), view(configDir),
		    { context.keyViews.data(), context.keyViews.size() }, { context.hiddenViews.data(), context.hiddenViews.size() },
		    context.nativePaths.data(), context.nativePaths.size(), &host);
	}
}   // namespace Romm
