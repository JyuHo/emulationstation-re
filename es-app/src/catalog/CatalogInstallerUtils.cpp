#include "catalog/CatalogInstallerUtils.h"
#include "LocaleES.h"

namespace CatalogInstallerUtils
{
	CatalogInstaller::Result ok(const std::string& message)
	{
		return { message, 0 };
	}

	CatalogInstaller::Result failed(const std::string& message)
	{
		return { message, 1 };
	}

	void report(const CatalogInstaller::Progress& progress, const std::string& text)
	{
		if (progress)
			progress(text);
	}
}   // namespace CatalogInstallerUtils
