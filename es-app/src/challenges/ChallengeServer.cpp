#include "challenges/ChallengeServer.h"

#include "LocaleES.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

ChallengeServer::ChallengeServer(const std::string& url, const std::string& player, const std::string& token)
    : mUrl(normalizeUrl(url)), mPlayer(player), mToken(token)
{
}

// The player types it: spaces around it and slashes at its end are not a mistake
std::string ChallengeServer::normalizeUrl(const std::string& url)
{
	std::string result = Utils::String::trim(url);
	while (Utils::String::endsWith(result, "/"))
		result.pop_back();

	const std::string lower = Utils::String::toLower(result);
	for (const std::string& scheme : { "https://", "http://" })
		if (Utils::String::startsWith(lower, scheme) && lower.size() > scheme.size())
			return result;

	return "";
}

bool ChallengeServer::challenges(std::string& json, std::string& error) const
{
	return ask("/challenges", "", json, error);
}

bool ChallengeServer::scores(const Challenge& challenge, std::vector<ChallengeScore>& scores, std::string& error) const
{
	std::string answer;
	if (!ask("/challenges/" + challenge.id + "/scores", "", answer, error))
		return false;

	if (readChallengeScores(answer, scores, challenge.isTimed))
		return true;

	error = _("The ranking of the server cannot be read");
	return false;
}

bool ChallengeServer::send(const std::string& challengeId, const ChallengeRun& run, std::string& error) const
{
	// The key is the same when a run is sent again, so that the server can ignore the second one
	Utils::Json::Document document;
	const auto root = document.root();
	root.getOrAdd("key").setText(run.key);
	root.getOrAdd("player").setText(mPlayer);
	root.getOrAdd("score").setInteger(run.score);
	root.getOrAdd("seconds").setInteger(run.seconds);
	root.getOrAdd("finished").setBoolean(run.finished);
	root.getOrAdd("time").setInteger(run.time);

	std::string answer;
	return ask("/challenges/" + challengeId + "/scores", document.toString(), answer, error);
}
