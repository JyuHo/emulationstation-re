#pragma once
#ifndef ES_APP_FILE_DATA_EMULATOR_VIEWS_H
#define ES_APP_FILE_DATA_EMULATOR_VIEWS_H

#include "es_rust_app_custom_filters.h"

#include <vector>

struct EmulatorData;

// The extensions of an emulator and its cores, kept alive for the call to Rust.
struct EmulatorExtensionViews
{
	EsText name;
	std::vector<EsText> incompatible;
	std::vector<std::vector<EsText>> coreIncompatible;
	std::vector<EsAppCoreExtensions> cores;
};

std::vector<EmulatorExtensionViews> readEmulatorExtensionViews(const std::vector<EmulatorData>& emulators);

#endif   // ES_APP_FILE_DATA_EMULATOR_VIEWS_H
