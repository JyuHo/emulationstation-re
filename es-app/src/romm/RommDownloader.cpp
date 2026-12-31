#include "romm/RommDownloader.h"
#include "romm/RommDownloaderInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "romm/RommSync.h"

#include "FileData.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;
	using Utils::RustText::views;

	bool setDownloadError(const HttpResult& result, std::string& error)
	{
		switch (es_romm_download_error(result.cancelled, result.unauthorized()))
		{
		case 0:
			error = _("DOWNLOAD CANCELLED");
			break;
		case 1:
			error = _("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN");
			break;
		default:
			error = _("DOWNLOAD FAILED") + "\n" + errorDetail(result);
			break;
		}
		return false;
	}

	namespace
	{
		bool cacheExists(EsText path) noexcept
		{
			return Utils::FileSystem::exists(text(path), false);
		}

		void addFetchMedia(void* out, const EsRommFetchMedia* item)
		{
			static_cast<std::vector<EsRommFetchMedia>*>(out)->push_back(*item);
		}

		void addEntry(void* out, EsText entry)
		{
			static_cast<std::vector<std::string>*>(out)->emplace_back(text(entry));
		}
	}   // namespace

	// Media fetched with the rom, into the cache (placeMediaAndSave moves them). fresh: replace cached copies.
	int fetchMediaWithRom(const RemoteGame& remote, const RommConfig& config, RommClient& client, const std::atomic<bool>* cancel, bool fresh)
	{
		int fetched = 0;
		const std::string baseUrl = config.baseUrl();

		std::vector<std::string> directories;
		std::vector<std::string> files;
		std::vector<std::string> urls;
		uint8_t wanted[(size_t)Media::Count] = {};
		directories.reserve((size_t)Media::Count);
		files.reserve((size_t)Media::Count);
		urls.reserve((size_t)Media::Count);
		for (const MediaInfo& m : allMedia())
		{
			const size_t i = mediaIndex(m.type);
			directories.push_back(getMediaCacheDir(baseUrl, m.type));
			files.push_back(remote.mediaFile[i]);
			urls.push_back(remote.mediaUrl[i]);
			wanted[i] = config.fetchesWithRom(m.type) ? 1 : 0;
		}
		const std::vector<EsText> dirViews = views(directories);
		const std::vector<EsText> fileViews = views(files);
		const std::vector<EsText> urlViews = views(urls);

		std::vector<EsRommFetchMedia> plan;
		es_romm_download_fetch_plan({ dirViews.data(), dirViews.size() }, { fileViews.data(), fileViews.size() },
		    { urlViews.data(), urlViews.size() }, wanted, fresh, cacheExists, &plan, addFetchMedia);

		for (const EsRommFetchMedia& item : plan)
		{
			if (cancel != nullptr && cancel->load())
				continue;

			const Media type = static_cast<Media>(item.media);
			const MediaInfo& m = mediaInfo(type);
			const std::string dir = text(item.directory);
			const std::string file = text(item.file);

			if (item.removeFirst)
				Utils::FileSystem::removeFile(file);

			Utils::FileSystem::createDirectory(dir);

			HttpResult media = client.download(text(item.path), file, nullptr, cancel);
			if (media.ok())
				fetched++;
			else if (!media.cancelled)
				LOG(LogWarning) << "RomM: " << m.key << " not downloaded for rom " << remote.romId << " : " << errorDetail(media);
		}

		return fetched;
	}

	// Multi-file game (RommCatalog.h): every file into <target>.rommpart/, renamed to <target> once all
	// are there, then (playlists) the .m3u written last. A failed or cancelled download leaves nothing.
	bool downloadParts(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, std::string& error)
	{
		const std::string systemDir = Utils::FileSystem::getParent(path);
		std::string target;
		std::string staging;
		es_romm_parts_target(view(systemDir), view(remote.folderName), &target, append);
		es_romm_parts_staging(view(target), &staging, append);

		std::vector<std::string> partPaths;
		partPaths.reserve(remote.parts.size());
		for (const auto& part : remote.parts)
			partPaths.push_back(part.path);
		const std::vector<EsText> partViews = views(partPaths);

		// Never write into a folder that is already there (files of the user), nor over a sheet's file
		std::string conflictPath;
		const uint8_t conflict = es_romm_parts_conflict(view(target), view(remote.kind), view(systemDir),
		    { partViews.data(), partViews.size() }, cacheExists, &conflictPath, append);
		if (conflict == 1)
		{
			error = _("A FOLDER WITH THIS NAME ALREADY EXISTS") + "\n" + target;
			return false;
		}
		if (conflict == 2)
		{
			error = _("A FILE WITH THIS NAME ALREADY EXISTS") + "\n" + conflictPath;
			return false;
		}

		Utils::FileSystem::deleteDirectoryFiles(staging, true);   // left by an interrupted download
		auto discard = [&staging]()
		{ Utils::FileSystem::deleteDirectoryFiles(staging, true); };

		long long total = 0;
		for (auto& part : remote.parts)
			total += part.size;

		long long done = 0;
		std::string ownPlaylist;   // the game's own .m3u, if RomM has one (relative to the game folder)
		es_romm_parts_own_playlist(view(remote.kind), { partViews.data(), partViews.size() }, &ownPlaylist, append);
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
			es_romm_content_request(remote.romId, view(Utils::FileSystem::getFileName(part.path)), part.id, &query, append);

			HttpResult res = client.download(query, dest, [&](int, long long bytes)
			    {
				if (progress == nullptr)
					return;

				long long now = done + bytes;
				progress(es_romm_download_progress(now, total), now); }, cancel);

			if (!res.ok() || !Utils::FileSystem::exists(dest, false))
			{
				setDownloadError(res, error);
				discard();
				return false;
			}

			done += part.size;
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
				es_romm_playlist_entries(view(ownText), view(remote.folderName), view(ownPlaylist), &entries, addEntry);

				Utils::FileSystem::removeFile(ownFile);
			}

			if (entries.empty())
			{
				const std::vector<EsText> discs = views(remote.discs);
				es_romm_playlist_fallback(view(remote.folderName), { discs.data(), discs.size() }, &entries, addEntry);
			}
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
			const std::vector<EsText> entryViews = views(entries);
			std::string text;
			es_romm_playlist_text({ entryViews.data(), entryViews.size() }, &text, append);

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
}   // namespace Romm
