#include "scrapers/ScraperHostTexts.h"

#include "ApiKeys.h"
#include "EmulationStation.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "MameNames.h"
#include "Paths.h"
#include "Settings.h"
#include "scrapers/ScraperKeys.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void give(const std::string& value, void* out, EsAppend append)
	{
		append(out, view(value).data, value.size());
	}

	std::string program()
	{
#ifdef SCREENSCRAPER_DEV_LOGIN
		return std::string(SCREENSCRAPER_SOFTNAME) + " " + static_cast<std::string>(PROGRAM_VERSION_STRING);
#else
		return "";
#endif
	}
}   // namespace

void ScraperHostTexts::cookies(void* out, EsAppend append) noexcept
{
	give(HttpReq::cookies(), out, append);
}

void ScraperHostTexts::setting(EsText name, void* out, EsAppend append) noexcept
{
	give(Settings::getInstance()->getString(text(name)), out, append);
}

void ScraperHostTexts::given(EsScraperGiven what, void* out, EsAppend append) noexcept
{
	switch (what)
	{
	case EsScraperGiven::Program:
		return give(program(), out, append);
	case EsScraperGiven::ScreenScraperLogin:
		return give(ScraperKeys::screenScraperDevLogin(), out, append);
	case EsScraperGiven::GamesDbKey:
		return give(ScraperKeys::gamesDBAPIKey(), out, append);
	case EsScraperGiven::HfsDbLogin:
		return give(ScraperKeys::hfsDBLogin(), out, append);
	case EsScraperGiven::Language:
		return give(EsLocale::language(), out, append);
	case EsScraperGiven::CacheFolder:
		return give(Paths::getCachePath(), out, append);
	}
}

void ScraperHostTexts::translate(EsText value, void* out, EsAppend append) noexcept
{
	give(_(text(value).c_str()), out, append);
}

void ScraperHostTexts::arcadeName(EsText stem, void* out, EsAppend append) noexcept
{
	give(MameNames::getInstance()->getRealName(text(stem)), out, append);
}

// With the time zone of ES
void ScraperHostTexts::date(void* /*context*/, EsText value, EsText format, void* out, EsAppend append, bool* isValid) noexcept
{
	Utils::Time::DateTime date(Utils::Time::stringToTime(text(value), text(format)));
	*isValid = date.isValid();
	give(date, out, append);
}
