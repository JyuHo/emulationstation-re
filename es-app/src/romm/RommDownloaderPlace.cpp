#include "romm/RommDownloaderInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"
#include "romm/RommMedia.h"

#include "FileData.h"
#include "Gamelist.h"
#include "es_rust.h"
#include "scrapers/Scraper.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <string>
#include <vector>

namespace Romm
{
	using Utils::RustText::text;
	using Utils::RustText::view;
	using Utils::RustText::views;

	namespace
	{
		struct PlacementAction
		{
			bool remove = false;
			Media media = Media::Cover;
			std::string cached;
			std::string target;
			bool setsMetadata = false;
			bool isImage = false;
		};

		bool pathExists(EsText path) noexcept
		{
			return Utils::FileSystem::exists(text(path), false);
		}

		void addPlacement(void* out, uint8_t kind, int32_t media, EsText cached, EsText target, bool setsMetadata, bool isImage)
		{
			PlacementAction action;
			action.remove = kind == 0;
			action.media = static_cast<Media>(media);
			action.cached = text(cached);
			action.target = text(target);
			action.setsMetadata = setsMetadata;
			action.isImage = isImage;
			static_cast<std::vector<PlacementAction>*>(out)->push_back(std::move(action));
		}

		struct SaveAsContext
		{
			FileData* source;
		};

		void saveAsPath(void* context, int32_t media, EsText extension, void* out, EsAppend append)
		{
			const Media type = static_cast<Media>(media);
			const MetaDataId field = type == Media::CoverLarge ? MetaDataId::Image : mediaInfo(type).metadata;
			const std::string target = Scraper::getSaveAsPath(static_cast<SaveAsContext*>(context)->source, field, text(extension));
			append(out, reinterpret_cast<const uint8_t*>(target.data()), target.size());
		}
	}   // namespace

	void placeMediaAndSave(FileData* source)
	{
		// Cached media move next to the rom, where the ES scraper puts them
		RommConfig config = RommConfig::load();
		RemoteGame remote;
		const bool known = RommCatalog::getKnownGame(source->getPath(), remote);   // downloaded just now, or already on the device

		std::vector<std::string> directories;
		std::vector<std::string> files;
		directories.reserve((size_t)Media::Count);
		files.reserve((size_t)Media::Count);
		const std::string baseUrl = config.baseUrl();
		for (const MediaInfo& m : allMedia())
		{
			const size_t i = mediaIndex(m.type);
			directories.push_back(getMediaCacheDir(baseUrl, m.type));
			files.push_back(known ? remote.mediaFile[i] : std::string());
		}
		const std::vector<EsText> dirViews = views(directories);
		const std::vector<EsText> fileViews = views(files);

		Media imageMedia;
		const int image = config.imageMedia(imageMedia) ? static_cast<int>(mediaIndex(imageMedia)) : -1;
		SaveAsContext context{ source };
		std::vector<PlacementAction> actions;
		es_romm_download_placement_plan({ dirViews.data(), dirViews.size() }, { fileViews.data(), fileViews.size() }, image,
		    pathExists, &context, saveAsPath, &actions, addPlacement);

		std::string placedImage;
		for (const PlacementAction& action : actions)
		{
			if (action.remove)
			{
				Utils::FileSystem::removeFile(action.cached);
				continue;
			}

			const MediaInfo& m = mediaInfo(action.media);
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(action.target));

			// Same file system in practice (/userdata): a rename; a copy otherwise
			bool placed = Utils::FileSystem::renameFile(action.cached, action.target, true);
			if (!placed && Utils::FileSystem::copyFile(action.cached, action.target))
			{
				Utils::FileSystem::removeFile(action.cached);
				placed = true;
			}

			if (!placed)
				continue;

			MetaDataId field = m.type == Media::CoverLarge ? MetaDataId::Image : m.metadata;
			if (action.setsMetadata)
				source->setMetadata(field, action.target);
			if (action.isImage)
				placedImage = action.target;
		}

		if (!placedImage.empty())
			source->setMetadata(MetaDataId::Image, placedImage);

		// Persist the RomM metadata in the gamelist, like a scraped game
		source->getMetadata().setDirty();
		saveToGamelistRecovery(source);
	}
}   // namespace Romm
