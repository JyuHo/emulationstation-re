#include "catalog/CatalogInstallerUtils.h"

#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

namespace fs = std::filesystem;

namespace CatalogInstallerUtils
{
	bool extractZip(const std::string& zipFile, const std::string& destination, const std::function<bool(const std::string&)>& filter)
	{
		Utils::Zip::ZipFile zip;
		if (!zip.load(zipFile))
			return false;

		fs::create_directories(destination);

		for (auto& name : zip.namelist())
		{
			// Refuse entries that would land outside the destination
			if (!es_catalog_zip_entry_allowed(Utils::RustText::view(name)))
				continue;

			if (Utils::String::endsWith(name, "/"))
			{
				fs::create_directories(fs::path(destination) / name);
				continue;
			}

			if (filter && !filter(name))
				continue;

			fs::create_directories((fs::path(destination) / name).parent_path());
			if (!zip.extract(name, destination))
				return false;
		}

		return true;
	}

	bool extractArchive(const std::string& archive, const std::string& destination)
	{
		if (Utils::String::toLower(Utils::FileSystem::getExtension(archive)) == ".zip")
			return extractZip(archive, destination);

		// tar.gz, tar.xz, tar.zst, 7z...: tar guesses what it is
		fs::create_directories(destination);
		return run({ tarProgram(), "-xf", archive, "-C", destination, "--no-same-owner" }) == 0;
	}
}   // namespace CatalogInstallerUtils
