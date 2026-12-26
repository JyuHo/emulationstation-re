#include "guis/GuiOnlineChallenges.h"

#include "online/OnlineProfile.h"

// The scores of the others on the page of a challenge
void GuiOnlineChallenges::addRanking()
{
	if (mList.challenges[mCursor]->source == Challenge::Source::Official)
		addOfficialRanking();
	else
		addServerRanking();
}

// The server of ES-ONLINE says which line is the one of the player
void GuiOnlineChallenges::addOfficialRanking()
{
	const auto& [scores, own, error] = mDetails.ranking;
	mDetails.rank = own.place > 0 ? std::to_string(own.place) : "";
	for (const ChallengeScore& score : scores)
	{
		const size_t place = mDetails.rows.size() + 1;
		mDetails.rows.push_back({ std::to_string(place), score.player, mList.challenges[mCursor]->show(score.score), place == own.place });
	}

	// further than the lines that the server gives
	if (own.place > scores.size())
		if (const auto profile = OnlineProfile::load())
			mDetails.rows.push_back({ mDetails.rank, profile->name, mList.challenges[mCursor]->show(own.score), true });
}
