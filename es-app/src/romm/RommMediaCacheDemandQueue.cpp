// Order of the on-demand queue of the media cache: the latest selection of a game goes first, each
// game appears once, and the queue stays under DEMAND_LIMIT. The order is computed in Rust
// (rust/es-utils/src/romm_media_cache.rs); this file only rebuilds the C++ requests in that order.
#include "es_rust_romm_media_rules.h"
#include "romm/RommMediaCacheInternal.h"

#include "utils/RustTexts.h"

#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace Romm::detail
{
	namespace
	{
		struct QueuePlace
		{
			bool isNew;
			size_t place;
		};

		void addQueuePlace(void* out, bool isNew, size_t place) noexcept
		{
			static_cast<std::vector<QueuePlace>*>(out)->push_back({ isNew, place });
		}
	}   // namespace

	void queueOnDemand(DemandState& state, const std::string& path, OnDemandRequest request)
	{
		std::vector<std::string> queuedPaths;
		queuedPaths.reserve(state.queue.size());
		for (const OnDemandRequest& queued : state.queue)
			queuedPaths.push_back(queued.path);

		const std::vector<EsText> pathViews = Utils::RustText::views(queuedPaths);
		std::vector<QueuePlace> order;
		es_romm_media_demand_order({ pathViews.data(), pathViews.size() }, Utils::RustText::view(path), &order,
		    addQueuePlace);

		std::deque<OnDemandRequest> previous = std::move(state.queue);
		state.queue.clear();
		for (const QueuePlace& place : order)
		{
			if (place.isNew)
				state.queue.push_back(std::move(request));
			else if (place.place < previous.size())
				state.queue.push_back(std::move(previous[place.place]));
		}
	}
}   // namespace Romm::detail
