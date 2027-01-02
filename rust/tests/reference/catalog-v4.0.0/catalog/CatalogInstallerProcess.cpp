#include "catalog/CatalogInstallerUtils.h"

#include "Paths.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"

#include <cstdlib>

namespace fs = std::filesystem;

namespace CatalogInstallerUtils
{
	std::string downloadsPath()
	{
		return Paths::getCachePath() + "/catalog";
	}

	std::string userFlatpakPath()
	{
		const char* dataHome = std::getenv("XDG_DATA_HOME");
		if (dataHome && *dataHome)
			return std::string(dataHome) + "/flatpak";

		return Paths::getHomePath() + "/.local/share/flatpak";
	}

	bool isFlatpakInstalled(const std::string& ref)
	{
		return fs::exists(userFlatpakPath() + "/app/" + ref) || fs::exists("/var/lib/flatpak/app/" + ref);
	}

	bool makeExecutable(const fs::path& file)
	{
		std::error_code ec;
		fs::permissions(file, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
		return !ec;
	}

	std::string fileNameOf(const std::string& url)
	{
		auto name = Utils::FileSystem::getFileName(url);
		auto query = name.find('?');
		if (query != std::string::npos)
			name = name.substr(0, query);
		return name;
	}

	catalog::SystemConfigPaths systemConfigPaths()
	{
		catalog::SystemConfigPaths paths;
		paths.configDir = Paths::getConfigPath();
		paths.baseConfigPath = SystemData::getConfigPath();
		paths.gamesPath = Paths::isAbsent(Paths::getRomsPath()) ? "" : Paths::getRomsPath();
		paths.roots = { Paths::getConfigPath(), Paths::getEmulationStationPath() };
		paths.roots.insert(paths.roots.end(), Paths::getSystemConfigPaths().cbegin(), Paths::getSystemConfigPaths().cend());
		paths.roots.insert(paths.roots.end(), Paths::getSystemDataPaths().cbegin(), Paths::getSystemDataPaths().cend());
		return paths;
	}
}   // namespace CatalogInstallerUtils
