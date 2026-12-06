#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"

#ifdef HAVE_FRIBIDI
#include <fribidi.h>
#endif

#ifdef HAVE_HARFBUZZ
#include <hb.h>
#include <hb-ft.h>
#endif

#include "resources/FontInternal.h"

std::vector<std::string> getFallbackFontPaths()
{
	std::vector<std::string> fallbackFonts = {
		":/fontawesome-webfont.ttf",
		":/DroidSansFallbackFull.ttf",   // japanese, chinese, present on Debian
		":/PyeojinGothic-Medium.ttf",    // korean font
		":/Vazirmatn-Regular.ttf",       // arabic
		":/Rubik-Regular.ttf"            // hebrew (https://fontmeme.com/polices/police-rubik-hebrew public domain)
	};

	std::vector<std::string> paths;

	for (const auto& font : fallbackFonts)
		if (ResourceManager::getInstance()->fileExists(font))
			paths.push_back(font);

	paths.shrink_to_fit();
	return paths;
}

#if defined(__x86_64__)
static std::map<std::string, ResourceData> globalTTFCache;
#endif

FT_Face Font::getFaceAtIndex(int index)
{
	static const std::vector<std::string> fallbackFonts = getFallbackFontPaths();

	if (index < 0 || index > (int)fallbackFonts.size())
		return nullptr;

	auto fit = mFaceCache.find(index);
	if (fit != mFaceCache.cend())
		return fit->second->face;

	const std::string& path = (index == 0 ? mPath : fallbackFonts.at(index - 1));

#if defined(__x86_64__)
	auto itCache = globalTTFCache.find(path);
	if (itCache == globalTTFCache.cend())
	{
		ResourceData dataX = ResourceManager::getInstance()->getFileData(path);
		globalTTFCache.insert(std::pair<std::string, ResourceData>(path, dataX));
		itCache = globalTTFCache.find(path);
	}

	if (itCache == globalTTFCache.cend())
		return nullptr;

	mFaceCache[index] = std::unique_ptr<FontFace>(new FontFace(std::move(itCache->second), mSize));
#else
	ResourceData data = ResourceManager::getInstance()->getFileData(path);
	mFaceCache[index] = std::unique_ptr<FontFace>(new FontFace(std::move(data), mSize));
#endif

	fit = mFaceCache.find(index);
	return fit != mFaceCache.cend() ? fit->second->face : nullptr;
}

FT_Face Font::getFaceForChar(unsigned int id, int* faceIndex)
{
	static const std::vector<std::string> fallbackFonts = getFallbackFontPaths();

	// look through our current font + fallback fonts to see if any have the glyph we're looking for
	for (unsigned int i = 0; i < fallbackFonts.size() + 1; i++)
	{
		FT_Face face = getFaceAtIndex(i);
		if (face == nullptr)
			continue;

		// i == 2 -> DroidSansFallbackFull
		// this font has a bug when handling Korean characters.
		if (i == 2 && Utils::String::isKorean(id))
			continue;

		if (FT_Get_Char_Index(face, id) != 0)
		{
			if (faceIndex != nullptr)
				*faceIndex = i;
			return face;
		}
	}

	// nothing has a valid glyph - return the "real" face so we get a "missing" character
	if (faceIndex != nullptr)
		*faceIndex = 0;
	return getFaceAtIndex(0);
}

void Font::clearFaceCache()
{
	mFaceCache.clear();
}
