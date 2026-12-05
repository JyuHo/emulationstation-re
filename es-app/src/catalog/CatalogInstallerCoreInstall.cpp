#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <filesystem>

namespace fs = std::filesystem;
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

	// The catalog contains one zip per core; only the .so it names is kept.
	auto zip = downloadsPath() + "/" + id + "_libretro.so.zip";
	if (!download(core->url, zip, core->name, progress))
		return failed(_("Download failed"));

	auto file = id + "_libretro.so";
	auto staging = downloadsPath() + "/" + id + ".core";
	std::error_code ec;
	fs::remove_all(staging, ec);

	// Extract into a staging folder first, then move the core into place so a
	// failed download never leaves a partial library behind.
	report(progress, _("Extracting") + " " + core->name);
	bool extracted = extractZip(zip, staging, [&](const std::string& name)
	    { return name == file; });
	fs::remove(zip, ec);

	if (!extracted || !fs::exists(staging + "/" + file))
	{
		fs::remove_all(staging, ec);
		return failed(_("The archive does not contain the core"));
	}

	fs::create_directories(coresPath(), ec);
	auto target = coresPath() + "/" + file;
	fs::rename(staging + "/" + file, target, ec);
	if (ec)
	{
		fs::copy_file(staging + "/" + file, target, fs::copy_options::overwrite_existing, ec);
	}
	fs::remove_all(staging, ec);
	if (!fs::exists(target))
		return failed(_("Cannot install the core"));

	// RetroArch needs the .info files to know what a core supports: fetched once, with the first core
	auto infoDir = coresPath() + "/info";
	if (!cat->coreInfoUrl.empty() && !fs::exists(infoDir + "/" + id + "_libretro.info"))
	{
		auto infoZip = downloadsPath() + "/info.zip";
		if (download(cat->coreInfoUrl, infoZip, "core info", progress))
			extractZip(infoZip, infoDir, [](const std::string& name)
			    { return Utils::String::endsWith(name, ".info") && name.find('/') == std::string::npos; });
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
