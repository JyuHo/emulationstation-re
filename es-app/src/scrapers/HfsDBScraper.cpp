// HfsDB scraper: the token comes from the HFS login of the user (or the built-in keys), and one
// request is queued per platform of the system, or one search without a platform filter. Manual
// scrapes swallow the missing credentials instead of raising, so the dialog can show the error.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBScraper.h"
#include "scrapers/HfsDBInternal.h"
#include "scrapers/ScraperKeys.h"

#include "LocaleES.h"
#include "utils/JsonMember.h"
#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"

#include <exception>
#include <queue>
#include <string>
#include <vector>

using namespace rapidjson;

namespace httplib
{
	namespace detail
	{
		extern std::string base64_encode(const std::string& in);
	}
}   // namespace httplib

bool HfsDBScraper::ensureToken()
{
	if (!mToken.empty() && Utils::Time::DateTime::now().elapsedSecondsSince(mTokenDate) < 1800)   // make Token expire after 30mn
		return true;

	mToken = "";

	std::string token;

	HttpReqOptions options;

	std::string login = ScraperKeys::hfsDBLogin();
	if (login.empty())
		return false;

	auto idx = login.find(":");
	if (idx == std::string::npos)
		return false;   // Bad format ?

	std::string user = login.substr(0, idx);
	std::string pass = login.substr(idx + 1);

	std::string basicAuth = httplib::detail::base64_encode(login);

	options.dataToPost = "&username=" + HttpReq::urlEncode(user) + "&password=" + HttpReq::urlEncode(pass);
	options.customHeaders.push_back("Authorization: Basic " + basicAuth);

	HttpReq request("https://db.hfsplay.fr/api/v1/auth/token", &options);
	if (request.wait())
	{
		Document doc;
		auto json = request.getContent();
		doc.Parse(json.c_str());

		if (!doc.HasParseError() && Utils::Json::member(doc, "token").IsString())
		{
			mToken = Utils::Json::text(doc, "token");
			return true;
		}
	}

	return false;
}

void HfsDBScraper::generateRequests(const ScraperSearchParams& params, std::queue<std::unique_ptr<ScraperRequest>>& requests, std::vector<ScraperSearchResult>& results)
{
	if (!ensureToken())
	{
		if (!params.isManualScrape)
			throw std::runtime_error(_("INVALID CREDENTIALS"));

		return;
	}

	mTokenDate = Utils::Time::DateTime::now();

	std::string path = "https://db.hfsplay.fr/api/v1/";

	std::string cleanName = params.nameOverride;
	if (cleanName.empty())
		cleanName = Utils::String::removeParenthesis(Utils::FileSystem::getStem(params.game->getPath()));

	std::vector<std::string> urls;

	bool useMd5 = false;

	if (params.nameOverride.length() == 0)
	{
		if (params.system->hasPlatformId(PlatformIds::ARCADE))
		{
			urls.push_back(path + "games?medias__description=" + HttpReq::urlEncode(cleanName) + "&system_id=29794");
			useMd5 = true;
		}
		/*else
		{
		    std::string fileNameToHash = params.game->getFullPath();
		    auto length = Utils::FileSystem::getFileSize(fileNameToHash);

		    if (length > 1024 * 1024 && !params.game->getMetadata(MetaDataId::Md5).empty()) // 1Mb
		    {
		        useMd5 = true;
		        urls.push_back(path + "games?medias__md5=" + params.game->getMetadata(MetaDataId::Md5));
		    }
		    else if (length > 0 && length <= 131072 * 1024) // 128 Mb max
		    {
		        std::string val = ApiSystem::getInstance()->getMD5(fileNameToHash, params.system->shouldExtractHashesFromArchives());
		        if (!val.empty())
		        {
		            useMd5 = true;
		            params.game->setMetadata(MetaDataId::Md5, val);
		            urls.push_back(path + "games?medias__md5=" + val);
		        }
		    }
		}*/
	}

	if (!useMd5)
	{
		if (!params.system->hasPlatformId(PlatformIds::ARCADE))   // Do special post-processing for arcade systems
		{
			auto& platforms = params.system->getPlatformIds();
			if (!platforms.empty())
			{
				for (auto platform : platforms)
				{
					auto it = HfsDBDetail::platformIds().find(platform);
					if (it != HfsDBDetail::platformIds().cend())
					{
						for (auto plaformId : Utils::String::split(it->second, ',', true))
							urls.push_back(path + "games?search=" + HttpReq::urlEncode(cleanName) + "&system=" + HttpReq::urlEncode(Utils::String::trim(plaformId)) + "&limit=25");
					}
				}
			}
		}

		if (urls.size() == 0)
			urls.push_back(path + "games?search=" + HttpReq::urlEncode(cleanName) + "&limit=25");
	}

	HttpReqOptions tokenAuth;
	tokenAuth.customHeaders.push_back("Authorization: Token " + mToken);

	for (auto url : urls)
		requests.push(std::unique_ptr<ScraperRequest>(new HfsDBRequest(results, url, &tokenAuth, params.system->hasPlatformId(PlatformIds::ARCADE), params.isManualScrape)));
}

#endif
