#include "romm/RommHost.h"

#include "EmulationStation.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "romm/RommConfig.h"
#include "utils/RustText.h"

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
}   // namespace

const EsRommHost* Romm::host()
{
	static const EsRommHost host{ log, setting, isOn, folder, deviceName, version, usesFileCache };
	return &host;
}
