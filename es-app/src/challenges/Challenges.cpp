#include "challenges/Challenges.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "SystemConf.h"
#include "challenges/ChallengeRanking.h"
#include "challenges/ChallengeServer.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <utility>

namespace
{
	std::string serverUrl()
	{
		return Utils::String::trim(SystemConf::getInstance()->get(Challenges::CONF_URL));
	}

	std::string playerName()
	{
		return Utils::String::trim(SystemConf::getInstance()->get(Challenges::CONF_PLAYER));
	}

	ChallengeServer server()
	{
		return ChallengeServer(serverUrl(), playerName(), Utils::String::trim(SystemConf::getInstance()->get(Challenges::CONF_TOKEN)));
	}
}   // namespace

std::string Challenges::folder()
{
	return Paths::getDataPath() + "/challenges";
}

ChallengeHistory Challenges::history()
{
	return ChallengeHistory(Paths::getDataPath() + "/challenges-history.json");
}

bool Challenges::hasServer()
{
	return !serverUrl().empty();
}

Challenges::Ranking Challenges::synchronize(const Challenge& challenge)
{
	if (!challenge.isRanked())
		return {};

	const auto runs = history().runs(challenge.id, challenge.isTimed);
	const auto best = std::ranges::find_if(runs, &ChallengeRun::counts);   // they are sorted
	const bool isNew = best != runs.cend() && !best->sent;
	bool isSent = false;
	Ranking ranking;
	if (challenge.source == Challenge::Source::Official)
	{
		ranking = ChallengeRanking::ask(challenge, runs);
		isSent = isNew && ranking.own.place > 0 && ranking.own.score == best->score;
	}
	else
	{
		std::string sendError;
		if (isNew && playerName().empty())
			sendError = _("Choose a player name in the settings to send your scores");
		else if (isNew)
			isSent = server().send(challenge.id, *best, sendError);
		server().scores(challenge, ranking.scores, ranking.error);
		if (!sendError.empty())
			ranking.error = sendError;
	}

	if (isSent && !history().markSent(best->key))
		LOG(LogWarning) << "Challenges: cannot write " << history().path();
	return ranking;
}
