#include "guis/GuiOnlineChallenges.h"

#include "SystemConf.h"
#include "utils/TimeUtil.h"

// What the page of a challenge shows: the scores of the player, and the ones of the others when there is a server
void GuiOnlineChallenges::read(const Challenges::Ranking& ranking)
{
	const auto& challenge = mList.challenges[mCursor];
	int64_t days = 0;
	mDetails = { Challenges::findGame(*challenge), challenge->state(days) == Challenge::State::Running, ranking, Challenges::history().runs(challenge->id, challenge->isTimed), {}, {}, false };
	// when the server does not answer, the player still sees their own scores
	mDetails.isRanking = challenge->isRanked() && (ranking.error.empty() || !ranking.scores.empty() || mDetails.runs.empty());
	if (mDetails.isRanking)
		addRanking();
	else
		addRuns();
}

// Without a server, the player only plays against themselves
void GuiOnlineChallenges::addRuns()
{
	for (const ChallengeRun& run : mDetails.runs)
		if (run.counts())
			mDetails.rows.push_back({ std::to_string(mDetails.rows.size() + 1), Utils::Time::timeToString(run.time, Utils::Time::getSystemDateFormat(true)), mList.challenges[mCursor]->show(run.score) });
}

// The server of the player only gives names, and does not say who was first
void GuiOnlineChallenges::addServerRanking()
{
	const auto& scores = mDetails.ranking.scores;
	const std::string player = SystemConf::getInstance()->get(Challenges::CONF_PLAYER);
	size_t rank = 0;
	for (size_t i = 0; i < scores.size(); i++)
	{
		const ChallengeScore& score = scores[i];
		if (i == 0 || score.score != scores[i - 1].score)   // the same score has the same rank
			rank = i + 1;
		const bool isPlayer = !player.empty() && score.player == player;
		if (isPlayer && mDetails.rank.empty())
			mDetails.rank = std::to_string(rank);
		mDetails.rows.push_back({ std::to_string(rank), score.player, mList.challenges[mCursor]->show(score.score), isPlayer });
	}
}
