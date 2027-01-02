#include "scrapers/ScraperHost.h"

#include "Genres.h"
#include "Log.h"
#include "Settings.h"
#include "es_rust_scraper_sites.h"
#include "scrapers/Scraper.h"
#include "scrapers/ScraperHostTexts.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

#include <SDL3/SDL_timer.h>

using Utils::RustText::text;

// Any thread can call them, and Rust copies the texts that they give
namespace
{
	void log(uint8_t level, EsText line) noexcept
	{
		LOG(static_cast<LogLevel>(level)) << text(line);
	}

	bool isOn(EsText setting) noexcept
	{
		return Settings::getInstance()->getBool(text(setting));
	}

	int32_t number(EsText setting) noexcept
	{
		return Settings::getInstance()->getInt(text(setting));
	}

	int64_t now() noexcept
	{
		return static_cast<int64_t>(SDL_GetTicks());
	}

	bool usesFileCache() noexcept
	{
		return Settings::UseFileCache();
	}

	void resize(EsText file, int32_t width, int32_t height) noexcept
	{
		resizeImage(text(file), width, height);
	}

	int64_t seconds() noexcept
	{
		return Utils::Time::DateTime::now().getTime();
	}
}   // namespace

const EsScraperHost* ScraperHost::get()
{
	using namespace ScraperHostTexts;
	static const EsScraperHost host{ log, isOn, number, now, cookies, usesFileCache, resize, setting, given, translate, Genres::names, arcadeName, seconds, { nullptr, date } };
	return &host;
}
