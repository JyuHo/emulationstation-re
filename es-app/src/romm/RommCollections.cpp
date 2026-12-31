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

#include <algorithm>
#include <set>

namespace Romm
{
	std::string getCollectionsSnapshotPath(const std::string& baseUrl)
	{
		return getServerCacheDir(baseUrl) + "/collections.xml";
	}

	bool writeCollectionsSnapshot(const std::string& path, const std::vector<RommCollection>& collections)
	{
		using Utils::RustText::view;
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
		using Utils::RustText::text;
		using Utils::RustText::view;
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

	static std::string collectionsFolder()
	{
		// same as getCollectionsFolder() in CollectionSystemManager.cpp
		return Utils::FileSystem::getGenericPath(Paths::getDataPath() + "/collections");
	}

	static std::string collectionFile(const std::string& esName)
	{
		return collectionsFolder() + "/custom-" + esName + ".cfg";
	}

	static std::string ownedManifestPath()
	{
		return getConfigDirectory() + "/collections-owned.txt";
	}

	static std::set<std::string> readOwned()
	{
		std::set<std::string> owned;
		std::string path = ownedManifestPath();
		if (!Utils::FileSystem::exists(path, false))
			return owned;

		for (auto& line : Utils::String::split(Utils::FileSystem::readAllText(path), '\n'))
		{
			std::string name = Utils::String::trim(line);
			if (!name.empty())
				owned.insert(name);
		}

		return owned;
	}

	void applyEsCollections(const RommConfig& config, bool active, const std::map<std::string, std::string>& systemPaths)
	{
		std::set<std::string> owned = readOwned();

		// ES name -> file content
		std::map<std::string, std::string> desired;

		if (active && !config.collections.empty())
		{
			std::vector<RommCollection> collections;
			readCollectionsSnapshot(getCollectionsSnapshotPath(config.baseUrl()), collections);

			std::sort(collections.begin(), collections.end(), [](const RommCollection& a, const RommCollection& b)
			    { return a.key < b.key; });

			for (auto& c : collections)
			{
				if (config.collections.find(c.key) == config.collections.cend())
					continue;

				// Never take the name of a collection made by the user (or of another RomM collection)
				const std::string esName = freeCollectionName(c, [&owned, &desired](const std::string& name)
				    {
					    const bool usedByUser = owned.find(name) == owned.cend() && Utils::FileSystem::exists(collectionFile(name), false);
					    return usedByUser || desired.find(name) != desired.cend(); });

				std::string content;
				for (auto& g : c.games)
				{
					auto sys = systemPaths.find(g.first);
					if (sys == systemPaths.cend())
						continue;

					std::string path = Utils::FileSystem::getGenericPath(sys->second + "/" + Utils::FileSystem::getFileName(g.second));

					// Games of hidden systems : only the downloaded ones are visible
					if (config.hiddenSystems.find(g.first) != config.hiddenSystems.cend() && !Utils::FileSystem::exists(path, false))
						continue;

					// Same format as ES writes it (CollectionSystemManager::saveCustomCollection)
					content += GamesFolder::lineOfGame(path) + "\n";
				}

				desired[esName] = content;
			}
		}

		// ES setting listing the custom collections to show
		std::vector<std::string> shown = Utils::String::split(Settings::getInstance()->getString("CollectionSystemsCustom"), ',', true);
		bool settingChanged = false;

		// Remove RomM collections no longer wanted
		for (auto& name : owned)
		{
			if (desired.find(name) != desired.cend())
				continue;

			Utils::FileSystem::removeFile(collectionFile(name));

			auto it = std::find(shown.begin(), shown.end(), name);
			if (it != shown.end())
			{
				shown.erase(it);
				settingChanged = true;
			}

			LOG(LogInfo) << "RomM: collection removed : " << name;
		}

		// Write the wanted ones (only when the content changed)
		if (!desired.empty())
			Utils::FileSystem::createDirectory(collectionsFolder());

		for (auto& item : desired)
		{
			std::string path = collectionFile(item.first);
			if (!Utils::FileSystem::exists(path, false) || Utils::FileSystem::readAllText(path) != item.second)
				writeFileAtomic(path, item.second);

			// Shown when created; afterwards the user's choice in ES collection settings is kept
			if (owned.find(item.first) == owned.cend() && std::find(shown.cbegin(), shown.cend(), item.first) == shown.cend())
			{
				shown.push_back(item.first);
				settingChanged = true;
			}
		}

		// Manifest of the collection files that belong to RomM
		if (desired.empty())
			Utils::FileSystem::removeFile(ownedManifestPath());
		else
		{
			std::string manifest;
			for (auto& item : desired)
				manifest += item.first + "\n";

			Utils::FileSystem::createDirectory(getConfigDirectory());
			writeFileAtomic(ownedManifestPath(), manifest);
		}

		if (settingChanged)
		{
			Settings::getInstance()->setString("CollectionSystemsCustom", Utils::String::vectorToCommaString(shown));
			Settings::getInstance()->saveFile();
		}

		if (!desired.empty() || !owned.empty())
		{
			LOG(LogInfo) << "RomM: " << desired.size() << " collections";
		}
	}
}   // namespace Romm
