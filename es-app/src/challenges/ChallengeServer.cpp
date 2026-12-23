#include "challenges/ChallengeServer.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <chrono>
#include <thread>

ChallengeServer::ChallengeServer(const std::string& url, const std::string& player, const std::string& token)
    : mUrl(normalizeUrl(url)), mPlayer(player), mToken(token)
{
}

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

bool ChallengeServer::ask(const std::string& path, const std::string& dataToPost, std::string& answer, std::string& error) const
{
	constexpr auto patience = std::chrono::seconds(10);

	if (mUrl.empty())
	{
		error = _("The address of the server must start with https:// or http://");
		return false;
	}

	HttpReqOptions options;
	options.useCookieManager = false;
	options.verifySsl = true;
	options.acceptCompressed = true;
	options.connectTimeout = 5000L;
	options.userAgent = "EmulationStation-RE";
	options.customHeaders.push_back("Accept: application/json");
	if (!mToken.empty())
		options.customHeaders.push_back("Authorization: Bearer " + mToken);
	if (!dataToPost.empty())
	{
		options.customHeaders.push_back("Content-Type: application/json");
		options.dataToPost = dataToPost;
	}

	HttpReq request(mUrl + path, &options);
	const auto end = std::chrono::steady_clock::now() + patience;
	while (request.status() == HttpReq::REQ_IN_PROGRESS)
	{
		if (std::chrono::steady_clock::now() > end)
		{
			error = _("The server does not answer");
			return false;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	if (request.status() != HttpReq::REQ_SUCCESS)
	{
		error = request.getErrorMsg();
		LOG(LogWarning) << "Challenges: " << path << ": " << error;
		return false;
	}

	answer = request.getContent();
	return true;
}

bool ChallengeServer::challenges(std::string& json, std::string& error) const
{
	return ask("/challenges", "", json, error);
}

bool ChallengeServer::scores(const std::string& challengeId, std::vector<ChallengeScore>& scores, std::string& error) const
{
	std::string answer;
	if (!ask("/challenges/" + challengeId + "/scores", "", answer, error))
		return false;

	if (readChallengeScores(answer, scores))
		return true;

	error = _("The ranking of the server cannot be read");
	return false;
}

bool ChallengeServer::send(const std::string& challengeId, const ChallengeRun& run, std::string& error) const
{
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
