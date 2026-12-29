#include "catalog/CatalogInstallerUtils.h"

#include "PathsSystem.h"
#include "utils/FileSystemUtil.h"

namespace CatalogInstallerUtils
{
	std::string tarProgram()
	{
		// The one of Windows 10 does not read .7z
		const std::string own = Utils::FileSystem::getParent(PathsSystem::program(".")) + "/runtime/libs/bsdtar.exe";
		return Utils::FileSystem::exists(own) ? own : "tar";
	}
}   // namespace CatalogInstallerUtils
