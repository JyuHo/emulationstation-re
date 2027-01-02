#pragma once
#ifndef ES_APP_CATALOG_CATALOG_READING_H
#define ES_APP_CATALOG_CATALOG_READING_H

#include "catalog/EmulatorCatalog.h"
#include "es_rust.h"

#include <string>
#include <vector>

// The catalog goes to Rust and comes from it
namespace catalog
{
	// The catalog, or the reason why there is none
	struct CatalogReading
	{
		Catalog catalog;
		std::string error;

		EsCatalogReader reader();   // that fills this one
	};

	// They point to the texts of the builds, that must live longer
	std::vector<EsBuild> viewsOf(const std::vector<Build>& builds);
}   // namespace catalog

#endif   // ES_APP_CATALOG_CATALOG_READING_H
