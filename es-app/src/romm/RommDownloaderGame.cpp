#include "romm/RommDownloader.h"

#ifdef BATOCERA
#include <sys/wait.h>
#endif

#include <algorithm>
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
	std::string switchUpdateDir(const std::string& gamePath);
#endif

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
			for (auto& part : remote.parts)
				if (part.path != sheetName)
					Utils::FileSystem::removeFile(systemDir + "/" + part.path);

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

#ifdef BATOCERA
		if (remote.kind == "psn")
		{
			if (!downloadPsn(remote, path, config, progress, cancel, error))
				return false;
		}
		else
#endif
		    if (remote.kind == "loose")
		{
			if (!downloadLoosePlaylist(remote, path, config, progress, cancel, error))
				return false;
		}
		// NOLINTNEXTLINE(readability-misleading-indentation): the preceding else is inside #ifdef BATOCERA
		else if (!remote.kind.empty() && remote.kind != "ps3addons" && remote.kind != "switchaddons")
		{
			if (!downloadParts(remote, path, config, progress, cancel, error))
				return false;
		}
		// NOLINTNEXTLINE(readability-misleading-indentation): the preceding else is inside #ifdef BATOCERA
		else
		{
			std::string query;
			es_romm_content_request(remote.romId, Utils::RustText::view(remote.fileName), remote.fileId, &query, Utils::RustText::append);

			LOG(LogInfo) << "RomM: downloading rom " << remote.romId << " to " << path;

			HttpResult res = client.download(query, path, progress, cancel);

			if (!res.ok())
			{
				if (res.cancelled)
					error = _("DOWNLOAD CANCELLED");
				else if (res.unauthorized())
					error = _("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN");
				else
					error = _("DOWNLOAD FAILED") + "\n" + errorDetail(res);

				return false;
			}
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
		bool known = RommCatalog::getKnownGame(source->getPath(), remote);   // downloaded just now, or already on the device

		std::string placedAt[(size_t)Media::Count];
		auto cachedFile = [&](Media type)
		{
			size_t i = mediaIndex(type);
			return known && !remote.mediaFile[i].empty() ? getMediaCacheDir(config.baseUrl(), type) + "/" + remote.mediaFile[i] : std::string();
		};

		const std::string largeCover = cachedFile(Media::CoverLarge);
		const bool hasLargeCover = !largeCover.empty() && Utils::FileSystem::exists(largeCover, false);

		for (auto& m : allMedia())
		{
			size_t i = mediaIndex(m.type);
			std::string cached = cachedFile(m.type);
			if (cached.empty() || !Utils::FileSystem::exists(cached, false))
				continue;

			// The large cover (DOWNLOAD ALONG WITH ROM) takes the small one's place next to the rom
			if (m.type == Media::Cover && hasLargeCover)
			{
				Utils::FileSystem::removeFile(cached);
				continue;
			}

			MetaDataId field = m.type == Media::CoverLarge ? MetaDataId::Image : m.metadata;
			std::string ext = Utils::FileSystem::getExtension(cached);
			std::string target = Scraper::getSaveAsPath(source, field, ext);

			// A name of its own (<name>-mix, -mixv2, -screenshot...): the ES scraper's would be another media's
			if (!m.saveSuffix.empty())
			{
				const std::string scraperTarget = target;
				target.clear();
				es_romm_media_suffix_name(Utils::RustText::view(scraperTarget), Utils::RustText::view(m.saveSuffix), Utils::RustText::view(ext), &target, Utils::RustText::append);
			}

			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(target));

			// Same file system in practice (/userdata): a rename; a copy otherwise
			bool placed = Utils::FileSystem::renameFile(cached, target, true);
			if (!placed && Utils::FileSystem::copyFile(cached, target))
			{
				Utils::FileSystem::removeFile(cached);
				placed = true;
			}

			if (!placed)
				continue;

			placedAt[i] = target;

			if (!m.imageOnly || m.type == Media::CoverLarge)
				source->setMetadata(field, target);
		}

		Media image;
		if (config.imageMedia(image) && !placedAt[mediaIndex(image)].empty())
			source->setMetadata(MetaDataId::Image, placedAt[mediaIndex(image)]);

		// Persist the RomM metadata in the gamelist, like a scraped game
		source->getMetadata().setDirty();
		saveToGamelistRecovery(source);
	}
}   // namespace Romm
