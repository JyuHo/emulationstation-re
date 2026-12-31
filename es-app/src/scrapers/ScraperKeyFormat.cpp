#include "scrapers/ScraperKeyFormat.h"

#include "utils/RustText.h"
#include "es_rust_scraper_key_format.h"

namespace ScraperKeyFormat
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	namespace
	{
		template <typename Give>
		std::string text(Give give)
		{
			std::string out;
			give(out);
			return out;
		}
	}   // namespace

	std::string urlEncode(const std::string& value)
	{
		return text([&](std::string& out)
		    { es_scraper_url_encode(view(value), &out, append); });
	}

	std::string screenScraperDevLogin(const std::string& id, const std::string& password, const std::string& compiled)
	{
		return text([&](std::string& out)
		    { es_scraper_screenscraper_login(view(id), view(password), view(compiled), &out, append); });
	}

	std::string gamesDBAPIKey(const std::string& userKey, const std::string& compiled)
	{
		return text([&](std::string& out)
		    { es_scraper_gamesdb_key(view(userKey), view(compiled), &out, append); });
	}

	std::string hfsDBLogin(const std::string& user, const std::string& password, const std::string& compiled)
	{
		return text([&](std::string& out)
		    { es_scraper_hfs_login(view(user), view(password), view(compiled), &out, append); });
	}

	std::string cheevosLogin(const std::string& user, const std::string& webAPIKey, const std::string& compiled)
	{
		return text([&](std::string& out)
		    { es_scraper_cheevos_login(view(user), view(webAPIKey), view(compiled), &out, append); });
	}
}
