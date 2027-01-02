#pragma once

// For the tests: reads a catalog without the installer

#include "catalog/EmulatorCatalog.h"

namespace catalog
{
	// Parses catalog.json, keeping what runs on `arch` (as uname -m says it). `catalogUrl` is
	// where it was downloaded from: relative logos are resolved against it. Returns nothing,
	// with the reason in `error`, if the document is not a catalog of a format ES knows.
	std::optional<Catalog> parseCatalog(const std::string& json, const std::string& arch, const std::string& catalogUrl, std::string* error = nullptr);
}   // namespace catalog
