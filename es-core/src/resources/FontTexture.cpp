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

bool Font::FontTexture::findEmpty(const Vector2i& size, Vector2i& cursor_out)
{
	if (size.x() >= textureSize.x() || size.y() >= textureSize.y())
		return false;

	if (writePos.x() + size.x() + GLYPH_PADDING >= textureSize.x() && writePos.y() + rowHeight + size.y() + GLYPH_PADDING < textureSize.y())
	{
		// row full, but it should fit on the next row
		// move cursor to next row
		writePos = Vector2i(0, writePos.y() + rowHeight + GLYPH_PADDING);
		rowHeight = 0;
	}

	if (writePos.x() + size.x() + GLYPH_PADDING >= textureSize.x() || writePos.y() + size.y() + GLYPH_PADDING >= textureSize.y())
	{
		// nope, still won't fit
		return false;
	}

	cursor_out = writePos;
	writePos[0] += size.x() + GLYPH_PADDING;

	if (size.y() > rowHeight)
		rowHeight = size.y();

	return true;
}

void Font::FontTexture::initTexture()
{
	if (textureId == 0)
	{
		textureId = Renderer::createTexture(Renderer::Texture::ALPHA, true, false, textureSize.x(), textureSize.y(), nullptr);
		if (textureId == 0)
			LOG(LogError) << "FontTexture::initTexture() failed to create texture " << textureSize.x() << "x" << textureSize.y();
	}
}

void Font::FontTexture::deinitTexture()
{
	if (textureId != 0)
	{
		Renderer::destroyTexture(textureId);
		textureId = 0;
	}
}

void Font::getTextureForNewGlyph(const Vector2i& glyphSize, FontTexture*& tex_out, Vector2i& cursor_out)
{
	if (mTextures.size())
	{
		// check if the most recent texture has space
		tex_out = mTextures.back();

		// will this one work?
		if (tex_out->findEmpty(glyphSize, cursor_out))
			return;   // yes

		LOG(LogDebug) << "Glyph texture cache full, creating a new texture cache for " << Utils::FileSystem::getFileName(mPath) << " " << mSize << "pt";
	}

	// current textures are full,
	// make a new one
	FontTexture* tex = new FontTexture();

	// a square atlas sized from the font, as glyphs now arrive on demand
	int atlasSize = Math::min(1024, Math::max(mSize * 6, Math::max(glyphSize.x(), glyphSize.y()) + GLYPH_PADDING * 2));
	tex->textureSize = Vector2i(atlasSize, atlasSize);
	tex->initTexture();

	tex_out = tex;

	mTextures.push_back(tex);

	bool ok = tex_out->findEmpty(glyphSize, cursor_out);
	if (!ok)
	{
		LOG(LogError) << "Glyph too big to fit on a new texture (glyph size > " << tex_out->textureSize.x() << ", " << tex_out->textureSize.y() << ")!";
		mTextures.pop_back();   // do not keep a dangling pointer
		delete tex;
		tex_out = nullptr;
	}
}
