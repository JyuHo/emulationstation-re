#include "resources/Font.h"   // glyph build

#include "renderers/Renderer.h"     // glyph atlas
#include "utils/FileSystemUtil.h"   // glyph build
#include "utils/StringUtil.h"       // glyph build
#include "Log.h"                    // glyph build
#include "math/Misc.h"              // glyph build
#include "LocaleES.h"               // glyph build

#include "ResourceManager.h"      // glyph build
#include "TextureResource.h"      // glyph atlas
#include "Settings.h"             // glyph build
#include "ImageIO.h"              // glyph build
#include <algorithm>              // glyph build
#include "math/Transform4x4f.h"   // glyph cache

#ifdef HAVE_FRIBIDI    // glyph cache
#include <fribidi.h>   // glyph cache
#endif                 // glyph cache

#ifdef HAVE_HARFBUZZ   // glyph cache
#include <hb.h>        // glyph build
#include <hb-ft.h>     // glyph build
#endif                 // glyph cache

#include "resources/FontInternal.h"   // glyph build

Font::Glyph* Font::getGlyph(unsigned int id)   // glyph atlas
{                                              // glyph build
	if (id < 255)                              // glyph cache
	{                                          // glyph build
		// FCA Optimisation : array is faster than a map
		// When computing & displaying long descriptions in gamelist views, it can come here textsize*2 times per frame
		Glyph* fastCache = mGlyphCacheArray[id];   // glyph atlas
		if (fastCache != nullptr)                  // ASCII fast cache
			return fastCache;                      // already built
	}   // glyph build
	else   // glyph build
	{      // glyph build
		// is it already loaded?
		auto it = mGlyphMap.find(id);   // glyph atlas
		if (it != mGlyphMap.cend())     // unicode cache
			return it->second;          // glyph cache
	}   // glyph build

	// nope, need to make a glyph
	int faceIndex = 0;                                                                                           // glyph cache
	FT_Face face = getFaceForChar(id, &faceIndex);                                                               // fallback face
	if (!face)                                                                                                   // glyph cache
	{                                                                                                            // glyph build
		LOG(LogError) << "Could not find appropriate font face for character " << id << " for font " << mPath;   // glyph cache
		return nullptr;                                                                                          // glyph cache
	}   // glyph build

	FT_GlyphSlot g = face->glyph;   // current slot

	if (FT_Load_Char(face, id, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))                                                        // NOLINT(bugprone-signed-bitwise)
	{                                                                                                                         // glyph build
		LOG(LogError) << "Could not find glyph for character " << id << " for font " << mPath << ", size " << mSize << "!";   // glyph atlas
		return nullptr;                                                                                                       // glyph cache
	}

	Vector2i glyphSize(g->bitmap.width, g->bitmap.rows);   // glyph atlas

	FontTexture* tex = nullptr;   // glyph atlas
	Vector2i cursor;
	getTextureForNewGlyph(glyphSize, tex, cursor);   // glyph atlas

	// getTextureForNewGlyph can fail if the glyph is bigger than the max texture size (absurdly large font size)
	if (tex == nullptr)   // no atlas space
	{
		LOG(LogError) << "Could not create glyph for character " << id << " for font " << mPath << ", size " << mSize << " (no suitable texture found)!";   // glyph atlas
		return nullptr;                                                                                                                                     // glyph cache
	}

	// create glyph
	Glyph* pGlyph = new Glyph();   // glyph atlas

	pGlyph->texture = tex;                                                                                                                // glyph atlas
	pGlyph->texPos = Vector2f((float)cursor.x() / (float)tex->textureSize.x(), (float)cursor.y() / (float)tex->textureSize.y());          // glyph atlas
	pGlyph->texSize = Vector2f((float)glyphSize.x() / (float)tex->textureSize.x(), (float)glyphSize.y() / (float)tex->textureSize.y());   // glyph atlas
	pGlyph->advance = Vector2f((float)g->metrics.horiAdvance / 64.0f, (float)g->metrics.vertAdvance / 64.0f);                             // glyph atlas
	pGlyph->bearing = Vector2f((float)g->metrics.horiBearingX / 64.0f, (float)g->metrics.horiBearingY / 64.0f);                           // glyph atlas
	pGlyph->cursor = cursor;                                                                                                              // glyph atlas
	pGlyph->glyphSize = glyphSize;                                                                                                        // glyph atlas
	pGlyph->faceIndex = faceIndex;                                                                                                        // glyph cache
	pGlyph->glyphIndex = g->glyph_index;

	// upload glyph bitmap to texture
	if (glyphSize.x() > 0 && glyphSize.y() > 0)                                                                                                      // non-empty bitmap
		Renderer::updateTexture(tex->textureId, Renderer::Texture::ALPHA, cursor.x(), cursor.y(), glyphSize.x(), glyphSize.y(), g->bitmap.buffer);   // glyph cache

	// update max glyph height - Limit to ascii table. If we don't it can take in the fallback fonts
	if (glyphSize.y() > mMaxGlyphHeight && id >= 32 && id < 128)   // ASCII metrics
		mMaxGlyphHeight = glyphSize.y();                           // glyph cache

	mGlyphMap[id] = pGlyph;   // glyph cache

	if (id < 255)                        // glyph cache
		mGlyphCacheArray[id] = pGlyph;   // glyph cache

	// done
	return pGlyph;
}

