#include "online/OnlineFilter.h"

#include "es_rust_online_pages.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

OnlineFilter::OnlineFilter(std::vector<std::string> games)
{
	std::vector<EsText> views;
	views.reserve(games.size());
	for (const auto& game : games)
		views.push_back(view(game));
	mState = es_online_filter_new(views.data(), views.size());
}

OnlineFilter::~OnlineFilter()
{
	es_online_filter_free(mState);
}

size_t OnlineFilter::genreCount() const
{
	return es_online_filter_genre_count(mState);
}

std::string OnlineFilter::genre(size_t index) const
{
	std::string result;
	es_online_filter_genre(mState, index, &result, append);
	return result;
}

size_t OnlineFilter::chosen() const
{
	return es_online_filter_chosen(mState);
}

bool OnlineFilter::isUseful() const
{
	return es_online_filter_is_useful(mState);
}
