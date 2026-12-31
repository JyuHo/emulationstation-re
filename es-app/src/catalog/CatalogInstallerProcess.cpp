#include "catalog/CatalogInstallerUtils.h"

#include "Paths.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"

#include <cstdlib>

namespace fs = std::filesystem;

namespace CatalogInstallerUtils
{
	bool makeExecutable(const fs::path& file)
	{
		std::error_code ec;
		fs::permissions(file, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
		return !ec;
	}
}   // namespace CatalogInstallerUtils
