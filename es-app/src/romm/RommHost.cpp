#include "romm/RommHost.h"
#include "romm/RommHostLibrary.h"

#include "EmulationStation.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommMediaCache.h"
#include "romm/RommSaveGames.h"
#include "romm/RommSaves.h"
#include "romm/RommWork.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using namespace RommHostLibrary;

// Any thread can call them, and Rust copies the texts that they give. The other functions of the table are with what
// they give: the library, the collections, the medias and the saves
namespace
{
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

	void biosFolder(void* out, EsAppend append) noexcept
	{
		give(Paths::getBiosPath(), out, append);
	}

	bool usesFileCache() noexcept
	{
		return Settings::UseFileCache();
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
		translate, notify, Romm::RommSaves::syncAllAsync, Romm::lowerThreadPriority, cacheFolder, space, localTime, biosFolder,
		Romm::savesFolder, Romm::gamesWithSaves, Romm::refreshSaveStates,
		Romm::collectionsFolder, Romm::shownCollections, Romm::showCollections, Romm::gameLine, Romm::showMedia, HAS_PACKAGES };
	return &host;
}
