#include "resources/Font.h"

#include "Log.h"
#include "renderers/Renderer.h"

// Draws the letter that the face has just loaded in a texture
std::unique_ptr<Font::Glyph> Font::createGlyph(FT_GlyphSlot slot, int faceIndex)
{
	const Vector2i size(slot->bitmap.width, slot->bitmap.rows);

	FontTexture* tex = nullptr;
	Vector2i cursor;
	getTextureForNewGlyph(size, tex, cursor);

	// It fails if the glyph is bigger than the max texture size (absurdly large font size)
	if (tex == nullptr)
		return nullptr;

	const auto width = static_cast<float>(tex->atlas.width);
	const auto height = static_cast<float>(tex->atlas.height);

	auto glyph = std::make_unique<Glyph>();
	glyph->texture = tex;
	glyph->shape = {
		{ (float)cursor.x() / width, (float)cursor.y() / height, (float)size.x() / width, (float)size.y() / height },
		{ (float)size.x(), (float)size.y() },
		{ (float)slot->metrics.horiBearingX / 64.0f, (float)slot->metrics.horiBearingY / 64.0f },
		(float)slot->metrics.horiAdvance / 64.0f
	};
	glyph->cursor = cursor;
	glyph->glyphSize = size;
	glyph->faceIndex = faceIndex;
	glyph->glyphIndex = slot->glyph_index;

	if (size.x() > 0 && size.y() > 0)
		Renderer::updateTexture(tex->textureId, Renderer::Texture::ALPHA, cursor.x(), cursor.y(), size.x(), size.y(), slot->bitmap.buffer);

	return glyph;
}

Font::Glyph* Font::getGlyph(unsigned int id)
{
	if (id < 255)
	{
		// FCA Optimisation : array is faster than a map
		// When computing & displaying long descriptions in gamelist views, it can come here textsize*2 times per frame
		Glyph* fastCache = mGlyphCacheArray[id];
		if (fastCache != nullptr)
			return fastCache;
	}
	else
	{
		// is it already loaded?
		auto it = mGlyphMap.find(id);
		if (it != mGlyphMap.cend())
			return it->second.get();
	}

	// nope, need to make a glyph
	int faceIndex = 0;
	FT_Face face = getFaceForChar(id, &faceIndex);
	if (!face)
	{
		LOG(LogError) << "Could not find appropriate font face for character " << id << " for font " << mPath;
		return nullptr;
	}

	if (FT_Load_Char(face, id, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
	{
		LOG(LogError) << "Could not find glyph for character " << id << " for font " << mPath << ", size " << mSize << "!";
		return nullptr;
	}

	auto glyph = createGlyph(face->glyph, faceIndex);
	if (glyph == nullptr)
	{
		LOG(LogError) << "Could not create glyph for character " << id << " for font " << mPath << ", size " << mSize << " (no suitable texture found)!";
		return nullptr;
	}

	// mMaxGlyphHeight is measured once, in the constructor: glyphs now load on
	// demand, and the first ones must not change the height of the text
	Glyph* result = glyph.get();
	mGlyphMap[id] = std::move(glyph);

	if (id < 255)
		mGlyphCacheArray[id] = result;

	return result;
}

Font::Glyph* Font::getGlyphForIndex(int faceIndex, unsigned int glyphIndex)
{
	const auto key = std::make_pair(faceIndex, glyphIndex);
	auto cached = mGlyphIndexMap.find(key);
	if (cached != mGlyphIndexMap.cend())
		return cached->second.get();

	FT_Face face = getFaceAtIndex(faceIndex);
	if (face == nullptr)
		return nullptr;

	if (FT_Load_Glyph(face, glyphIndex, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
	{
		LOG(LogError) << "Could not load shaped glyph " << glyphIndex << " for font " << mPath;
		return nullptr;
	}

	auto glyph = createGlyph(face->glyph, faceIndex);
	if (glyph == nullptr)
		return nullptr;

	return (mGlyphIndexMap[key] = std::move(glyph)).get();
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

		Glyph* glyph = it->second.get();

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

		Glyph* glyph = it->second.get();
		Renderer::updateTexture(glyph->texture->textureId, Renderer::Texture::ALPHA,
		    glyph->cursor.x(), glyph->cursor.y(),
		    glyph->glyphSize.x(), glyph->glyphSize.y(),
		    face->glyph->bitmap.buffer);
	}
}
