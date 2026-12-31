#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"
#include "catalog/CatalogPaths.h"

#include "LocaleES.h"

#include <filesystem>

namespace fs = std::filesystem;
using namespace catalog;
using namespace CatalogInstallerUtils;

CatalogInstaller::Result CatalogInstaller::uninstallCore(const std::string& id, const Progress& progress)
{
	if (!isSafeId(id))
		return failed("bad id");

	auto installed = loadInstalled();
	if (installed.cores.count(id) == 0)
		return failed(_("Not installed by EmulationStation"));

	report(progress, _("Removing") + " " + id);

	std::error_code ec;
	fs::remove(corePath(coresPath(), coreFile(id)), ec);
	if (ec)
		return failed(_("Cannot remove the core"));

	installed.cores.erase(id);
	if (!saveInstalled(installed))
		return failed(_("Cannot write") + " " + installedPath());

	return ok();
}
