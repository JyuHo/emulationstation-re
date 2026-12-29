#include "online/OnlineFilter.h"

#include "es_rust_online_pages.h"

void OnlineFilter::choose(size_t genre)
{
	es_online_filter_choose(mState, genre);
}

size_t OnlineFilter::next(int step) const
{
	return es_online_filter_next(mState, step);
}

bool OnlineFilter::shows(size_t game) const
{
	return es_online_filter_shows(mState, game);
}

std::vector<size_t> OnlineFilter::shown() const
{
	std::vector<size_t> games;
	es_online_filter_shown(mState, &games, [](void* out, size_t game)
	    { static_cast<std::vector<size_t>*>(out)->push_back(game); });
	return games;
}
