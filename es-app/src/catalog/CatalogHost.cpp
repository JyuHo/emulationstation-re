#include "catalog/CatalogHost.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "catalog/EmulatorCatalog.h"
#include "services/WebRequests.h"
#include "utils/RustText.h"

#include <regex>
#include <string>

using Utils::RustText::text;
using Utils::RustText::view;

// Any thread can call them, and Rust copies the texts that they give
namespace
{
	void give(const std::string& value, void* out, EsAppend append)
	{
		const EsText piece = view(value);
		append(out, piece.data, piece.length);
	}

	void log(uint8_t level, EsText line) noexcept
	{
		LOG(static_cast<LogLevel>(level)) << text(line);
	}

	void translate(EsText message, void* out, EsAppend append) noexcept
	{
		give(_(text(message).c_str()), out, append);
	}

	std::string pathOf(EsCatalogPlace place)
	{
		switch (place)
		{
		case EsCatalogPlace::Address:
			return SystemConf::getInstance()->get("global.catalog.url");
		case EsCatalogPlace::Architecture:
			return catalog::hostArchitecture();
		case EsCatalogPlace::Emulators:
			return Paths::getEmulatorsPath();
		case EsCatalogPlace::Cores:
			return Paths::getCoresPath();
		case EsCatalogPlace::Cache:
			return Paths::getCachePath();
		case EsCatalogPlace::Home:
			return Paths::getHomePath();
		case EsCatalogPlace::Games:
			return Paths::getRomsPath();
		case EsCatalogPlace::PresentGames:
			return Paths::isAbsent(Paths::getRomsPath()) ? "" : Paths::getRomsPath();
		case EsCatalogPlace::Saves:
			return Paths::getSavesPath();
		case EsCatalogPlace::Bios:
			return Paths::getBiosPath();
		case EsCatalogPlace::Config:
			return Paths::getConfigPath();
		case EsCatalogPlace::Systems:
			return SystemData::getConfigPath();
		case EsCatalogPlace::Program:
			return Paths::getEmulationStationPath();
		}
		return "";
	}

	void place(EsCatalogPlace place, void* out, EsAppend append) noexcept
	{
		give(pathOf(place), out, append);
	}

	void systemFolders(void* out, EsAppend add) noexcept
	{
		for (const std::string& folder : Paths::getSystemConfigPaths())
			give(folder, out, add);
		for (const std::string& folder : Paths::getSystemDataPaths())
			give(folder, out, add);
	}

	int32_t hasMatch(EsText expression, EsText name) noexcept
	{
		try
		{
			return std::regex_search(text(name), std::regex(text(expression))) ? 1 : 0;
		}
		catch (const std::regex_error&)
		{
			return -1;
		}
	}
}   // namespace

const EsCatalogHost* CatalogHost::get()
{
	static const EsCatalogHost host{ webRequests(), log, translate, place, systemFolders, hasMatch };
	return &host;
}
