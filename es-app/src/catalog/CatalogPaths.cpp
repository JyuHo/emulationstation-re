// The paths of the emulator catalog. The rules are in Rust (rust/es-utils/src/catalog.rs); this file only gives
// the texts back to C++.
#include "catalog/CatalogPaths.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

// Where a core library, or a file extracted into its folder, goes.
std::string CatalogInstallerUtils::corePath(const std::string& folder, const std::string& file)
{
	std::string path;
	es_catalog_core_target_path(view(folder), view(file), &path, append);
	return path;
}

// The archive of a core in the downloads folder.
std::string CatalogInstallerUtils::coreDownload(const std::string& downloads, const std::string& file)
{
	std::string path;
	es_catalog_core_download_path(view(downloads), view(file), &path, append);
	return path;
}

// The staging folder of a core.
std::string CatalogInstallerUtils::coreStaging(const std::string& downloads, const std::string& id)
{
	std::string path;
	es_catalog_core_staging_path(view(downloads), view(id), &path, append);
	return path;
}

// The .info file of a core in the shared folder.
std::string CatalogInstallerUtils::coreInfo(const std::string& cores, const std::string& id)
{
	std::string path;
	es_catalog_core_info_path(view(cores), view(id), &path, append);
	return path;
}

// The archive of all the .info files of the cores.
std::string CatalogInstallerUtils::coreInfoArchive(const std::string& downloads)
{
	std::string path;
	es_catalog_core_info_archive(view(downloads), &path, append);
	return path;
}

// Where an emulator archive is downloaded.
std::string CatalogInstallerUtils::emulatorDownload(const std::string& downloads, const std::string& id, const std::string& url)
{
	std::string path;
	es_catalog_emulator_download_path(view(downloads), view(id), view(url), &path, append);
	return path;
}

// The staging folder next to the installed emulator.
std::string CatalogInstallerUtils::emulatorStaging(const std::string& emulators, const std::string& id)
{
	std::string path;
	es_catalog_emulator_staging_path(view(emulators), view(id), &path, append);
	return path;
}

// The folder of the installed emulator.
std::string CatalogInstallerUtils::emulatorTarget(const std::string& emulators, const std::string& id)
{
	std::string path;
	es_catalog_emulator_target_path(view(emulators), view(id), &path, append);
	return path;
}

// The path of the program that starts the installed emulator.
std::string CatalogInstallerUtils::emulatorProgram(const std::string& target, const std::string& relative)
{
	std::string path;
	es_catalog_emulator_program_path(view(target), view(relative), &path, append);
	return path;
}

// The pattern that finds the program in the folder of a downloaded emulator.
std::string CatalogInstallerUtils::programPattern(bool isArchive, const std::string& archiveProgram)
{
	std::string pattern;
	es_catalog_program_pattern(isArchive, view(archiveProgram), &pattern, append);
	return pattern;
}

// The installed emulators follow the folder of ES when it is moved.
void CatalogInstallerUtils::moveInstalled(std::map<std::string, catalog::InstalledItem>& emulators, const std::string& folder)
{
	for (auto& [id, item] : emulators)
	{
		std::string path;
		es_catalog_installed_emulator_path(view(folder), view(id), &path, append);
		if (item.path.empty() || item.path == path)
			continue;
		for (std::string& part : item.command)
		{
			std::string moved;
			if (es_catalog_moved_command(view(part), view(item.path), view(path), &moved, append))
				part = moved;
		}
		item.path = path;
	}
}
