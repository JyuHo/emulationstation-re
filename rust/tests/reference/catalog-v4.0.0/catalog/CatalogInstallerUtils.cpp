#include "catalog/CatalogInstallerUtils.h"
#include "LocaleES.h"

namespace CatalogInstallerUtils
{
	constexpr const char* DEFAULT_CATALOG_URL = "https://raw.githubusercontent.com/JyuHo/es-re-catalog/main/catalog.json";
	constexpr const char* FLATHUB_REPO = "https://dl.flathub.org/repo/flathub.flatpakrepo";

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

	const char* defaultCatalogUrl()
	{
		return DEFAULT_CATALOG_URL;
	}

	const char* flathubRepo()
	{
		return FLATHUB_REPO;
	}
}   // namespace CatalogInstallerUtils
