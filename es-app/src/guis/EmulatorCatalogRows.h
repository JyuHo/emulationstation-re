#pragma once
#ifndef ES_APP_GUIS_EMULATOR_CATALOG_ROWS_H
#define ES_APP_GUIS_EMULATOR_CATALOG_ROWS_H

#include "catalog/EmulatorCatalog.h"
#include "es_rust_installer.h"

#include <string>

// What the list and the windows of the emulator catalog give to Rust
namespace GuiEmulatorCatalogDetail
{
	EsInstallState shown(catalog::State state);

	// The build that an emulator would install, or none. It must live as long as what gets it
	class ShownBuild
	{
	  public:
		explicit ShownBuild(const catalog::Build* build);

		const EsInstallBuild* get() const
		{
			return &mBuild;
		}
		std::string text() const;

	  private:
		std::string mSize;
		EsInstallBuild mBuild;
	};
}   // namespace GuiEmulatorCatalogDetail

#endif   // ES_APP_GUIS_EMULATOR_CATALOG_ROWS_H
