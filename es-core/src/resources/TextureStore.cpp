// All the pictures: those that components share, and what they do together. For one of them, see TextureResource.cpp.

#include "resources/TextureResource.h"

#include "Settings.h"
#include "resources/TextureHost.h"
#include "es_rust_core_socle.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::view;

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
}   // namespace

std::shared_ptr<TextureResource> TextureResource::get(const std::string& path, bool tile, bool linear, bool forceLoad, bool dynamic, bool asReloadable, const MaxSizeInfo* maxSize, const std::string& shareId)
{
	const std::string file = Utils::FileSystem::getCanonicalPath(path);
	const bool asyncImages = forceLoad ? false : Settings::getInstance()->getBool("AsyncImages");
	const EsCoreTextureOptions options = es_core_texture_options(dynamic, view(file), forceLoad, asyncImages);
	const EsPictureLimit limit = maxSize != nullptr ? EsPictureLimit{ maxSize->x(), maxSize->y(), maxSize->externalZoom() } : EsPictureLimit{};
	return std::make_shared<TextureResource>(es_texture_share(TEXTURES.all, view(file), view(shareId), { tile, linear, options.isKept, options.isReadLater }, maxSize != nullptr ? &limit : nullptr, asReloadable));
}

const EsTextures* TextureResource::all()
{
	return TEXTURES.all;
}

void TextureResource::unloadAll()
{
	es_textures_unload_all(TEXTURES.all);
}

void TextureResource::reloadAll()
{
	es_textures_reload_all(TEXTURES.all);
}

void TextureResource::keepOnce() const
{
	es_textures_keep_once(TEXTURES.all, mTexture);
}

void TextureResource::cleanupTextureResourceCache()
{
	es_textures_forget_closed(TEXTURES.all);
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
