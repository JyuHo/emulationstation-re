#include "scrapers/ScraperHost.h"

#include "Log.h"
#include "Settings.h"
#include "scrapers/Scraper.h"
#include "utils/RustText.h"

#include <SDL3/SDL_timer.h>

using Utils::RustText::text;
using Utils::RustText::view;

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

	void cookies(void* out, EsAppend append) noexcept
	{
		const std::string file = HttpReq::cookies();
		append(out, view(file).data, file.size());
	}

	bool usesFileCache() noexcept
	{
		return Settings::UseFileCache();
	}

	void resize(EsText file, int32_t width, int32_t height) noexcept
	{
		resizeImage(text(file), width, height);
	}
}   // namespace

const EsScraperHost* ScraperHost::get()
{
	static const EsScraperHost host{ log, isOn, number, now, cookies, usesFileCache, resize };
	return &host;
}
