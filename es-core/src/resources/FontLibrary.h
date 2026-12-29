#pragma once
#ifndef ES_CORE_RESOURCES_FONT_LIBRARY_H
#define ES_CORE_RESOURCES_FONT_LIBRARY_H

// The libraries that read the fonts, for es-utils/src/fonts: FreeType draws the letters, HarfBuzz joins those of the
// Arabic, and FriBidi puts in order the texts that are read from the right.

#include "es_rust_fonts.h"

#include <string>

namespace FontLibrary
{
	// Fills what the fonts ask to FreeType and HarfBuzz
	void addTo(EsFontFunctions& functions);
	void addJoin(EsFontFunctions& functions);

	std::string orderFromRight(const std::string& text);
}   // namespace FontLibrary

#endif   // ES_CORE_RESOURCES_FONT_LIBRARY_H
