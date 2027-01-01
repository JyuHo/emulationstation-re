#include "challenges/ChallengeServer.h"

#include "LocaleES.h"
#include "es_rust_challenge_app.h"
#include "utils/RustText.h"

ChallengeServer::ChallengeServer(const std::string& url, const std::string& player, const std::string& token)
    : mUrl(normalizeUrl(url)), mPlayer(player), mToken(token)
{
}

// The player types it: spaces around it and slashes at its end are not a mistake
std::string ChallengeServer::normalizeUrl(const std::string& url)
{
	std::string result;
	es_challenges_normalize_url(Utils::RustText::view(url), &result, Utils::RustText::append);
	return result;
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
	std::string body;
	es_challenges_send_body(Utils::RustText::view(run.key), Utils::RustText::view(mPlayer), run.score, run.seconds, run.finished, run.time, &body,
	    Utils::RustText::append);
	std::string answer;
	return ask("/challenges/" + challengeId + "/scores", body, answer, error);
}
