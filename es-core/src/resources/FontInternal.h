#pragma once

#include "math/Vector2i.h"

#include <map>
#include <string>

// Extra transparent space around glyphs so the single-pass outline shader can
// sample neighbouring texels without picking up the next glyph.
constexpr int GLYPH_PADDING = 6;

// Characters replaced by a bundled fallback font when the main font lacks them.
extern std::map<unsigned int, std::string> substituableChars;

inline bool isWhiteSpace(unsigned int c)
{
	return c == ' ' || c == '\n' || c == '\t' || c == '\v' || c == '\f' || c == '\r';
}
