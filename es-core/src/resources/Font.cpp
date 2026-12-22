#include "resources/Font.h"
#include "resources/FontInternal.h"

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

FT_Library Font::sLibrary = nullptr;   // shared FreeType library

int Font::getSize() const
{
	return mSize;   // scaled point size
}

std::map<std::pair<std::string, int>, std::weak_ptr<Font>> Font::sFontMap;   // font cache
std::map<unsigned int, std::string> substituableChars;                       // fallback glyphs

Font::FontFace::FontFace(ResourceData&& d, int size) : data(d)
{
	int err = FT_New_Memory_Face(sLibrary, data.ptr.get(), (FT_Long)data.length, 0, &face);   // load in memory
	if (!err)
		FT_Set_Pixel_Sizes(face, 0, size);   // requested size
	else
		face = nullptr;   // failed to open
}

Font::FontFace::~FontFace()
{
	if (face)
		FT_Done_Face(face);   // release FreeType face
}

void Font::initLibrary()
{
	if (sLibrary != nullptr)
		return;

	if (FT_Init_FreeType(&sLibrary))   // one library per process
	{
		sLibrary = nullptr;   // initialization failed
		LOG(LogError) << "Error initializing FreeType!";
	}
}

size_t Font::getMemoryUsage() const
{
	size_t memUsage = 0;

	for (auto tex : mTextures)
		memUsage += (tex->textureId != 0 ? tex->textureSize.x() * tex->textureSize.y() * 4 : 0);   // atlas bytes

	for (auto it = mFaceCache.cbegin(); it != mFaceCache.cend(); it++)
		memUsage += it->second->data.length;   // face file bytes

	return memUsage;
}

size_t Font::getTotalMemoryUsage()
{
	size_t total = 0;

	auto it = sFontMap.cbegin();
	while (it != sFontMap.cend())
	{
		if (it->second.expired())
		{
			it = sFontMap.erase(it);   // drop expired fonts
			continue;
		}

		total += it->second.lock()->getMemoryUsage();   // live font
		it++;
	}

	return total;
}

Font::Font(int size, const std::string& path, bool menuScaling) : mSize(size), mPath(path)
{
	mSize = size;
	// if(mSize > 160) mSize = 160; // maximize the font size while it is causing issues on linux

	// GPI
	float scale = menuScaling ? Renderer::ScreenSettings::menuFontScale() : Renderer::ScreenSettings::fontScale();
	if (scale > 0.0f && scale != 1.0f)
		mSize = size * scale;

	if (mSize == 0)
		mSize = 2;

	mLoaded = true;   // glyphs are available
	mMaxGlyphHeight = 0;
	mAlphabetWidth = -1.0f;

	if (!sLibrary)
		initLibrary();

	for (unsigned int i = 0; i < 255; i++)
		mGlyphCacheArray[i] = nullptr;   // ASCII cache

	// Glyphs load on demand: only the ASCII height is measured here, without textures
	for (unsigned int i = 32; i < 128; i++)
	{
		FT_Face face = getFaceForChar(i);
		if (face && !FT_Load_Char(face, i, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
			mMaxGlyphHeight = std::max(mMaxGlyphHeight, static_cast<int>(face->glyph->bitmap.rows));
	}

	clearFaceCache();
}

Font::~Font()
{
	unload();

	for (auto tex : mTextures)
		delete tex;

	mTextures.clear();
}

void Font::reload()
{
	if (mLoaded)
		return;

	Renderer::bindTexture(0);   // unbind atlas
	rebuildTextures();
	clearFaceCache();
	Renderer::bindTexture(0);

	mLoaded = true;
}

bool Font::unload()
{
	if (mLoaded)
	{
		for (auto tex : mTextures)
			tex->deinitTexture();

		clearFaceCache();

		mLoaded = false;   // textures released
		return true;
	}

	return false;
}

std::shared_ptr<Font> Font::get(int size, const std::string& path, bool menuScaling)
{
	const std::string canonicalPath = Utils::FileSystem::getCanonicalPath(path);   // cache key

	float scale = menuScaling ? Renderer::ScreenSettings::menuFontScale() : Renderer::ScreenSettings::fontScale();
	int scaledSize = size * scale;

	std::pair<std::string, int> def(canonicalPath.empty() ? getDefaultPath() : canonicalPath, scaledSize);
	auto foundFont = sFontMap.find(def);
	if (foundFont != sFontMap.cend())
	{
		if (!foundFont->second.expired())
			return foundFont->second.lock();
	}

	std::shared_ptr<Font> font = std::shared_ptr<Font>(new Font(size, def.first, menuScaling));
	sFontMap[def] = std::weak_ptr<Font>(font);
	ResourceManager::getInstance()->addReloadable(font);
	return font;
}

Font::FontTexture::FontTexture()
{
	textureId = 0;
	textureSize = Vector2i::Zero();   // set by getTextureForNewGlyph
	writePos = Vector2i::Zero();
	rowHeight = 0;
}

Font::FontTexture::~FontTexture()
{
	deinitTexture();
}
