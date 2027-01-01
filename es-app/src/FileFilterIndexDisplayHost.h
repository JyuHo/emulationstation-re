#pragma once
#ifndef ES_APP_FILE_FILTER_INDEX_DISPLAY_HOST_H
#define ES_APP_FILE_FILTER_INDEX_DISPLAY_HOST_H

#include <string>

struct EsFilters;

// The summary of the active filters, composed by Rust (rust/es-utils/src/game_filters.rs).
std::string filterDisplayLabel(const EsFilters* filters, bool includeText);

#endif   // ES_APP_FILE_FILTER_INDEX_DISPLAY_HOST_H
