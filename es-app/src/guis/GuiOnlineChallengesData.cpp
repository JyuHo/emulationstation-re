#include "guis/GuiOnlineChallenges.h"

#include "SystemConf.h"
#include "es_rust_online_versus.h"
#include "guis/OnlineChallengeRows.h"
#include "utils/RustText.h"

using Utils::RustText::view;

// What the page of a challenge shows: the scores of the player, and the ones of the others when there is a server
void GuiOnlineChallenges::read(const Challenges::Ranking& ranking)
{
	const auto& challenge = mList.challenges[mCursor];
	int64_t days = 0;
	mDetails = { Challenges::findGame(*challenge), challenge->state(days) == Challenge::State::Running, ranking, Challenges::history().runs(challenge->id, challenge->isTimed), {}, {}, false };
	// when the server does not answer, the player still sees their own scores
	const EsOnlineChallengesTable table = es_online_challenges_table(challenge->isRanked(), challenge->source == Challenge::Source::Official, ranking.error.empty(), !ranking.scores.empty(), mDetails.runs.empty());
	mDetails.isRanking = table != EsOnlineChallengesTable::Runs;
	if (table == EsOnlineChallengesTable::Official)
		addOfficialRanking();
	else if (table == EsOnlineChallengesTable::Server)
		addServerRanking();
	else
		addRuns();
}

// Without a server, the player only plays against themselves
void GuiOnlineChallenges::addRuns()
{
	std::vector<std::string> times, scores;
	std::vector<EsOnlineChallengeRun> runs;
	OnlineChallengeRows::runs(*mList.challenges[mCursor], mDetails.runs, times, scores, runs);
	es_online_challenge_runs(runs.data(), runs.size(), &mDetails.rows, OnlineChallengeRows::addRow<Row>);
}

// The server of the player only gives names, and does not say who was first
void GuiOnlineChallenges::addServerRanking()
{
	const std::string player = SystemConf::getInstance()->get(Challenges::CONF_PLAYER);
	std::vector<std::string> shown;
	std::vector<EsOnlineChallengeScore> scores;
	OnlineChallengeRows::scores(*mList.challenges[mCursor], mDetails.ranking.scores, shown, scores);
	std::string rank;
	es_online_challenge_server_rows(scores.data(), scores.size(), view(player), &rank, Utils::RustText::append, &mDetails.rows, OnlineChallengeRows::addRow<Row>);
	mDetails.rank = rank;
}
