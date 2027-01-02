#include "catalog/ParseCatalog.h"

#include "catalog/CatalogReading.h"
#include "utils/RustText.h"

#include <utility>

namespace catalog
{
	using Utils::RustText::view;

	std::optional<Catalog> parseCatalog(const std::string& json, const std::string& arch, const std::string& catalogUrl, std::string* error)
	{
		CatalogReading reading;
		const EsCatalogReader reader = reading.reader();
		if (es_catalog_read(view(json), view(arch), view(catalogUrl), &reader))
			return std::move(reading.catalog);
		if (error)
			*error = reading.error;
		return std::nullopt;
	}
}   // namespace catalog
