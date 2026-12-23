// Account test of the RetroAchievements settings page: the login request returns a token on success
// and an error message otherwise, which the page shows under the credentials.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "utils/JsonMember.h"

#include <rapidjson/document.h>

#include <exception>
#include <map>
#include <string>

bool RetroAchievements::testAccount(const std::string& username, const std::string& password, std::string& tokenOrError)
{
	if (username.empty() || password.empty())
	{
		tokenOrError = _("A valid account is required. Please register an account on https://retroachievements.org");
		return false;
	}

	std::map<std::string, std::string> ret;

	try
	{
		auto options = getHttpOptions();

		HttpReq request("https://retroachievements.org/dorequest.php?r=login&u=" + HttpReq::urlEncode(username) + "&p=" + HttpReq::urlEncode(password), &options);
		if (!request.wait())
		{
			tokenOrError = request.getErrorMsg();
			return false;
		}

		rapidjson::Document ogdoc;
		ogdoc.Parse(request.getContent().c_str());
		if (ogdoc.HasParseError() || !ogdoc.IsObject() || !ogdoc.HasMember("Success"))
		{
			tokenOrError = "Unable to parse response";
			return false;
		}

		if (ogdoc["Success"].IsTrue())
		{
			if (ogdoc.HasMember("Token"))
				tokenOrError = Utils::Json::text(ogdoc, "Token");

			return true;
		}

		if (ogdoc.HasMember("Error"))
			tokenOrError = Utils::Json::text(ogdoc, "Error");
	}
	catch (...)
	{
		tokenOrError = "Unknown error";
	}

	return false;
}
