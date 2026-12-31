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
#include "utils/ZipFile.h"
#include <vector>

namespace Romm
{
	// Media fetched with the rom, into the cache (placeMediaAndSave moves them). fresh: replace cached copies.
	// Downloading helpers.
	//
	// Media are fetched alongside a rom into the shared media cache, multi-file
	// games are staged in a .rommpart folder and only renamed when every part
	// arrived, and loose playlists are written after their discs. A failed or
	// cancelled download removes the staging folder so the next retry starts
	// from a clean state.
	int fetchMediaWithRom(const RemoteGame& remote, const RommConfig& config, RommClient& client, const std::atomic<bool>* cancel, bool fresh)
	{
		int fetched = 0;

		for (auto& m : allMedia())
		{
			size_t i = mediaIndex(m.type);
			if (!config.fetchesWithRom(m.type) || remote.mediaFile[i].empty() || (cancel != nullptr && cancel->load()))
				continue;

			std::string dir = getMediaCacheDir(config.baseUrl(), m.type);
			std::string file = dir + "/" + remote.mediaFile[i];

			if (fresh)
				Utils::FileSystem::removeFile(file);
			else if (Utils::FileSystem::exists(file, false))
				continue;

			Utils::FileSystem::createDirectory(dir);

			const std::string& url = remote.mediaUrl[i];
			std::string mediaPath = Utils::String::startsWith(url, "/api/") ? url : coverPath(url);

			HttpResult media = client.download(mediaPath, file, nullptr, cancel);
			if (media.ok())
				fetched++;
			else if (!media.cancelled)
				LOG(LogWarning) << "RomM: " << m.key << " not downloaded for rom " << remote.romId << " : " << errorDetail(media);
		}

		return fetched;
	}

	// Multi-file game (RommCatalog.h): every file into <target>.rommpart/, renamed to <target> once all
	// are there, then (playlists) the .m3u written last. A failed or cancelled download leaves nothing.
	// Stages every file of a multi-file game, then renames the staging folder
	// to its final name. The .m3u playlist is written last so it never points
	// at missing discs.
	bool downloadParts(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, std::string& error)
	{
		const std::string systemDir = Utils::FileSystem::getParent(path);
		const std::string target = systemDir + "/" + remote.folderName;   // playlist: its discs folder; folder game: the game
		const std::string staging = target + ".rommpart";

		// Never write into a folder that is already there (files of the user)
		if (Utils::FileSystem::exists(target, false))
		{
			error = _("A FOLDER WITH THIS NAME ALREADY EXISTS") + "\n" + target;
			return false;
		}

		// A sheet's files go into the system folder: never over a file that is already there
		if (remote.kind == "sheet")
		{
			for (auto& part : remote.parts)
			{
				if (Utils::FileSystem::exists(systemDir + "/" + part.path, false))
				{
					error = _("A FILE WITH THIS NAME ALREADY EXISTS") + "\n" + part.path;
					return false;
				}
			}
		}

		Utils::FileSystem::deleteDirectoryFiles(staging, true);   // left by an interrupted download
		auto discard = [&staging]()
		{ Utils::FileSystem::deleteDirectoryFiles(staging, true); };

		long long total = 0;
		for (auto& part : remote.parts)
			total += part.size;

		long long done = 0;
		std::string ownPlaylist;   // the game's own .m3u, if RomM has one (relative to the game folder)
		RommClient client(config);

		LOG(LogInfo) << "RomM: downloading rom " << remote.romId << " (" << remote.parts.size() << " files) to " << target;

		for (auto& part : remote.parts)
		{
			if (cancel != nullptr && cancel->load())
			{
				error = _("DOWNLOAD CANCELLED");
				discard();
				return false;
			}

			std::string dest = staging + "/" + part.path;
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(dest));

			std::string query;
			es_romm_content_request(remote.romId, Utils::RustText::view(Utils::FileSystem::getFileName(part.path)), part.id, &query, Utils::RustText::append);

			HttpResult res = client.download(query, dest, [&](int, long long bytes)
			    {
				if (progress == nullptr)
					return;

				long long now = done + bytes;
				progress(total > 0 ? (int)std::min(100LL, now * 100 / total) : -1, now); }, cancel);

			if (!res.ok() || !Utils::FileSystem::exists(dest, false))
			{
				if (res.cancelled)
					error = _("DOWNLOAD CANCELLED");
				else if (res.unauthorized())
					error = _("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN");
				else
					error = _("DOWNLOAD FAILED") + "\n" + errorDetail(res);

				discard();
				return false;
			}

			done += part.size;

			if (remote.kind == "m3u" && Utils::String::toLower(Utils::FileSystem::getExtension(part.path)) == ".m3u" && ownPlaylist.empty())
				ownPlaylist = part.path;
		}

		// Playlist entries, relative to the system folder (where the .m3u goes)
		std::vector<std::string> entries;
		if (remote.kind == "m3u")
		{
			if (!ownPlaylist.empty())
			{
				// The game's own playlist: its lines are relative to its own folder. It is not kept in the
				// game folder, else ES would show it as a second game.
				std::string ownFile = staging + "/" + ownPlaylist;
				const std::string ownText = Utils::FileSystem::readAllText(ownFile);
				es_romm_playlist_entries(Utils::RustText::view(ownText), Utils::RustText::view(remote.folderName), Utils::RustText::view(ownPlaylist), &entries, [](void* out, EsText entry)
				    { static_cast<std::vector<std::string>*>(out)->emplace_back(Utils::RustText::text(entry)); });

				Utils::FileSystem::removeFile(ownFile);
			}

			if (entries.empty())
				for (auto& disc : remote.discs)
					entries.push_back(remote.folderName + "/" + disc);
		}

		// A sheet: its tracks into the system folder, the sheet last (the game appears once complete)
		if (remote.kind == "sheet")
		{
			const std::string sheetName = Utils::FileSystem::getFileName(path);
			for (int pass = 0; pass < 2; pass++)
			{
				for (auto& part : remote.parts)
				{
					if ((part.path == sheetName) != (pass == 1))
						continue;

					std::string to = systemDir + "/" + part.path;
					Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(to));
					Utils::FileSystem::renameFile(staging + "/" + part.path, to, false);
					if (!Utils::FileSystem::exists(to, false))
					{
						error = _("DOWNLOAD FAILED") + "\n" + to;
						discard();
						return false;
					}
				}
			}

			discard();
			Utils::FileSystem::FileSystemCache::reset();
			return true;
		}

		// renameFile reports success when the source is missing: check the result
		Utils::FileSystem::renameFile(staging, target, false);
		if (!Utils::FileSystem::isDirectory(target))
		{
			error = _("DOWNLOAD FAILED") + "\n" + target;
			discard();
			return false;
		}

		// The playlist last: the game appears only once complete
		if (remote.kind == "m3u")
		{
			std::vector<EsText> entryViews;
			entryViews.reserve(entries.size());
			for (const auto& entry : entries)
				entryViews.push_back(Utils::RustText::view(entry));

			std::string text;
			es_romm_playlist_text({ entryViews.data(), entryViews.size() }, &text, Utils::RustText::append);

			writeFileAtomic(path, text);
			if (!Utils::FileSystem::exists(path, false))
			{
				error = _("DOWNLOAD FAILED") + "\n" + path;
				return false;
			}
		}

		Utils::FileSystem::FileSystemCache::reset();
		return true;
	}

	// ---------------------------------------------------------------------------------------------
	// Record of the games downloaded from RomM
	// ---------------------------------------------------------------------------------------------
}   // namespace Romm
