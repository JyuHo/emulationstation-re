#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/Sha256.h"
#include "utils/StringUtil.h"

#include <filesystem>
#include <regex>

namespace fs = std::filesystem;
using namespace catalog;
using namespace CatalogInstallerUtils;
using Utils::RustText::view;

namespace
{
	// These functions return why they failed, or nothing
	std::string installFlatpak(const Emulator& emulator, const Build& build, const CatalogInstaller::Progress& progress)
	{
		report(progress, _("Installing") + " " + emulator.name + " (Flatpak)");

		if (build.remote == "flathub")
			run({ "flatpak", "remote-add", "--user", "--if-not-exists", "flathub", flathubRepo() });

		const int code = run({ "flatpak", "install", "--user", "--noninteractive", "-y", build.remote, build.ref },
		    [&](const std::string& line)
		    { report(progress, emulator.name + " : " + line); });
		return code == 0 ? "" : _("Flatpak installation failed");
	}

	fs::path findProgram(const fs::path& folder, const std::string& pattern)
	{
		std::error_code ec;
		const std::regex exec(pattern);
		for (const auto& entry : fs::recursive_directory_iterator(folder, ec))
			if (entry.is_regular_file(ec) && std::regex_search(fs::relative(entry.path(), folder, ec).generic_string(), exec))
				return entry.path();
		return {};
	}

	// Puts what was downloaded in the folder, that is empty
	std::string unpack(const Build& build, const std::string& file, const fs::path& folder, const std::string& id)
	{
		std::error_code ec;
		if (build.type == BuildType::Archive)
		{
			const bool isExtracted = extractArchive(file, folder.string());
			fs::remove(file, ec);
			return isExtracted ? "" : _("Cannot extract the archive");
		}

		const fs::path program = folder / (id + ".AppImage");
		fs::rename(file, program, ec);
		if (ec)
		{
			fs::copy_file(file, program, ec);
			fs::remove(file);
		}
		return ec ? _("Cannot install the emulator") : "";
	}

	// The program, in the folder that is ready to take the place of the installed one
	std::string prepare(const Build& build, const std::string& file, const fs::path& folder, const std::string& id, fs::path& program)
	{
		if (const std::string error = unpack(build, file, folder, id); !error.empty())
			return error;
		if (!es_emulator_folder_prepare(view(folder.string()), view(build.portableMark)))
			return _("Cannot install the emulator");

		try
		{
			program = findProgram(folder, build.type == BuildType::Archive ? build.exec : "\\.AppImage$");
		}
		catch (const std::regex_error&)
		{
			return "bad exec pattern";
		}
		if (program.empty())
			return _("The archive does not contain the emulator");
		return makeExecutable(program) ? "" : _("Cannot install the emulator");
	}

	std::string installFiles(const Emulator& emulator, const Build& build, const CatalogInstaller::Progress& progress, InstalledItem& item)
	{
		const std::string& id = emulator.id;
		const std::string file = downloadsPath() + "/" + id + "-" + fileNameOf(build.url);
		if (!download(build.url, file, emulator.name, progress))
			return _("Download failed");

		report(progress, _("Checking") + " " + emulator.name);
		if (Utils::Sha256::ofFile(file) != Utils::String::toLower(build.sha256))
		{
			Utils::FileSystem::removeFile(file);
			return _("The downloaded file is corrupted");
		}

		// Install next to the current version, then swap, so a failure leaves it untouched
		const fs::path target = fs::path(CatalogInstaller::emulatorsPath()) / id;
		const fs::path staging = fs::path(CatalogInstaller::emulatorsPath()) / (id + ".new");
		std::error_code ec;
		fs::remove_all(staging, ec);
		fs::create_directories(staging, ec);

		report(progress, _("Extracting") + " " + emulator.name);
		fs::path program;
		std::string error = prepare(build, file, staging, id, program);
		const fs::path relativeProgram = fs::relative(program, staging, ec);
		const bool isKnown = CatalogInstaller::loadInstalled().emulators.count(id) > 0;
		if (error.empty() && !es_emulator_folder_replace(view(target.string()), view(staging.string()), isKnown))
			error = _("Cannot install the emulator");
		if (!error.empty())
		{
			fs::remove_all(staging, ec);
			return error;
		}

		item.path = target.generic_string();
		item.command = { (target / relativeProgram).generic_string() };
		return "";
	}
}   // namespace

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
		error = installFlatpak(*emulator, *build, progress);
		item.ref = build->ref;
		item.command = { "flatpak", "run", build->ref };
	}
	else
		error = installFiles(*emulator, *build, progress, item);
	if (!error.empty())
		return failed(error);

	auto installed = loadInstalled();
	installed.emulators[id] = item;
	if (!saveInstalled(installed))
		return failed(_("Cannot write") + " " + installedPath());

	const std::string shortcutGames = Paths::getRomsPath();
	const std::string shortcutConfigs = Paths::getConfigPath() + "/emulators";
	const std::string shortcutSaves = Paths::getSavesPath();
	const std::string shortcutCache = Paths::getCachePath();
	const std::string shortcutBios = Paths::getBiosPath();
	const EsEmulatorShortcutPlaces shortcutPlaces{ view(shortcutGames), view(shortcutConfigs), view(shortcutSaves), view(shortcutCache), view(shortcutBios) };
	const std::vector<EsText> shortcutCommand = Utils::RustText::views(item.command);
	std::string shortcutError;
	if (!es_emulator_shortcut_install(view(emulator->id), view(emulator->name), { shortcutCommand.data(), shortcutCommand.size() }, &shortcutPlaces, &shortcutError, Utils::RustText::append))
		LOG(LogWarning) << "Catalog: " << emulator->name << " is installed, but its shortcut could not be written: " << shortcutError;

	std::string configError;
	if (!writeSystemConfigs(*emulator, item, systemConfigPaths(), &configError))
		LOG(LogWarning) << "Catalog: " << emulator->name << " is installed, but es_systems_*.cfg could not be written: " << configError;

	return ok();
}
