#include "guis/GuiOnlineChallenges.h"

#include "es_rust_online_versus.h"

#include <algorithm>

// The challenges of the chosen genre
std::vector<std::string> GuiOnlineChallenges::genres(const std::vector<std::shared_ptr<const Challenge>>& challenges)
{
	std::vector<std::string> genres;
	for (const auto& challenge : challenges)
		genres.push_back(challenge->genre);
	return genres;
}

void GuiOnlineChallenges::move(int x, int y)
{
	const auto shown = mFilter.shown();
	const int64_t next = es_online_challenges_move(mCursor, x, y, shown.data(), shown.size());
	if (next >= 0)
		open(static_cast<size_t>(next));
}

// The challenge stays the same when it is of this genre
void GuiOnlineChallenges::showGenre(size_t genre)
{
	mFilter.choose(genre);
	if (!mFilter.shows(mCursor))
		open(mFilter.shown().front());
}
