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
	static std::mutex sDownloadedMutex;

	std::string getDownloadedRecordPath()
	{
		return getConfigDirectory() + "/downloaded.txt";
	}

	static std::set<std::string> readDownloaded()
	{
		std::set<std::string> paths;
		std::string file = getDownloadedRecordPath();
		if (Utils::FileSystem::exists(file, false))
			for (auto& line : Utils::String::split(Utils::FileSystem::readAllText(file), '\n', true))
				paths.insert(line);

		return paths;
	}

	static void writeDownloaded(const std::set<std::string>& paths)
	{
		std::string text;
		for (auto& path : paths)
			text += path + "\n";

		Utils::FileSystem::createDirectory(getConfigDirectory());
		writeFileAtomic(getDownloadedRecordPath(), text);
	}

	void recordDownloaded(const std::string& path, bool downloaded)
	{
		std::unique_lock<std::mutex> lock(sDownloadedMutex);

		std::set<std::string> paths = readDownloaded();
		bool changed = downloaded ? paths.insert(path).second : paths.erase(path) > 0;
		if (changed)
			writeDownloaded(paths);
	}

	bool isDownloadedFromRomm(const std::string& path)
	{
		std::unique_lock<std::mutex> lock(sDownloadedMutex);
		return readDownloaded().count(path) > 0;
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
		if (remote.kind == "m3u" && !remote.folderName.empty())
			Utils::FileSystem::deleteDirectoryFiles(Utils::FileSystem::getParent(path) + "/" + remote.folderName, true);

		// Loose playlists: ES removes the playlist before reading the discs it lists, so it cannot
		// remove them; their names are known here
		if (remote.kind == "loose")
			for (auto& part : remote.parts)
				Utils::FileSystem::removeFile(Utils::FileSystem::getParent(path) + "/" + Utils::FileSystem::getFileName(part.path));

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
			if (res.cancelled)
				error = _("DOWNLOAD CANCELLED");
			else if (res.unauthorized())
				error = _("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN");
			else
				error = _("DOWNLOAD FAILED") + "\n" + errorDetail(res);

			for (auto& file : created)
				Utils::FileSystem::removeFile(file);

			return false;
		};

		LOG(LogInfo) << "RomM: downloading playlist " << remote.fileName << " (" << remote.parts.size() << " games) to " << systemDir;

		for (auto& part : remote.parts)
		{
			std::string dest = systemDir + "/" + Utils::FileSystem::getFileName(part.path);
			if (Utils::FileSystem::exists(dest, false))
			{
				done += part.size;   // already on the device
				continue;
			}

			int romId = part.romId > 0 ? part.romId : remote.romId;
			std::string query = "/api/roms/" + std::to_string(romId) + "/content/" + HttpReq::urlEncode(Utils::FileSystem::getFileName(part.path)) +
			    "?file_ids=" + std::to_string(part.id);

			HttpResult res = client.download(query, dest, [&](int, long long bytes)
			    {
				if (progress != nullptr)
				{
					long long now = done + bytes;
					progress(total > 0 ? (int)std::min(100LL, now * 100 / total) : -1, now);
				} }, cancel);

			if (!res.ok() || !Utils::FileSystem::exists(dest, false))
				return fail(res);

			created.push_back(dest);
			done += part.size;
		}

		// The playlist last: the game appears only once its discs are there
		std::string query = "/api/roms/" + std::to_string(remote.romId) + "/content/" + HttpReq::urlEncode(remote.fileName) +
		    "?file_ids=" + std::to_string(remote.fileId);

		HttpResult res = client.download(query, path, nullptr, cancel);
		if (!res.ok() || !Utils::FileSystem::exists(path, false))
			return fail(res);

		Utils::FileSystem::FileSystemCache::reset();
		return true;
	}
}   // namespace Romm
