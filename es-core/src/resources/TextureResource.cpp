#include "resources/TextureResource.h"

#include "es_rust_textures.h"
#include "utils/RustText.h"

TextureResource::TextureResource(EsTexture* texture)
    : mTexture(texture)
{
}

std::shared_ptr<TextureResource> TextureResource::of(EsTexture* texture)
{
	return texture != nullptr ? std::make_shared<TextureResource>(texture) : nullptr;
}

TextureResource::~TextureResource()
{
	es_texture_close(mTexture);
}

const EsTexture* TextureResource::handle(const std::shared_ptr<TextureResource>& texture)
{
	return texture != nullptr ? texture->mTexture : nullptr;
}

void TextureResource::updateFromExternalPixels(unsigned char* dataRGBA, size_t width, size_t height)
{
	es_texture_show(mTexture, dataRGBA, { static_cast<int32_t>(width), static_cast<int32_t>(height) });
}

void TextureResource::initFromMemory(const char* data, size_t length)
{
	es_texture_replace(mTexture, { reinterpret_cast<const uint8_t*>(data), length });
}

void TextureResource::rasterizeAt(size_t width, size_t height)
{
	// The sizes are unsigned: a negative theme size is mirrored by Math::rasterSize() before the
	// conversion, where a direct cast of a negative float would be undefined.
	es_texture_grow(mTexture, { static_cast<float>(width), static_cast<float>(height) });
}

const Vector2i TextureResource::getSize() const
{
	const EsPixels size = es_texture_size(mTexture);
	return Vector2i(size.width, size.height);
}

const Vector2f TextureResource::getPhysicalSize() const
{
	const EsArea size = es_texture_own_size(mTexture);
	return Vector2f(size.width, size.height);
}

bool TextureResource::isLoaded() const
{
	return es_texture_is_loaded(mTexture);
}

bool TextureResource::isTiled() const
{
	return es_texture_is_repeated(mTexture);
}

bool TextureResource::isScalable() const
{
	return es_texture_is_drawing(mTexture);
}

void TextureResource::setRequired(bool value) const
{
	es_texture_set_required(mTexture, value);
}

bool TextureResource::bind()
{
	return es_texture_bind(mTexture);
}

void TextureResource::reload() const
{
	es_texture_ask(mTexture);
}
