// Background worker of the on-demand media: it takes the latest request of the queue, downloads
// the missing types with its own client, and posts the refresh back to the UI thread. It stops when
// ES shuts down or when the queue is asked to stop.
#include "romm/RommMediaCacheInternal.h"

#include "Log.h"
#include "Window.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommSync.h"
#include "romm/RommWork.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>

namespace Romm
{
	namespace detail
	{

		// The worker keeps its own RommClient, since the synchronization may run at the same time. A
		// request whose server changed is dropped, a download that fails while another run put the file in
		// place is accepted, and the refresh is posted to the UI thread with the path of the game.
		void onDemandWorker()
		{
			DemandState& state = demandState();

			lowerThreadPriority();

			while (true)
			{
				OnDemandRequest request;
				std::string baseUrl;
				int imageIndex;
				{
					std::unique_lock<std::mutex> lock(state.mutex);
					state.cv.wait(lock, [&state]
					    { return state.stop || !state.queue.empty(); });
					if (state.stop)
						return;

					request = state.queue.front();   // the most recent selection
					state.queue.pop_front();
					baseUrl = state.baseUrl;
					imageIndex = state.image;
				}

				RommConfig config = RommConfig::load();
				if (!config.isUsable() || config.baseUrl() != baseUrl)
					continue;

				RommClient client(config);
				for (auto type : request.types)
				{
					if (state.stop)
						return;

					size_t i = mediaIndex(type);
					std::string dir = getMediaCacheDir(baseUrl, type);
					std::string file = dir + "/" + request.remote.mediaFile[i];
					if (Utils::FileSystem::exists(file, false))
						continue;

					Utils::FileSystem::createDirectory(dir);

					const std::string& url = request.remote.mediaUrl[i];
					std::string path = Utils::String::startsWith(url, "/api/") ? url : coverPath(url);

					HttpResult res = client.download(path, file, nullptr, &state.stop);

					// Failed, but the file is there: the synchronization downloaded it at the same time
					if (!res.ok() && !Utils::FileSystem::exists(file, false))
						continue;

					Window* window = RommSync::getWindow();
					if (window != nullptr)
					{
						std::string gamePath = request.path;
						window->postToUiThread([gamePath, type, file, imageIndex]()
						    { applyFetched(gamePath, type, file, imageIndex); });
					}
					else
						LOG(LogWarning) << "RomM: no window to show the fetched media";
				}
			}
		}
	}   // namespace detail
}   // namespace Romm
