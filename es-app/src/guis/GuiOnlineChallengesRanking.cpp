#include "guis/GuiOnlineChallenges.h"

#include "es_rust_online_versus.h"
#include "guis/OnlineChallengeRows.h"
#include "online/OnlineProfile.h"
#include "utils/RustText.h"

using Utils::RustText::view;

// The server of ES-ONLINE says which line is the one of the player
void GuiOnlineChallenges::addOfficialRanking()
{
	const Challenge& challenge = *mList.challenges[mCursor];
	const auto& own = mDetails.ranking.own;
	std::vector<std::string> shown;
	std::vector<EsOnlineChallengeScore> scores;
	OnlineChallengeRows::scores(challenge, mDetails.ranking.scores, shown, scores);

	// further than the lines that the server gives
	const std::string ownShown = challenge.show(own.score);
	const auto profile = OnlineProfile::load();
	const std::string profileName = profile ? profile->name : "";
	std::string rank;
	es_online_challenge_official_rows(scores.data(), scores.size(), own.place, view(ownShown), profile.has_value(), view(profileName), &rank, Utils::RustText::append, &mDetails.rows, OnlineChallengeRows::addRow<Row>);
	mDetails.rank = rank;
}
