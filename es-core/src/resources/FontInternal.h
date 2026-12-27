#pragma once

#include "math/Vector2i.h"

#include <cstdint>
#include <map>
#include <string>

// Extra transparent space around glyphs so the single-pass outline shader can
// sample neighbouring texels without picking up the next glyph.
constexpr int GLYPH_PADDING = 6;

// Characters replaced by a bundled fallback font when the main font lacks them.
extern std::map<unsigned int, std::string> substituableChars;

// Whether the theme draws a picture for this letter. For es_rust.h, that does not use the font.
inline bool isSubstituable(void* /*font*/, uint32_t letter)
{
	return substituableChars.find(letter) != substituableChars.cend();
}
