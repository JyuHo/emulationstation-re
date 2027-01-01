// Refresh of a game after its media were fetched on demand: the cache file is attached to the
// metadata of the game, and the visible list is asked to redraw the tile or the details.
#include "es_rust_romm_media_rules.h"
#include "romm/RommMediaCache.h"
#include "romm/RommMediaCacheInternal.h"

#include "FileData.h"
#include "Log.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

#include <set>
#include <string>

namespace Romm
{
	namespace detail
	{
		// UI thread: the media are in the cache, the game shows them (if it is still loaded)
		void applyFetched(const std::string& path, Media type, const std::string& file, int imageIndex)
		{
			for (auto system : SystemData::sSystemVector)
			{
				if (!system->isGameSystem() || system->isCollection() || system->getRootFolder() == nullptr)
					continue;

				FileData* game = system->getRootFolder()->FindByPath(path);
				if (game == nullptr || !game->isRemote())
					continue;

				const MediaInfo& m = mediaInfo(type);
				MetaDataList& md = game->getMetadata();

				// The file did not exist when ES last looked: forget that, or the tile would stay empty
				Utils::FileSystem::FileSystemCache::reset(file);

				switch (es_romm_media_apply_target((int)type, imageIndex, m.imageOnly,
				    !md.get(MetaDataId::Image).empty()))
				{
				case 1:
					md.set(MetaDataId::Image, file);   // the image shown
					break;
				case 2:
					md.set(m.metadata, file);
					break;
				default:
					break;
				}

				md.resetChangedFlag();

				// Redrawn in place: the list on screen and the game's own system list (kept in memory). The
				// selected entry gets its details redrawn, another entry its tile.
				bool shown = false;
				ViewController* vc = ViewController::get();
				if (vc != nullptr)
				{
					std::set<IGameListView*> done;
					auto refresh = [&](SystemData* listSystem, bool onScreen)
					{
						auto view = vc->getGameListView(listSystem, false);
						if (view == nullptr || !done.insert(view.get()).second)
							return;

						bool refreshed = false;
						FileData* cursor = view->getCursor();
						if (onScreen && cursor != nullptr && cursor->getSourceFileData() == game)
						{
							view->refreshDetails(file);   // the grid also redraws the selected tile
							refreshed = true;
							shown = true;
						}
						else
						{
							for (auto entry : view->getFileDataEntries())
							{
								if (entry != nullptr && entry->getSourceFileData() == game)
								{
									view->refreshEntry(entry, file);
									refreshed = true;
									shown = shown || onScreen;
									break;
								}
							}
						}

						// Views without a media refresh (the basic list) reload their entry
						if (onScreen && !refreshed)
							view->onFileChanged(game, FILE_METADATA_CHANGED);
					};

					if (vc->getState().viewing == ViewController::GAME_LIST)
						refresh(vc->getState().getSystem(), true);

					refresh(system, false);
				}

				LOG(LogDebug) << "RomM: " << m.key << " fetched on demand for " << path << (shown ? ", shown" : "");
				return;
			}
		}
	}   // namespace detail
}   // namespace Romm
