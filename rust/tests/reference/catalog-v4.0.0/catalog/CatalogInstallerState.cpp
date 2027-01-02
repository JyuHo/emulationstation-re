#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "utils/StringUtil.h"

namespace fs = std::filesystem;
using namespace catalog;
using namespace CatalogInstallerUtils;

bool CatalogInstaller::isFlatpakAvailable()
{
	static const bool available = findInPath("flatpak");
	return available;
}

bool CatalogInstaller::isFoundOnSystem(const Emulator& emulator)
{
	for (auto& binary : emulator.binaries)
		if (findInPath(binary))
			return true;

	for (auto& build : emulator.builds)
		if (build.type == BuildType::Flatpak && isFlatpakInstalled(build.ref))
			return true;

	return false;
}

bool CatalogInstaller::isCoreFoundOnSystem(const Core& core)
{
	const std::string file = coreFile(core.id);

	std::vector<std::string> dirs = { "/usr/lib/libretro", "/usr/lib64/libretro", "/usr/local/lib/libretro" };

	// Debian and Armbian: /usr/lib/<triplet>/libretro
	std::error_code ec;
	for (const auto& entry : fs::directory_iterator("/usr/lib", ec))
	{
		if (entry.is_directory(ec) && Utils::String::endsWith(entry.path().filename().string(), "-linux-gnu"))
		{
			std::string dir = entry.path().string();
			dir += "/libretro";
			dirs.push_back(dir);
		}
	}

	for (const auto& dir : dirs)
	{
		std::string candidate = dir;
		candidate += '/';
		candidate += file;
		if (fs::exists(candidate, ec))
			return true;
	}

	return false;
}

State CatalogInstaller::state(const Emulator& emulator, const Installed& installed)
{
	bool system = installed.emulators.count(emulator.id) == 0 && isFoundOnSystem(emulator);
	return emulatorState(emulator, installed, isFlatpakAvailable(), system);
}

State CatalogInstaller::state(const Core& core, const Installed& installed)
{
	bool system = installed.cores.count(core.id) == 0 && isCoreFoundOnSystem(core);
	return coreState(core, installed, system);
}
