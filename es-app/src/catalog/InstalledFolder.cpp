#include "catalog/EmulatorCatalog.h"
#include "catalog/CatalogPaths.h"

namespace catalog
{
	void Installed::moveTo(const std::string& folder)
	{
		CatalogInstallerUtils::moveInstalled(emulators, folder);
	}
}   // namespace catalog
