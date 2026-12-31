// The probes and the folder helpers of the catalog that depend on the computer: the paths of ES, the PATH and the
// file system. The decisions are in Rust (rust/es-utils/src/catalog.rs).
#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"
#include "catalog/CatalogPaths.h"

#include "Paths.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <cstdlib>

namespace fs = std::filesystem;
using Utils::RustText::addItem;
using Utils::RustText::append;
using Utils::RustText::view;
using Utils::RustText::views;
using namespace catalog;

namespace CatalogInstallerUtils
{
	std::string downloadsPath()
	{
		std::string path;
		es_catalog_downloads_path(view(Paths::getCachePath()), &path, append);
		return path;
	}

	std::string userFlatpakPath()
	{
		const char* dataHome = std::getenv("XDG_DATA_HOME");
		std::string path;
		es_catalog_flatpak_user_path(view(dataHome != nullptr ? dataHome : ""), view(Paths::getHomePath()), &path, append);
		return path;
	}

	bool isFlatpakInstalled(const std::string& ref)
	{
		std::string path;
		es_catalog_flatpak_app_path(view(userFlatpakPath()), view(ref), &path, append);
		if (fs::exists(path))
			return true;
		es_catalog_flatpak_app_path(view("/var/lib/flatpak"), view(ref), &path, append);
		return fs::exists(path);
	}

	std::string fileNameOf(const std::string& url)
	{
		std::string name;
		es_catalog_file_name_of_url(view(url), &name, append);
		return name;
	}

	catalog::SystemConfigPaths systemConfigPaths()
	{
		catalog::SystemConfigPaths paths;
		paths.configDir = Paths::getConfigPath();
		paths.baseConfigPath = SystemData::getConfigPath();
		paths.gamesPath = Paths::isAbsent(Paths::getRomsPath()) ? "" : Paths::getRomsPath();
		const std::vector<std::string> configPaths = Paths::getSystemConfigPaths();
		const std::vector<std::string> dataPaths = Paths::getSystemDataPaths();
		const std::vector<EsText> configViews = views(configPaths);
		const std::vector<EsText> dataViews = views(dataPaths);
		es_catalog_system_roots(view(paths.configDir), view(Paths::getEmulationStationPath()), { configViews.data(), configViews.size() },
		    { dataViews.data(), dataViews.size() }, &paths.roots, addItem);
		return paths;
	}
}   // namespace CatalogInstallerUtils

bool CatalogInstaller::isFoundOnSystem(const Emulator& emulator)
{
	std::vector<uint8_t> binaries;
	binaries.reserve(emulator.binaries.size());
	for (auto& binary : emulator.binaries)
		binaries.push_back(CatalogInstallerUtils::findInPath(binary) ? 1 : 0);

	std::vector<uint8_t> flatpaks;
	flatpaks.reserve(emulator.builds.size());
	for (auto& build : emulator.builds)
		flatpaks.push_back(build.type == BuildType::Flatpak && CatalogInstallerUtils::isFlatpakInstalled(build.ref) ? 1 : 0);

	return es_catalog_found_system(binaries.data(), binaries.size(), flatpaks.data(), flatpaks.size());
}

bool CatalogInstaller::isCoreFoundOnSystem(const Core& core)
{
	const std::string file = CatalogInstallerUtils::coreFile(core.id);

	std::vector<std::string> dirs = { "/usr/lib/libretro", "/usr/lib64/libretro", "/usr/local/lib/libretro" };

	// Debian and Armbian: /usr/lib/<triplet>/libretro
	std::error_code ec;
	for (const auto& entry : fs::directory_iterator("/usr/lib", ec))
	{
		if (!entry.is_directory(ec))
			continue;
		std::string dir;
		if (es_catalog_core_extra_dir(view(entry.path().string()), &dir, append))
			dirs.push_back(dir);
	}

	std::vector<EsText> texts;
	texts.reserve(dirs.size());
	for (const std::string& dir : dirs)
		texts.push_back(view(dir));

	struct Exists
	{
		std::error_code error;
	};
	Exists state;
	const auto exists = [](void* context, EsText path) noexcept
	{
		auto* state = static_cast<Exists*>(context);
		return fs::exists(Utils::RustText::text(path), state->error);
	};
	return es_catalog_core_found(view(file), { texts.data(), texts.size() }, &state, exists);
}
