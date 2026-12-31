// HfsDB scraper: the token comes from the HFS login of the user (or the built-in keys), and one
// request is queued per platform of the system, or one search without a platform filter. Manual
// scrapes swallow the missing credentials instead of raising, so the dialog can show the error.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBScraper.h"
#include "scrapers/HfsDBInternal.h"
#include "scrapers/ScraperKeys.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"

#include <exception>
#include <queue>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	struct TokenRequest
	{
		std::string url;
		std::string body;
		std::string authorization;
	};

	void setTokenRequest(void* out, EsText url, EsText body, EsText authorization) noexcept
	{
		TokenRequest& request = *static_cast<TokenRequest*>(out);
		request.url = text(url);
		request.body = text(body);
		request.authorization = text(authorization);
	}

	void addUrl(void* out, EsText url) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(text(url));
	}
}   // namespace

bool HfsDBScraper::ensureToken()
{
	if (!mToken.empty() && es_scraper_token_fresh(Utils::Time::DateTime::now().getTime(), mTokenDate.getTime()))   // make Token expire after 30mn
		return true;

	mToken = "";

	HttpReqOptions options;

	const std::string login = ScraperKeys::hfsDBLogin();
	TokenRequest tokenRequest;
	if (!es_hfs_db_token_request(view(login), &tokenRequest, setTokenRequest))
		return false;

	options.dataToPost = tokenRequest.body;
	options.customHeaders.push_back(tokenRequest.authorization);

	HttpReq request(tokenRequest.url, &options);
	if (request.wait())
	{
		mToken = HfsDB::parseToken(request.getContent());
		return !mToken.empty();
	}

	return false;
}

void HfsDBScraper::generateRequests(const ScraperSearchParams& params, std::queue<std::unique_ptr<ScraperRequest>>& requests, std::vector<ScraperSearchResult>& results)
{
	if (!ensureToken())
	{
		if (es_scraper_missing_credentials(params.isManualScrape) == EsScraperMissingCredentials::Refuse)
			throw std::runtime_error(_("INVALID CREDENTIALS"));

		return;
	}

	mTokenDate = Utils::Time::DateTime::now();

	const bool isArcade = params.system->hasPlatformId(PlatformIds::ARCADE);
	const std::string stem = params.nameOverride.empty() ? Utils::FileSystem::getStem(params.game->getPath()) : "";

	std::vector<std::string> numbers;
	if (!isArcade)
	{
		const auto& platforms = params.system->getPlatformIds();
		if (!platforms.empty())
			for (auto platform : platforms)
				numbers.push_back(PlatformIds::getPlatformNumbers(PlatformIds::Service::HfsDB, platform));
	}
	std::vector<EsText> platformNumbers;
	platformNumbers.reserve(numbers.size());
	for (const std::string& number : numbers)
		platformNumbers.push_back(view(number));

	std::vector<std::string> urls;
	const EsTexts texts = { platformNumbers.data(), platformNumbers.size() };
	es_hfs_db_search_urls(view(params.nameOverride), view(stem), texts, isArcade, &urls, addUrl);

	HttpReqOptions tokenAuth;
	std::string authorization;
	es_hfs_db_authorization(view(mToken), &authorization, append);
	tokenAuth.customHeaders.push_back(authorization);

	for (const std::string& url : urls)
		requests.push(std::unique_ptr<ScraperRequest>(new HfsDBRequest(results, url, &tokenAuth, isArcade, params.isManualScrape)));
}
#endif
