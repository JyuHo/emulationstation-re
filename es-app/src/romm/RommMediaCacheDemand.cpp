// On-demand media: the game a list settles on is queued with the types it is missing, and the
// background worker fetches them without blocking the UI. The queue keeps the latest selection of
// each game, and the worker refreshes the screen when a file lands.
#include "romm/RommMediaCache.h"
#include "romm/RommMediaCacheInternal.h"

#include "FileData.h"
#include "es_rust.h"
#include "Log.h"
#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Romm
{
	namespace detail
	{
		DemandState& demandState()
		{
			static DemandState state;
			return state;
		}
	}   // namespace detail

	using detail::DemandState;
	using detail::OnDemandRequest;
	using detail::onDemandWorker;

	void configureOnDemand(const RommConfig& config)
	{
		DemandState& state = detail::demandState();

		std::unique_lock<std::mutex> lock(state.mutex);
		state.baseUrl = config.isUsable() ? config.baseUrl() : "";
		state.types.clear();

		state.image = shownImage(config);

		uint8_t wanted[(size_t)Media::Count] = {};
		for (auto& m : allMedia())
			wanted[mediaIndex(m.type)] = config.fetchesFromLibrary(m.type) ? 1 : 0;
		es_romm_media_wanted_types(wanted, state.image, &state.types, [](void* out, int32_t kind)
		    { static_cast<std::vector<Media>*>(out)->push_back(static_cast<Media>(kind)); });

		if (!state.baseUrl.empty())
		{
			lock.unlock();
			loadViewed(config.baseUrl());
		}
	}

	void onGameShown(FileData* game)
	{
		DemandState& state = detail::demandState();

		if (game == nullptr || game->getType() != GAME || !RommCatalog::isActive())
			return;

		FileData* source = game->getSourceFileData();
		const std::string path = source->getPath();

		int romId = RommCatalog::getRomId(path);
		if (romId > 0)
			noteGameViewed(romId);

		if (!source->isRemote())
			return;

		RemoteGame remote;
		if (!RommCatalog::getRemoteGame(path, remote))
			return;

		OnDemandRequest request;
		request.path = path;
		request.remote = remote;

		{
			std::unique_lock<std::mutex> lock(state.mutex);
			if (state.baseUrl.empty())
				return;

			std::vector<std::string> directories;
			std::vector<std::string> files;
			std::vector<int32_t> typeValues;
			directories.reserve(state.types.size());
			files.reserve(state.types.size());
			typeValues.reserve(state.types.size());
			for (auto type : state.types)
			{
				const size_t i = mediaIndex(type);
				directories.push_back(getMediaCacheDir(state.baseUrl, type));
				files.push_back(remote.mediaFile[i]);
				typeValues.push_back(static_cast<int32_t>(type));
			}
			const std::vector<EsText> dirViews = Utils::RustText::views(directories);
			const std::vector<EsText> fileViews = Utils::RustText::views(files);
			es_romm_media_missing_types(typeValues.data(), typeValues.size(), { dirViews.data(), dirViews.size() }, { fileViews.data(), fileViews.size() }, [](EsText path) noexcept
			    { return Utils::FileSystem::exists(Utils::RustText::text(path), false); }, &request.types, [](void* out, int32_t kind)
			    { static_cast<std::vector<Media>*>(out)->push_back(static_cast<Media>(kind)); });

			if (request.types.empty())
				return;

			LOG(LogDebug) << "RomM: media on demand: " << request.types.size() << " type(s) for " << path;

			// Latest selection first, each game once, up to 50 pending
			state.queue.erase(std::remove_if(state.queue.begin(), state.queue.end(), [&path](const OnDemandRequest& r)
			                      { return r.path == path; }),
			    state.queue.end());
			state.queue.push_front(request);
			while (state.queue.size() > 50)
				state.queue.pop_back();

			if (!state.thread.joinable())
			{
				state.stop = false;
				state.thread = std::thread(onDemandWorker);
			}
		}

		state.cv.notify_one();
	}

	void stopOnDemand()
	{
		DemandState& state = detail::demandState();

		{
			std::unique_lock<std::mutex> lock(state.mutex);
			state.stop = true;
			state.queue.clear();
		}

		state.cv.notify_all();
		if (state.thread.joinable())
			state.thread.join();

		state.stop = false;
		saveViewed();
	}
}   // namespace Romm
