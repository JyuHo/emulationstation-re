#include "resources/TextureResource.h"

#include "Settings.h"
#include "resources/TextureHost.h"
#include "utils/RustText.h"

namespace
{
	// All the pictures. Its threads stop at the end of ES
	struct Textures
	{
		EsTextures* const all = TextureHost::open();

		~Textures()
		{
			es_textures_close(all);
		}
	};

	const Textures TEXTURES;   // NOLINT
}

TextureResource::TextureResource(const std::string& path, bool tile, bool linear, bool dynamic, bool allowAsync, const MaxSizeInfo* maxSize)
{
	const bool isReadLater = allowAsync && Settings::getInstance()->getBool("AsyncImages");
	const EsPictureLimit limit = maxSize != nullptr ? EsPictureLimit{ maxSize->x(), maxSize->y(), maxSize->externalZoom() } : EsPictureLimit{};
	mTexture = es_texture_open(TEXTURES.all, Utils::RustText::view(path), { tile, linear, !dynamic, isReadLater }, maxSize != nullptr ? &limit : nullptr);
}

TextureResource::~TextureResource()
{
	es_texture_close(mTexture);
}

void TextureResource::updateFromExternalPixels(unsigned char* dataRGBA, size_t width, size_t height)
{
	es_texture_show(mTexture, dataRGBA, { static_cast<int32_t>(width), static_cast<int32_t>(height) });
}

void TextureResource::initFromMemory(const char* data, size_t length)
{
	es_texture_replace(mTexture, { reinterpret_cast<const uint8_t*>(data), length });
}

void TextureResource::cancelAsync(const std::shared_ptr<TextureResource>& texture)
{
	if (texture != nullptr)
		es_texture_cancel(texture->mTexture);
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

bool TextureResource::unload()
{
	return es_texture_unload(mTexture);
}

void TextureResource::reload()
{
	es_texture_ask(mTexture);
}

size_t TextureResource::getTotalMemoryUsage(MemoryUsageType type)
{
	return es_textures_memory(TEXTURES.all, static_cast<uint8_t>(type));
}

void TextureResource::cleanupVRAM()
{
	es_textures_clean_up(TEXTURES.all);
}

void TextureResource::clearQueue()
{
	es_textures_clear_queue(TEXTURES.all);
}

int TextureResource::getQueueSize()
{
	return static_cast<int>(es_textures_queue_length(TEXTURES.all));
}

void TextureResource::pauseLoading(bool paused)
{
	es_textures_pause(TEXTURES.all, paused);
}

void TextureResource::showIn(const MaxSizeInfo& maxSize) const
{
	es_texture_show_in(mTexture, { maxSize.x(), maxSize.y(), maxSize.externalZoom() });
}
