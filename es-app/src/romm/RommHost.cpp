#include "romm/RommHost.h"

#include "EmulationStation.h"
#include "Log.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemConf.h"
#include "Window.h"
#include "es_rust.h"
#include "romm/RommConfig.h"
#include "romm/RommMediaCache.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"
#include "romm/RommWork.h"
#include "utils/RustText.h"

#include <ctime>

using Utils::RustText::text;

namespace
{
	void give(const std::string& value, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	void log(uint8_t level, EsText line) noexcept
	{
		LOG(static_cast<LogLevel>(level)) << text(line);
	}

	void setting(EsText name, void* out, EsAppend append) noexcept
	{
		give(SystemConf::getInstance()->get(text(name)), out, append);
	}

	bool isOn(EsText name) noexcept
	{
		return SystemConf::getInstance()->getBool(text(name), false);
	}

	void folder(void* out, EsAppend append) noexcept
	{
		give(Romm::getConfigDirectory(), out, append);
	}

	void deviceName(void* out, EsAppend append) noexcept
	{
		give(Romm::getDeviceName(), out, append);
	}

	void version(void* out, EsAppend append) noexcept
	{
		give(PROGRAM_VERSION_STRING, out, append);
	}

	bool usesFileCache() noexcept
	{
		return Settings::UseFileCache();
	}

	void translate(EsText message, void* out, EsAppend append) noexcept
	{
		give(_(text(message).c_str()), out, append);
	}

	void notify(EsText message) noexcept
	{
		if (Window* window = Romm::RommSync::getWindow())
			window->postToUiThread([window, shown = text(message)]
			    { window->displayNotificationMessage(shown); });
	}

	void cacheFolder(void* out, EsAppend append) noexcept
	{
		give(Romm::getCacheRoot(), out, append);
	}

	bool space(EsText folder, EsRommDisk* disk) noexcept
	{
		unsigned long long total = 0;
		unsigned long long available = 0;
		if (!Romm::diskSpace(text(folder), total, available))
			return false;
		*disk = { total, available };
		return true;
	}

	void localTime(void* out, EsAppend append) noexcept
	{
		const time_t now = time(nullptr);
		struct tm local;
		localtime_r(&now, &local);
		char date[32];
		strftime(date, sizeof(date), "%Y-%m-%d %H:%M", &local);
		give(date, out, append);
	}

#ifdef BATOCERA
	constexpr bool HAS_PACKAGES = true;
#else
	constexpr bool HAS_PACKAGES = false;
#endif
}   // namespace

const EsRommHost* Romm::host()
{
	static const EsRommHost host{ log, setting, isOn, folder, deviceName, version, usesFileCache,
		translate, notify, Romm::RommSaves::syncAllAsync, Romm::lowerThreadPriority, cacheFolder, space, localTime, HAS_PACKAGES };
	return &host;
}
