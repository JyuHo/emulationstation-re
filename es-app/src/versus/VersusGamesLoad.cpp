#include "versus/VersusGames.h"

#include "es_rust_online_play.h"
#include "versus/OnlinePlayHost.h"

namespace
{
	void add(void* out, EsVersus* versus) noexcept
	{
		static_cast<std::vector<std::shared_ptr<const Versus>>*>(out)->push_back(std::make_shared<const Versus>(versus));
	}
}   // namespace

std::vector<std::shared_ptr<const Versus>> VersusGames::load()
{
	std::vector<std::shared_ptr<const Versus>> games;
	es_versus_load(OnlinePlayHost::get(), &games, add);
	return games;
}
