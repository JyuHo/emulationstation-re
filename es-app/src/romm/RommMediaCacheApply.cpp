// Shows a media that was downloaded for a game: in its metadata, then in the lists.
#include "romm/RommMediaCache.h"

#include "FileData.h"
#include "Log.h"
#include "SystemData.h"
#include "Window.h"
#include "es_rust_romm_catalog.h"
#include "romm/RommMedia.h"
#include "romm/RommSync.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

#include <memory>
#include <string>

using Utils::RustText::text;

namespace
{
	FileData* findRemote(const std::string& path)
	{
		for (auto system : SystemData::sSystemVector)
		{
			if (!system->isGameSystem() || system->isCollection() || system->getRootFolder() == nullptr)
				continue;
			FileData* game = system->getRootFolder()->FindByPath(path);
			if (game != nullptr && game->isRemote())
				return game;
		}
		return nullptr;
	}

	void setMedia(FileData* game, const Romm::MediaInfo& media, const std::string& file, int image)
	{
		MetaDataList& metadata = game->getMetadata();
		const bool hasImage = !metadata.get(MetaDataId::Image).empty();
		const EsRommTarget target = es_romm_media_apply_target(static_cast<int>(media.type), image, media.imageOnly, hasImage);
		if (target != ES_ROMM_TARGET_NOTHING)
			metadata.set(target == ES_ROMM_TARGET_IMAGE ? MetaDataId::Image : media.metadata, file);
		metadata.resetChangedFlag();
	}

	bool isAt(FileData* entry, const FileData* game)
	{
		return entry != nullptr && entry->getSourceFileData() == game;
	}

	// The list keeps its place: only the details, or the tile of the game, are drawn again. Returns whether it has the game
	bool refresh(IGameListView& list, FileData* game, const std::string& file, bool isOnScreen)
	{
		if (isOnScreen && isAt(list.getCursor(), game))
		{
			list.refreshDetails(file);   // the grid also draws its tile again
			return true;
		}
		for (auto entry : list.getFileDataEntries())
			if (isAt(entry, game))
			{
				list.refreshEntry(entry, file);
				return true;
			}
		// The basic list shows no media
		if (isOnScreen)
			list.onFileChanged(game, FILE_METADATA_CHANGED);
		return false;
	}

	// In the list on the screen, and in the one of the system of the game, which ES keeps
	bool refreshLists(FileData* game, const std::string& file)
	{
		ViewController* views = ViewController::get();
		if (views == nullptr)
			return false;

		std::shared_ptr<IGameListView> shown;
		if (views->getState().viewing == ViewController::GAME_LIST)
			shown = views->getGameListView(views->getState().getSystem(), false);
		const bool isShown = shown != nullptr && refresh(*shown, game, file, true);

		const auto own = views->getGameListView(game->getSystem(), false);
		if (own != nullptr && own != shown)
			refresh(*own, game, file, false);
		return isShown;
	}

	void apply(const std::string& path, Romm::Media type, const std::string& file, int image)
	{
		FileData* game = findRemote(path);
		if (game == nullptr)
			return;

		// It did not exist when ES last looked: its tile would stay empty
		Utils::FileSystem::FileSystemCache::reset(file);
		const Romm::MediaInfo& media = Romm::mediaInfo(type);
		setMedia(game, media, file, image);
		const bool isShown = refreshLists(game, file);
		LOG(LogDebug) << "RomM: " << media.key << " fetched on demand for " << path << (isShown ? ", shown" : "");
	}
}   // namespace

void Romm::showMedia(EsText game, int32_t media, EsText file, int32_t image) noexcept
{
	Window* window = RommSync::getWindow();
	if (window == nullptr)
	{
		LOG(LogWarning) << "RomM: no window to show the fetched media";
		return;
	}
	window->postToUiThread([path = text(game), type = static_cast<Media>(media), name = text(file), image]
	    { apply(path, type, name, image); });
}
