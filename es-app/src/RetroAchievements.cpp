// RetroAchievements API helpers: the URL carries the API key of the user, the user agent names the
// build, and the JSON readers accept both strings and numbers. The other files of the API use them.
#include "ApiKeys.h"
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "EmulationStation.h"
#include "HttpReq.h"
#include "scrapers/ScraperKeys.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <string>

// Use empty UserAgent with doRequest.php calls
HttpReqOptions getHttpOptions()
{
	HttpReqOptions options;

	const std::string login = ScraperKeys::cheevosLogin();
	if (!login.empty())
	{
		std::string ret = Utils::String::extractString(login, "z=", "&");
		ret = ret + "/" + std::string(PROGRAM_VERSION_STRING);
		options.userAgent = ret;
	}

	return options;
}

std::string RetroAchievements::getApiUrl(const std::string& method, const std::string& parameters)
{
	const std::string login = ScraperKeys::cheevosLogin();
	if (!login.empty())
		return "https://retroachievements.org/API/" + method + ".php?" + login + "&" + parameters;

	return "https://retroachievements.org/API/" + method + ".php?" + parameters;
}

int jsonInt(const rapidjson::Value& val, const std::string& name)
{
	if (!val.HasMember(name.c_str()))
		return 0;

	const rapidjson::Value& value = val[name.c_str()];
	
	if (value.IsInt())
		return value.GetInt();
	
	if (value.IsString())
		return Utils::String::toInteger(value.GetString());

	return 0;
}

std::string jsonString(const rapidjson::Value& val, const std::string& name)
{
	if (!val.HasMember(name.c_str()))
		return "";

	const rapidjson::Value& value = val[name.c_str()];

	if (value.IsInt())
		return std::to_string(value.GetInt());

	if (value.IsString())
		return value.GetString();

	return "";
}
