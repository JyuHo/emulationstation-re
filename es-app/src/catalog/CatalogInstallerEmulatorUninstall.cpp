#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "utils/FileSystemUtil.h"

#include <filesystem>

namespace fs = std::filesystem;
using namespace catalog;
using namespace CatalogInstallerUtils;

CatalogInstaller::Result CatalogInstaller::uninstallEmulator(const std::string& id, const Progress& progress)
{
	if (!isSafeId(id))
		return failed("bad id");

	auto installed = loadInstalled();
	auto it = installed.emulators.find(id);
	if (it == installed.emulators.end())
		return failed(_("Not installed by EmulationStation"));

	report(progress, _("Removing") + " " + id);

	if (it->second.type == "flatpak")
	{
		if (!isSafeId(it->second.ref))
			return failed("bad flatpak ref");

		if (run({ "flatpak", "uninstall", "--user", "--noninteractive", "-y", it->second.ref }) != 0 && isFlatpakInstalled(it->second.ref))
			return failed(_("Flatpak uninstallation failed"));
	}
	else
	{
		// Only ever delete inside the emulators directory
		fs::path dir = fs::path(emulatorsPath()) / id;
		std::error_code ec;
		fs::remove_all(dir, ec);
		if (ec)
			return failed(_("Cannot remove") + " " + dir.string());
	}

	installed.emulators.erase(id);
	if (!saveInstalled(installed))
		return failed(_("Cannot write") + " " + installedPath());

	std::string configError;
	if (!removeSystemConfigs(id, Paths::getConfigPath(), &configError))
		LOG(LogWarning) << "Catalog: " << id << " is removed, but es_systems_*.cfg could not be updated: " << configError;

	return ok();
}
