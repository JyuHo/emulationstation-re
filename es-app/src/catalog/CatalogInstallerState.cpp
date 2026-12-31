#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogPaths.h"
#include "catalog/CatalogInstallerUtils.h"

namespace fs = std::filesystem;
using namespace catalog;
using namespace CatalogInstallerUtils;

bool CatalogInstaller::isFlatpakAvailable()
{
	static const bool available = findInPath("flatpak");
	return available;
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
