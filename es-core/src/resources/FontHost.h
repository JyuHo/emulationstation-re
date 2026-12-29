#pragma once
#ifndef ES_CORE_RESOURCES_FONT_HOST_H
#define ES_CORE_RESOURCES_FONT_HOST_H

// What the fonts (es-utils/src/fonts) ask of ES: the files, the settings and the drawing.

#include "es_rust_fonts.h"

namespace FontHost
{
	// Opened when the first font is asked
	EsFonts* fonts();
}   // namespace FontHost

#endif   // ES_CORE_RESOURCES_FONT_HOST_H
