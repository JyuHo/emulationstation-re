#pragma once
#ifndef ES_APP_GUIS_GUI_EMULATOR_CATALOG_INTERNAL_H
#define ES_APP_GUIS_GUI_EMULATOR_CATALOG_INTERNAL_H

#include "catalog/EmulatorCatalog.h"

#include <string>

// Shared between the list and the dialogs of the emulator catalog: both show the build that an
// emulator would install, as a version, an archive size or a flatpak reference.
namespace GuiEmulatorCatalogDetail
{
	std::string buildText(const catalog::Build* build);
}

#endif   // ES_APP_GUIS_GUI_EMULATOR_CATALOG_INTERNAL_H
