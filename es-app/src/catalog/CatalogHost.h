#pragma once
#ifndef ES_APP_CATALOG_CATALOG_HOST_H
#define ES_APP_CATALOG_CATALOG_HOST_H

#include "es_rust_catalog_installer.h"

namespace CatalogHost
{
	// What the installer of Rust needs from the rest of ES
	const EsCatalogHost* get();
}   // namespace CatalogHost

#endif   // ES_APP_CATALOG_CATALOG_HOST_H
