// When the Windows installer could not install it: many emulators need the libraries of Microsoft Visual C++
#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using namespace CatalogInstallerUtils;

bool CatalogInstaller::lacksVisualCpp(const std::string& id)
{
	const auto installed = loadInstalled();
	const auto it = installed.emulators.find(id);
	return it != installed.emulators.cend() && !it->second.command.empty() && es_emulator_lacks_visual_cpp(Utils::RustText::view(it->second.command.front()));
}

CatalogInstaller::Result CatalogInstaller::installVisualCpp(const Progress& progress)
{
	const std::string name = "Microsoft Visual C++";
	const std::string file = downloadsPath() + "/vc_redist.x64.exe";
	if (!download("https://aka.ms/vs/17/release/vc_redist.x64.exe", file, name, progress))
		return failed(_("Download failed"));

	// It asks for the rights of the administrator by itself, and Windows then shows who signed it
	report(progress, _("Installing") + " " + name);
	const int code = run({ file, "/install", "/passive", "/norestart" });
	Utils::FileSystem::removeFile(file);

	const int newerIsThere = 1638;
	const int restartIsNeeded = 3010;
	return code == 0 || code == newerIsThere || code == restartIsNeeded ? ok() : failed(_("Microsoft Visual C++ was not installed"));
}
