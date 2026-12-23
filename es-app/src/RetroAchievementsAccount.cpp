// Account test of the RetroAchievements settings page: the login request returns a token on success
// and an error message otherwise, which the page shows under the credentials.
#include "RetroAchievements.h"
#include "RetroAchievementsData.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "LocaleES.h"

#include <exception>
#include <string>

bool RetroAchievements::testAccount(const std::string& username, const std::string& password, std::string& tokenOrError)
{
	if (username.empty() || password.empty())
	{
		tokenOrError = _("A valid account is required. Please register an account on https://retroachievements.org");
		return false;
	}

	try
	{
		auto options = getHttpOptions();

		HttpReq request("https://retroachievements.org/dorequest.php?r=login&u=" + HttpReq::urlEncode(username) + "&p=" + HttpReq::urlEncode(password), &options);
		if (!request.wait())
		{
			tokenOrError = request.getErrorMsg();
			return false;
		}

		return RetroAchievementsData::parseLogin(request.getContent(), tokenOrError);
	}
	catch (...)
	{
		tokenOrError = "Unknown error";
	}

	return false;
}
