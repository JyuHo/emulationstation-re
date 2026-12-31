#include "romm/RommDownloader.h"
#include "romm/RommDownloaderInternal.h"

#ifdef BATOCERA
#include <sys/wait.h>
#endif

#include <algorithm>
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "romm/RommSync.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "es_rust.h"
#include "scrapers/Scraper.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"
#include <vector>

namespace Romm
{
	using Utils::RustText::text;
	using Utils::RustText::views;

	std::string getDownloadedRecordPath()
	{
		return getConfigDirectory() + "/downloaded.txt";
	}

	void recordDownloaded(const std::string& path, bool downloaded)
	{
		es_romm_downloaded_record(Utils::RustText::view(getDownloadedRecordPath()), Utils::RustText::view(path), downloaded);
	}

	bool isDownloadedFromRomm(const std::string& path)
	{
		return es_romm_downloaded_has(Utils::RustText::view(getDownloadedRecordPath()), Utils::RustText::view(path));
	}

	// Every list showing the game, including the custom collections bundle the broadcast does not reach
	void refreshGameViews(FileData* source)
	{
		if (ViewController::get() == nullptr)
			return;

		ViewController::get()->onFileChanged(source, FILE_METADATA_CHANGED);

		if (CollectionSystemManager::get() != nullptr)
		{
			SystemData* bundle = CollectionSystemManager::get()->getCustomCollectionsBundle();
			if (bundle != nullptr && bundle->getRootFolder() != nullptr && bundle->getRootFolder()->FindByPath(source->getPath()) != nullptr)
			{
				auto view = ViewController::get()->getGameListView(bundle, false);
				if (view != nullptr)
					view->onFileChanged(source, FILE_METADATA_CHANGED);
			}
		}
	}

	bool onGameDeleted(FileData* game)
	{
		if (game == nullptr || game->getType() != GAME)
			return false;

		FileData* source = game->getSourceFileData();
		const std::string path = source->getPath();

		RemoteGame remote;
		if (!RommCatalog::getKnownGame(path, remote) || Utils::FileSystem::exists(path, false))
			return false;   // not a RomM game, or its file is still there

		// Playlist games: ES deleted the playlist and the discs it lists; the game folder is ours
		// (a download refuses to write into an existing folder)
		std::string folder;
		if (remote.kind == "m3u" && es_romm_playlist_folder(Utils::RustText::view(path), Utils::RustText::view(remote.folderName), &folder, Utils::RustText::append))
			Utils::FileSystem::deleteDirectoryFiles(folder, true);

		// Loose playlists: ES removes the playlist before reading the discs it lists, so it cannot
		// remove them; their names are known here
		if (remote.kind == "loose")
		{
			std::vector<std::string> partPaths;
			for (auto& part : remote.parts)
				partPaths.push_back(part.path);
			const std::vector<EsText> partViews = views(partPaths);
			std::vector<std::string> files;
			es_romm_loose_playlist_files(Utils::RustText::view(path), { partViews.data(), partViews.size() }, &files,
			    [](void* out, EsText file)
			    { static_cast<std::vector<std::string>*>(out)->emplace_back(text(file)); });
			for (const auto& file : files)
				Utils::FileSystem::removeFile(file);
		}

		// Media fields pointing to files ES just deleted
		MetaDataList& md = source->getMetadata();
		for (const auto& mdd : md.getMDD())
			if (md.getType(mdd.id) == MetaDataType::MD_PATH && !md.get(mdd.id).empty() && !Utils::FileSystem::exists(md.get(mdd.id), false))
				md.set(mdd.id, "");

		RommCatalog::registerRemote(path, remote);
		source->setRemote(true);
		recordDownloaded(path, false);

		LOG(LogInfo) << "RomM: " << path << " deleted from the device, offered for download again";

		refreshGameViews(source);
		return true;
	}

	// Loose playlist: its discs (games of their own for RomM) beside it in the system folder, then the
	// playlist itself, last. Discs already there are kept; on failure, the discs this download
	// created are removed.
	bool downloadLoosePlaylist(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, std::string& error)
	{
		const std::string systemDir = Utils::FileSystem::getParent(path);

		long long total = 0;
		for (auto& part : remote.parts)
			total += part.size;

		long long done = 0;
		std::vector<std::string> created;
		RommClient client(config);

		auto fail = [&](const HttpResult& res)
		{
			setDownloadError(res, error);

			for (auto& file : created)
				Utils::FileSystem::removeFile(file);

			return false;
		};

		LOG(LogInfo) << "RomM: downloading playlist " << remote.fileName << " (" << remote.parts.size() << " games) to " << systemDir;

		for (auto& part : remote.parts)
		{
			std::string dest;
			es_romm_loose_destination(Utils::RustText::view(systemDir), Utils::RustText::view(part.path), &dest, Utils::RustText::append);
			if (Utils::FileSystem::exists(dest, false))
			{
				done += part.size;   // already on the device
				continue;
			}

			int romId = part.romId > 0 ? part.romId : remote.romId;
			std::string query;
			es_romm_content_request(romId, Utils::RustText::view(Utils::FileSystem::getFileName(part.path)), part.id, &query, Utils::RustText::append);

			HttpResult res = client.download(query, dest, [&](int, long long bytes)
			    {
				if (progress != nullptr)
				{
					long long now = done + bytes;
					progress(es_romm_download_progress(now, total), now);
				} }, cancel);

			if (!res.ok() || !Utils::FileSystem::exists(dest, false))
				return fail(res);

			created.push_back(dest);
			done += part.size;
		}

		// The playlist last: the game appears only once its discs are there
		std::string query;
		es_romm_content_request(remote.romId, Utils::RustText::view(remote.fileName), remote.fileId, &query, Utils::RustText::append);

		HttpResult res = client.download(query, path, nullptr, cancel);
		if (!res.ok() || !Utils::FileSystem::exists(path, false))
			return fail(res);

		Utils::FileSystem::FileSystemCache::reset();
		return true;
	}
}   // namespace Romm
