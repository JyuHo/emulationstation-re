#include "guis/GuiOnlineChallenges.h"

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
	const auto count = static_cast<int>(shown.size());
	const auto place = static_cast<int>(std::ranges::find(shown, mCursor) - shown.cbegin());
	if (count > 1)
		open(shown[static_cast<size_t>((place + x + y + count) % count)]);
}

// The challenge stays the same when it is of this genre
void GuiOnlineChallenges::showGenre(size_t genre)
{
	mFilter.choose(genre);
	if (!mFilter.shows(mCursor))
		open(mFilter.shown().front());
}
