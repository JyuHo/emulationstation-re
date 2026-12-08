#include "resources/Font.h"   // text cache

#include "renderers/Renderer.h"     // text cache
#include "utils/FileSystemUtil.h"   // text cache
#include "utils/StringUtil.h"       // text cache
#include "Log.h"                    // text cache
#include "math/Misc.h"              // text cache
#include "LocaleES.h"               // text cache

#include "ResourceManager.h"      // text cache
#include "TextureResource.h"      // text cache
#include "Settings.h"             // text cache
#include "ImageIO.h"              // text cache
#include <algorithm>              // text cache
#include "math/Transform4x4f.h"   // text cache

#ifdef HAVE_FRIBIDI    // text cache
#include <fribidi.h>   // text cache
#endif

#ifdef HAVE_HARFBUZZ
#include <hb.h>
#include <hb-ft.h>
#endif

#include "resources/FontInternal.h"

TextCache* Font::buildTextCache(const std::string& text, float offsetX, float offsetY, unsigned int color, float letterSpacing)
{
	return buildTextCache(text, Vector2f(offsetX, offsetY), color, 0.0f, ALIGN_LEFT, 1.5f, letterSpacing);
}

void TextCache::setColors(unsigned int color, unsigned int extraColor)
{
	const unsigned int convertedColor = Renderer::convertColor(color);
	const unsigned int convertedExtraColor = Renderer::convertColor(extraColor);

	for (auto it = vertexLists.begin(); it != vertexLists.end(); it++)
	{
		for (auto it2 = it->verts.begin(); it2 != it->verts.end(); it2++)
		{
			if (!renderingGlow && it2->saturation == 0)
				it2->col = convertedExtraColor;
			else
				it2->col = convertedColor;
		}
	}

	if (renderingGlow)
		return;

	unsigned int substitColor = Renderer::convertColor(0xFFFFFF00u | (color & 0xFFu));

	for (TextImageSubstitute& it : imageSubstitutes)
		for (int i = 0; i < 4; i++)
			it.vertex[i].col = substitColor;
}

void TextCache::setColor(unsigned int color)
{
	const unsigned int convertedColor = Renderer::convertColor(color);

	for (auto it = vertexLists.begin(); it != vertexLists.end(); it++)
		for (auto it2 = it->verts.begin(); it2 != it->verts.end(); it2++)
			it2->col = convertedColor;

	if (renderingGlow)
		return;

	unsigned int substitColor = Renderer::convertColor(0xFFFFFF00u | (color & 0xFFu));

	for (TextImageSubstitute& it : imageSubstitutes)
		for (int i = 0; i < 4; i++)
			it.vertex[i].col = substitColor;
}
