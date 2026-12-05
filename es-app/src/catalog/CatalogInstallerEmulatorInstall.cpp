#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/Sha256.h"
#include "utils/StringUtil.h"

#include <filesystem>
#include <regex>

namespace fs = std::filesystem;
using namespace catalog;
using namespace CatalogInstallerUtils;

CatalogInstaller::Result CatalogInstaller::installEmulator(const std::string& id, const Progress& progress)
{
	if (!isSafeId(id))
		return failed("bad id");

	std::string error;
	auto cat = currentCatalog(&error);
	if (!cat)
		return failed(error);

	auto emulator = cat->findEmulator(id);
	if (emulator == nullptr)
		return failed(_("Not in the catalog for this machine"));

	auto build = preferredBuild(*emulator, isFlatpakAvailable());
	if (build == nullptr)
		return failed(_("Needs Flatpak, which is not installed"));

	InstalledItem item;
	item.type = typeName(build->type);
	item.version = build->version;

	if (build->type == BuildType::Flatpak)
	{
		report(progress, _("Installing") + " " + emulator->name + " (Flatpak)");

		if (build->remote == "flathub")
			run({ "flatpak", "remote-add", "--user", "--if-not-exists", "flathub", flathubRepo() });

		int code = run({ "flatpak", "install", "--user", "--noninteractive", "-y", build->remote, build->ref },
		    [&](const std::string& line)
		    { report(progress, emulator->name + " : " + line); });

		if (code != 0)
			return failed(_("Flatpak installation failed"));

		item.ref = build->ref;
		item.command = { "flatpak", "run", build->ref };
	}
	else
	{
		auto archive = downloadsPath() + "/" + id + "-" + fileNameOf(build->url);
		if (!download(build->url, archive, emulator->name, progress))
			return failed(_("Download failed"));

		report(progress, _("Checking") + " " + emulator->name);
		if (Utils::Sha256::ofFile(archive) != Utils::String::toLower(build->sha256))
		{
			Utils::FileSystem::removeFile(archive);
			return failed(_("The downloaded file is corrupted"));
		}

		// Install next to the current version, then swap, so a failure leaves it untouched
		fs::path target = fs::path(emulatorsPath()) / id;
		fs::path staging = fs::path(emulatorsPath()) / (id + ".new");
		std::error_code ec;
		fs::remove_all(staging, ec);
		fs::create_directories(staging, ec);

		fs::path program;
		if (build->type == BuildType::AppImage)
		{
			program = staging / (id + ".AppImage");
			fs::rename(archive, program, ec);
			if (ec)
			{
				fs::copy_file(archive, program, ec);
				fs::remove(archive);
			}
		}
		else
		{
			report(progress, _("Extracting") + " " + emulator->name);
			bool extracted = extractArchive(archive, staging.string());
			fs::remove(archive, ec);
			if (!extracted)
			{
				fs::remove_all(staging, ec);
				return failed(_("Cannot extract the archive"));
			}

			std::regex exec;
			try
			{
				exec = std::regex(build->exec);
			}
			catch (const std::regex_error&)
			{
				fs::remove_all(staging, ec);
				return failed("bad exec pattern");
			}

			for (auto& entry : fs::recursive_directory_iterator(staging, ec))
			{
				auto relative = fs::relative(entry.path(), staging, ec).generic_string();
				if (entry.is_regular_file(ec) && std::regex_search(relative, exec))
				{
					program = entry.path();
					break;
				}
			}

			if (program.empty())
			{
				fs::remove_all(staging, ec);
				return failed(_("The archive does not contain the emulator"));
			}
		}

		if (ec || !makeExecutable(program))
		{
			fs::remove_all(staging, ec);
			return failed(_("Cannot install the emulator"));
		}

		auto relativeProgram = fs::relative(program, staging, ec);

		fs::path previous = fs::path(emulatorsPath()) / (id + ".old");
		fs::remove_all(previous, ec);
		if (fs::exists(target))
			fs::rename(target, previous, ec);

		fs::rename(staging, target, ec);
		if (ec)
		{
			std::error_code ignored;
			fs::remove_all(staging, ignored);
			if (fs::exists(previous, ignored))
				fs::rename(previous, target, ignored);
			return failed(_("Cannot install the emulator"));
		}
		fs::remove_all(previous, ec);

		item.path = target.string();
		item.command = { (target / relativeProgram).string() };
	}

	auto installed = loadInstalled();
	installed.emulators[id] = item;
	if (!saveInstalled(installed))
		return failed(_("Cannot write") + " " + installedPath());

	std::string configError;
	if (!writeSystemConfigs(*emulator, item, systemConfigPaths(), &configError))
		LOG(LogWarning) << "Catalog: " << emulator->name << " is installed, but es_systems_*.cfg could not be written: " << configError;

	return ok();
}
