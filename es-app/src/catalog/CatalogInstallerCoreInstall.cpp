#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"
#include "catalog/CatalogPaths.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <filesystem>

namespace fs = std::filesystem;
using Utils::RustText::append;
using Utils::RustText::view;
using namespace catalog;
using namespace CatalogInstallerUtils;

CatalogInstaller::Result CatalogInstaller::installCore(const std::string& id, const Progress& progress)
{
	if (!isSafeId(id))
		return failed("bad id");

	std::string error;
	auto cat = currentCatalog(&error);
	if (!cat)
		return failed(error);

	auto core = cat->findCore(id);
	if (core == nullptr)
		return failed(_("Not in the catalog for this machine"));

	// The catalog contains one zip per core; only the library it names is kept.
	const std::string file = coreFile(id);
	const std::string zip = coreDownload(downloadsPath(), file);
	if (!download(core->url, zip, core->name, progress))
		return failed(_("Download failed"));

	const std::string staging = coreStaging(downloadsPath(), id);
	std::error_code ec;
	fs::remove_all(staging, ec);

	// Extract into a staging folder first, then move the core into place so a
	// failed download never leaves a partial library behind.
	report(progress, _("Extracting") + " " + core->name);
	bool extracted = extractZip(zip, staging, [&](const std::string& name)
	    { return es_catalog_core_archive_entry(view(name), view(file)); });
	fs::remove(zip, ec);

	const std::string stagedCore = corePath(staging, file);
	if (!extracted || !fs::exists(stagedCore))
	{
		fs::remove_all(staging, ec);
		return failed(_("The archive does not contain the core"));
	}

	fs::create_directories(coresPath(), ec);
	const std::string target = corePath(coresPath(), file);
	fs::rename(stagedCore, target, ec);
	if (ec)
	{
		fs::copy_file(stagedCore, target, fs::copy_options::overwrite_existing, ec);
	}
	fs::remove_all(staging, ec);
	if (!fs::exists(target))
		return failed(_("Cannot install the core"));

	// RetroArch needs the .info files to know what a core supports: fetched once, with the first core
	auto infoDir = coresPath() + "/info";
	if (!cat->coreInfoUrl.empty() && !fs::exists(coreInfo(coresPath(), id)))
	{
		const std::string infoZip = coreInfoArchive(downloadsPath());
		if (download(cat->coreInfoUrl, infoZip, "core info", progress))
			extractZip(infoZip, infoDir, [](const std::string& name)
			    { return es_catalog_core_info_entry(view(name)); });
		fs::remove(infoZip, ec);
	}

	// Record the install for es-launcher; the core files themselves live in the
	// shared cores directory.
	auto installed = loadInstalled();
	installed.cores[id] = { "core", core->version, target, {}, "" };
	if (!saveInstalled(installed))
		return failed(_("Cannot write") + " " + installedPath());

	return ok();
}
