#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "es_rust.h"
#include "utils/RustText.h"

using namespace catalog;
using namespace CatalogInstallerUtils;

bool CatalogInstaller::hasOwnFiles(const std::string& id)
{
	return isSafeId(id) && es_emulator_folder_has_own_files(Utils::RustText::view(emulatorsPath() + "/" + id));
}

CatalogInstaller::Result CatalogInstaller::uninstallEmulator(const std::string& id, bool keepsOwnFiles, const Progress& progress)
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
		const std::string dir = emulatorsPath() + "/" + id;
		if (!es_emulator_folder_uninstall(Utils::RustText::view(dir), keepsOwnFiles))
			return failed(_("Cannot remove") + " " + dir);
	}

	const std::string shortcutGames = Paths::getRomsPath();
	std::string shortcutError;
	if (!es_emulator_shortcut_remove(Utils::RustText::view(id), Utils::RustText::view(shortcutGames), &shortcutError, Utils::RustText::append))
		LOG(LogWarning) << "Catalog: " << id << " is removed, but its shortcut could not be removed: " << shortcutError;

	installed.emulators.erase(id);
	if (!saveInstalled(installed))
		return failed(_("Cannot write") + " " + installedPath());

	std::string configError;
	if (!removeSystemConfigs(id, Paths::getConfigPath(), &configError))
		LOG(LogWarning) << "Catalog: " << id << " is removed, but es_systems_*.cfg could not be updated: " << configError;

	return ok();
}
