#include "romm/RommDownloader.h"
#include "romm/RommDownloaderInternal.h"

#include <set>
#include <mutex>
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "romm/RommSync.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "scrapers/Scraper.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include <vector>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;
	using Utils::RustText::views;

#ifdef BATOCERA
	static constexpr bool HAS_PACKAGES = true;
#else
	static constexpr bool HAS_PACKAGES = false;
#endif

	// Helpers implemented in RommDownloader.cpp / RommDownloaderBatocera.cpp.
	bool downloadParts(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, std::string& error);
	bool downloadLoosePlaylist(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, std::string& error);
	int fetchMediaWithRom(const RemoteGame& remote, const RommConfig& config, RommClient& client, const std::atomic<bool>* cancel, bool fresh);
	void refreshGameViews(FileData* source);
	void recordDownloaded(const std::string& path, bool downloaded);
#ifdef BATOCERA
	bool downloadPsn(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, std::string& error);
	void installPs3Addons(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel);
	void downloadSwitchAddons(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel);
#endif

	namespace
	{
		bool pathExists(EsText path) noexcept
		{
			return Utils::FileSystem::exists(text(path), false);
		}

		void addRemoval(void* out, EsText path)
		{
			static_cast<std::vector<std::string>*>(out)->emplace_back(text(path));
		}

		struct PlacementAction
		{
			bool remove = false;
			Media media = Media::Cover;
			std::string cached;
			std::string target;
			bool setsMetadata = false;
			bool isImage = false;
		};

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

	void onGameDeleting(FileData* game)
	{
		if (game == nullptr || game->getType() != GAME)
			return;

		std::string path = game->getSourceFileData()->getPath();
		RemoteGame remote;
		if (!RommCatalog::getKnownGame(path, remote) || !Utils::FileSystem::exists(path, false))
			return;

		// A sheet's tracks: ES deletes a sheet before reading it for the tracks it lists, so it never
		// finds them. The files RomM lists for the game are removed here.
		if (remote.kind == "sheet")
		{
			const std::string systemDir = Utils::FileSystem::getParent(path);
			const std::string sheetName = Utils::FileSystem::getFileName(path);
			std::vector<std::string> partPaths;
			for (const auto& part : remote.parts)
				partPaths.push_back(part.path);
			const std::vector<EsText> partViews = views(partPaths);
			std::vector<std::string> tracks;
			es_romm_sheet_tracks(view(systemDir), view(sheetName), { partViews.data(), partViews.size() }, &tracks, addRemoval);
			for (const auto& track : tracks)
				Utils::FileSystem::removeFile(track);

			return;
		}

#ifdef BATOCERA
		// Switch: its updates and DLC go with it
		if (remote.kind == "switchaddons")
		{
			const std::string root = switchUpdateDir(path);
			for (auto& part : remote.parts)
				Utils::FileSystem::removeFile(root + "/" + part.path);

			return;
		}

		if (remote.kind != "psn")
			return;

		std::string output;
		runCommand(std::string(PS3_INSTALLER) + " uninstall " + shellQuote(path), output);
		LOG(LogInfo) << "RomM: " << PS3_INSTALLER << " uninstall " << path << ": " << Utils::String::trim(output);
#endif
	}

	bool downloadGame(const std::string& path, const std::function<void(int, long long)>& progress,
	    const std::atomic<bool>* cancel, std::string& error)
	{
		RemoteGame remote;
		if (!RommCatalog::getRemoteGame(path, remote))
		{
			error = _("THIS GAME IS NOT AVAILABLE ON ROMM");
			return false;
		}

		RommConfig config = RommConfig::load();
		if (!config.isPaired())
		{
			error = _("THIS DEVICE IS NOT PAIRED WITH ROMM");
			return false;
		}

		std::string folder = Utils::FileSystem::getParent(path);
		if (!Utils::FileSystem::createDirectory(folder))
		{
			error = _("UNABLE TO CREATE FOLDER") + " " + folder;
			return false;
		}

		RommClient client(config);
		const uint8_t kind = es_romm_download_kind(view(remote.kind), HAS_PACKAGES);

#ifdef BATOCERA
		if (kind == 3)
		{
			if (!downloadPsn(remote, path, config, progress, cancel, error))
				return false;
		}
		else
#endif
		    if (kind == 2)
		{
			if (!downloadLoosePlaylist(remote, path, config, progress, cancel, error))
				return false;
		}
		// NOLINTNEXTLINE(readability-misleading-indentation): the preceding else is inside #ifdef BATOCERA
		else if (kind == 1)
		{
			if (!downloadParts(remote, path, config, progress, cancel, error))
				return false;
		}
		// NOLINTNEXTLINE(readability-misleading-indentation): the preceding else is inside #ifdef BATOCERA
		else
		{
			std::string query;
			es_romm_content_request(remote.romId, view(remote.fileName), remote.fileId, &query, append);

			LOG(LogInfo) << "RomM: downloading rom " << remote.romId << " to " << path;

			HttpResult res = client.download(query, path, progress, cancel);

			if (!res.ok())
				return setDownloadError(res, error);
		}

		if (!Utils::FileSystem::exists(path, false))
		{
			error = _("DOWNLOAD FAILED");
			return false;
		}

#ifdef BATOCERA
		if (remote.kind == "ps3addons" && !(cancel != nullptr && cancel->load()))
			installPs3Addons(remote, path, config, progress, cancel);

		if (remote.kind == "switchaddons" && !(cancel != nullptr && cancel->load()))
			downloadSwitchAddons(remote, path, config, progress, cancel);
#endif

		fetchMediaWithRom(remote, config, client, cancel, false);

		return true;
	}

	static void placeMediaAndSave(FileData* source);

	void onGameDownloaded(FileData* game, bool refreshViews)
	{
		if (game == nullptr)
			return;

		FileData* source = game->getSourceFileData();
		if (source == nullptr)
			return;

		source->setRemote(false);
		Utils::FileSystem::FileSystemCache::reset();

		recordDownloaded(source->getPath(), true);
		placeMediaAndSave(source);

		if (CollectionSystemManager::get() != nullptr)
			CollectionSystemManager::get()->refreshCollectionSystems(source);

		if (refreshViews)
			refreshGameViews(source);
	}

	bool downloadGameMedia(const std::string& path, const std::atomic<bool>* cancel, std::string& error)
	{
		RemoteGame remote;
		if (!RommCatalog::getKnownGame(path, remote))
		{
			error = _("THIS GAME IS NOT IN ROMM");
			return false;
		}

		RommConfig config = RommConfig::load();
		if (!config.isUsable())
		{
			error = _("ROMM IS NOT CONFIGURED");
			return false;
		}

		RommClient client(config);
		fetchMediaWithRom(remote, config, client, cancel, true);

		if (cancel != nullptr && cancel->load())
		{
			error = _("DOWNLOAD CANCELLED");
			return false;
		}

		return true;
	}

	void onGameMediaDownloaded(FileData* game)
	{
		if (game == nullptr || game->getSourceFileData() == nullptr)
			return;

		Utils::FileSystem::FileSystemCache::reset();
		placeMediaAndSave(game->getSourceFileData());
	}

	void onGameMediaDownloadedAt(const std::string& path)
	{
		for (auto system : SystemData::sSystemVector)
		{
			if (!system->isGameSystem() || system->isCollection() || system->getRootFolder() == nullptr)
				continue;

			FileData* game = system->getRootFolder()->FindByPath(path);
			if (game != nullptr && game->getType() == GAME && !game->isRemote())
			{
				Utils::FileSystem::FileSystemCache::reset();
				placeMediaAndSave(game->getSourceFileData());
				return;
			}
		}
	}

	static void placeMediaAndSave(FileData* source)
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
