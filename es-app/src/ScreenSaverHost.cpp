// The rest of ES as the Rust screensaver sees it: its settings, its clock and its log. The files,
// the games and the actions are in the ScreenSaverHost*.cpp files; the logic is in
// rust/es-utils/src/screensaver.
#include "ScreenSaverHost.h"
#include "ScreenSaverHostInternal.h"

#include "LocaleES.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include "es_rust_screensaver.h"
#include "utils/Randomizer.h"
#include "utils/RustText.h"

#include <cstdint>
#include <ctime>
#include <string>

using Utils::RustText::text;

namespace
{

	void settingString(void*, EsText name, void* out, EsAppend append) noexcept
	{
		screenSaverHostGive(Settings::getInstance()->getString(text(name)), out, append);
	}

	bool settingBool(void*, EsText name) noexcept
	{
		return Settings::getInstance()->getBool(text(name));
	}

	int32_t settingInt(void*, EsText name) noexcept
	{
		return Settings::getInstance()->getInt(text(name));
	}

	void systemConf(void*, EsText name, void* out, EsAppend append) noexcept
	{
		screenSaverHostGive(SystemConf::getInstance()->get(text(name)), out, append);
	}

	int32_t randomValue(void*, int32_t max) noexcept
	{
		return Randomizer::random(max);
	}

	void logMessage(void*, EsSaverLevel level, EsText message) noexcept
	{
		if (level == ES_SAVER_ERROR)
			LOG(LogError) << text(message);
		else
			LOG(LogDebug) << text(message);
	}

	int64_t now(void*) noexcept
	{
		return static_cast<int64_t>(time(nullptr));
	}

	void formatTime(void*, int64_t timestamp, EsText formatText, void* out, EsAppend append) noexcept
	{
		const std::string format = text(formatText);
		const time_t stamp = static_cast<time_t>(timestamp);
		struct tm* info = localtime(&stamp);
		char buffer[64] = {};
		if (info != nullptr)
			std::strftime(buffer, sizeof(buffer), format.c_str(), info);
		screenSaverHostGive(std::string(buffer), out, append);
	}

	void language(void*, void* out, EsAppend append) noexcept
	{
		screenSaverHostGive(EsLocale::language(), out, append);
	}
}   // namespace

const EsSaverHost* screenSaverHost()
{
	static const EsSaverHost HOST = []
	{
		EsSaverHost host = {};
		host.settingString = settingString;
		host.settingBool = settingBool;
		host.settingInt = settingInt;
		host.systemConf = systemConf;
		host.random = randomValue;
		host.log = logMessage;
		host.now = now;
		host.formatTime = formatTime;
		host.language = language;
		screenSaverHostFillFiles(host);
		screenSaverHostFillGames(host);
		screenSaverHostFillActions(host);
		return host;
	}();
	return &HOST;
}