Font::Glyph* Font::getGlyphForIndex(int faceIndex, unsigned int glyphIndex)
{
	const auto key = std::make_pair(faceIndex, glyphIndex);
	auto cached = mGlyphIndexMap.find(key);
	if (cached != mGlyphIndexMap.cend())   // index cache
		return cached->second;

	FT_Face face = getFaceAtIndex(faceIndex);
	if (face == nullptr)
		return nullptr;

	if (FT_Load_Glyph(face, glyphIndex, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
	{
		LOG(LogError) << "Could not load shaped glyph " << glyphIndex << " for font " << mPath;
		return nullptr;
	}

	FT_GlyphSlot g = face->glyph;
	Vector2i glyphSize(g->bitmap.width, g->bitmap.rows);

	FontTexture* tex = nullptr;
	Vector2i cursor;
	getTextureForNewGlyph(glyphSize, tex, cursor);
	if (tex == nullptr)
		return nullptr;

	Glyph* pGlyph = new Glyph();
	pGlyph->texture = tex;
	pGlyph->texPos = Vector2f((float)cursor.x() / (float)tex->textureSize.x(), (float)cursor.y() / (float)tex->textureSize.y());
	pGlyph->texSize = Vector2f((float)glyphSize.x() / (float)tex->textureSize.x(), (float)glyphSize.y() / (float)tex->textureSize.y());
	pGlyph->advance = Vector2f((float)g->metrics.horiAdvance / 64.0f, (float)g->metrics.vertAdvance / 64.0f);
	pGlyph->bearing = Vector2f((float)g->metrics.horiBearingX / 64.0f, (float)g->metrics.horiBearingY / 64.0f);
	pGlyph->cursor = cursor;
	pGlyph->glyphSize = glyphSize;
	pGlyph->faceIndex = faceIndex;
	pGlyph->glyphIndex = glyphIndex;

	if (glyphSize.x() > 0 && glyphSize.y() > 0)
		Renderer::updateTexture(tex->textureId, Renderer::Texture::ALPHA, cursor.x(), cursor.y(), glyphSize.x(), glyphSize.y(), g->bitmap.buffer);

	mGlyphIndexMap[key] = pGlyph;
	return pGlyph;
}

// completely recreate the texture data for all textures based on mGlyphs information
void Font::rebuildTextures()
{
	// recreate OpenGL textures
	for (auto tex : mTextures)
		tex->initTexture();

	// reupload the texture data
	for (auto it = mGlyphMap.cbegin(); it != mGlyphMap.cend(); it++)
	{
		FT_Face face = getFaceForChar(it->first);
		FT_GlyphSlot glyphSlot = face->glyph;

		// load the glyph bitmap through FT
		FT_Load_Char(face, it->first, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT);   // NOLINT(bugprone-signed-bitwise)

		Glyph* glyph = it->second;

		// upload to texture
		Renderer::updateTexture(glyph->texture->textureId, Renderer::Texture::ALPHA,
		    glyph->cursor.x(), glyph->cursor.y(),
		    glyph->glyphSize.x(), glyph->glyphSize.y(),
		    glyphSlot->bitmap.buffer);
	}

	for (auto it = mGlyphIndexMap.cbegin(); it != mGlyphIndexMap.cend(); it++)
	{
		FT_Face face = getFaceAtIndex(it->first.first);
		if (face == nullptr || FT_Load_Glyph(face, it->first.second, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
			continue;

		Glyph* glyph = it->second;
		Renderer::updateTexture(glyph->texture->textureId, Renderer::Texture::ALPHA,
		    glyph->cursor.x(), glyph->cursor.y(),
		    glyph->glyphSize.x(), glyph->glyphSize.y(),
		    face->glyph->bitmap.buffer);
	}
}
