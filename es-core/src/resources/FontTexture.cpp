#include "resources/Font.h"

#include "Log.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"

void Font::FontTexture::initTexture()
{
	if (textureId == 0)
	{
		textureId = Renderer::createTexture(Renderer::Texture::ALPHA, true, false, atlas.width, atlas.height, nullptr);
		if (textureId == 0)
			LOG(LogError) << "FontTexture::initTexture() failed to create texture " << atlas.width << "x" << atlas.height;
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
		if (es_atlas_place(&tex_out->atlas, glyphSize.x(), glyphSize.y(), &cursor_out.x(), &cursor_out.y()))
			return;   // yes

		LOG(LogDebug) << "Glyph texture cache full, creating a new texture cache for " << Utils::FileSystem::getFileName(mPath) << " " << mSize << "pt";
	}

	// current textures are full,
	// make a new one
	FontTexture* tex = new FontTexture();

	// a square atlas sized from the font, as glyphs now arrive on demand
	const int side = es_atlas_side(mSize, glyphSize.x(), glyphSize.y());
	tex->atlas = { side, side, 0, 0, 0 };
	tex->initTexture();

	tex_out = tex;

	mTextures.push_back(tex);

	if (!es_atlas_place(&tex->atlas, glyphSize.x(), glyphSize.y(), &cursor_out.x(), &cursor_out.y()))
	{
		LOG(LogError) << "Glyph too big to fit on a new texture (glyph size > " << tex_out->atlas.width << ", " << tex_out->atlas.height << ")!";
		mTextures.pop_back();   // do not keep a dangling pointer
		delete tex;
		tex_out = nullptr;
	}
}
