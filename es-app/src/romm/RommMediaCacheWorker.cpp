// Background worker of the on-demand media: it takes the latest request of the queue, downloads
// the missing types with its own client, and posts the refresh back to the UI thread. It stops when
// ES shuts down or when the queue is asked to stop.
#include "es_rust_romm_media_rules.h"
#include "romm/RommMediaCacheInternal.h"

#include "Log.h"
#include "Window.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommSync.h"
#include "romm/RommWork.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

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
				if (!es_romm_media_worker_accepts_request(config.isUsable(),
				        Utils::RustText::view(config.baseUrl()), Utils::RustText::view(baseUrl)))
					continue;

				RommClient client(config);
				for (auto type : request.types)
				{
					const bool stopped = state.stop;
					if (es_romm_media_worker_step(stopped, false) == 0)
						return;

					size_t i = mediaIndex(type);
					std::string dir = getMediaCacheDir(baseUrl, type);
					std::string file = dir + "/" + request.remote.mediaFile[i];
					if (es_romm_media_worker_step(false, Utils::FileSystem::exists(file, false)) == 1)
						continue;

					Utils::FileSystem::createDirectory(dir);

					const std::string& url = request.remote.mediaUrl[i];
					std::string path = coverPath(url);

					HttpResult res = client.download(path, file, nullptr, &state.stop);
					const bool ok = res.ok();
					const bool present = !ok && Utils::FileSystem::exists(file, false);

					// Failed, but the file is there: the synchronization downloaded it at the same time
					if (!es_romm_media_worker_result(ok, present))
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
