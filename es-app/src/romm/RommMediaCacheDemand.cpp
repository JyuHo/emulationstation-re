// On-demand media: the game a list settles on is queued with the types it is missing, and the
// background worker fetches them without blocking the UI. The queue keeps the latest selection of
// each game, and the worker refreshes the screen when a file lands.
#include "romm/RommMediaCache.h"
#include "romm/RommMediaCacheInternal.h"

#include "FileData.h"
#include "Log.h"
#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"
#include "utils/FileSystemUtil.h"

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

		Media image;
		state.image = config.imageMedia(image) ? (int)mediaIndex(image) : -1;

		for (auto& m : allMedia())
			if (config.fetchesFromLibrary(m.type))
				state.types.push_back(m.type);

		std::stable_sort(state.types.begin(), state.types.end(), [&config](Media a, Media b)
		    { return mediaTier(a, config) > mediaTier(b, config); });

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

			for (auto type : state.types)
			{
				const std::string& file = remote.mediaFile[mediaIndex(type)];
				if (!file.empty() && !Utils::FileSystem::exists(getMediaCacheDir(state.baseUrl, type) + "/" + file, false))
					request.types.push_back(type);
			}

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
