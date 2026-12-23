#include "challenges/ChallengeServer.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"

#include <chrono>
#include <thread>

// The only function that talks to the server. "error" is a text for the player.
bool ChallengeServer::ask(const std::string& path, const std::string& dataToPost, std::string& answer, std::string& error) const
{
	// for the whole answer: the player looks at a waiting page meanwhile
	constexpr auto patience = std::chrono::seconds(10);

	if (mUrl.empty())
	{
		error = _("The address of the server must start with https:// or http://");
		return false;
	}

	// The key of the player goes with the request: the certificate is always checked, and the cookies of the
	// other services are not sent.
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

	// HttpReq works in the background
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
