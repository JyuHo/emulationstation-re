#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommHostLibrary.h"

#include "GamesFolder.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace Romm
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	static const char* const SHOWN = "CollectionSystemsCustom";

	std::string getCollectionsSnapshotPath(const std::string& baseUrl)
	{
		return getServerCacheDir(baseUrl) + "/collections.xml";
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

	void collectionsFolder(void* out, EsAppend append) noexcept
	{
		RommHostLibrary::give(Utils::FileSystem::getGenericPath(Paths::getDataPath() + "/collections"), out, append);
	}

	void shownCollections(void* out, EsAppend append) noexcept
	{
		RommHostLibrary::give(Settings::getInstance()->getString(SHOWN), out, append);
	}

	void showCollections(EsText names) noexcept
	{
		Settings::getInstance()->setString(SHOWN, text(names));
		Settings::getInstance()->saveFile();
	}

	void gameLine(EsText path, void* out, EsAppend append) noexcept
	{
		RommHostLibrary::give(GamesFolder::lineOfGame(text(path)), out, append);
	}
}   // namespace Romm
