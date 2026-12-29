#pragma once

#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogSystemConfig.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// Helpers shared by the catalog installer implementation files, kept out of the public header because they
// only describe how a download, an archive or a catalog entry is handled internally.
namespace CatalogInstallerUtils
{
	CatalogInstaller::Result ok(const std::string& message = "OK");
	CatalogInstaller::Result failed(const std::string& message);
	void report(const CatalogInstaller::Progress& progress, const std::string& text);
	bool download(const std::string& url, const std::string& file, const std::string& label, const CatalogInstaller::Progress& progress);

	const char* defaultCatalogUrl();
	const char* flathubRepo();

	std::string downloadsPath();
	int run(const std::vector<std::string>& argv, const std::function<void(const std::string&)>& onLine = nullptr);
	bool findInPath(const std::string& binary);
	std::string tarProgram();                      // that reads .7z too on Windows
	std::string coreFile(const std::string& id);   // the name of its library
	std::string userFlatpakPath();
	bool isFlatpakInstalled(const std::string& ref);
	bool makeExecutable(const std::filesystem::path& file);

	bool extractZip(const std::string& zipFile, const std::string& destination, const std::function<bool(const std::string&)>& filter = nullptr);
	bool extractArchive(const std::string& archive, const std::string& destination);

	std::string fileNameOf(const std::string& url);
	catalog::SystemConfigPaths systemConfigPaths();
	void writeEmulatorShortcut(const catalog::Emulator& emulator, const catalog::InstalledItem& item);
}   // namespace CatalogInstallerUtils
