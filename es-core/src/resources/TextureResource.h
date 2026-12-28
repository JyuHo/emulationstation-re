#pragma once
#ifndef ES_CORE_RESOURCES_TEXTURE_RESOURCE_H
#define ES_CORE_RESOURCES_TEXTURE_RESOURCE_H

#include "ImageIO.h"
#include "math/Vector2i.h"
#include "math/Vector2f.h"

#include <memory>
#include <string>

struct EsTexture;
struct EsTextures;

enum class MemoryUsageType
{
	Allocated,
	VRAM,
	RAM,
	Estimated
};

// A picture that components show (es-utils/src/texture_store): threads read it when it is shown, and it leaves the
// memory when there are too many.
class TextureResource
{
  public:
	explicit TextureResource(EsTexture* texture);
	~TextureResource();
	TextureResource(const TextureResource&) = delete;
	TextureResource& operator=(const TextureResource&) = delete;

	// Components that show the same picture share it in Rust, unless their shareId is different. dynamic: it can leave the
	// memory. asReloadable: the next components find it
	static std::shared_ptr<TextureResource> get(const std::string& path, bool tile = false, bool linear = false, bool forceLoad = false, bool dynamic = true, bool asReloadable = true, const MaxSizeInfo* maxSize = nullptr, const std::string& shareId = "");
	static void cleanupTextureResourceCache();

	// For the components that are written in Rust
	static const EsTextures* all();
	static std::shared_ptr<TextureResource> of(EsTexture* texture);   // that they gave. null: null
	static const EsTexture* handle(const std::shared_ptr<TextureResource>& texture)
	{
		return texture != nullptr ? texture->mTexture : nullptr;
	}

	// The pixels of a video, valid until the next ones
	void updateFromExternalPixels(unsigned char* dataRGBA, size_t width, size_t height);
	void initFromMemory(const char* data, size_t length);

	// The size it is shown in. It is read again if it is too small
	void rasterizeAt(size_t width, size_t height);

	// The size it is kept in, then the one in its file. 0 until it is read
	const Vector2i getSize() const;
	const Vector2f getPhysicalSize() const;

	bool isLoaded() const;
	bool isTiled() const;
	bool isScalable() const;
	void setRequired(bool value) const;   // it does not leave the memory

	bool bind();

	// When the renderer closes and opens again. keepOnce: this one stays there the next time
	static void unloadAll();
	static void reloadAll();
	void keepOnce() const;
	void reload() const;   // it is shown soon: it is read if it is not in memory

	static size_t getTotalMemoryUsage(MemoryUsageType type = MemoryUsageType::Allocated);   // in bytes
	static void cleanupVRAM();
	static void clearQueue();
	static int getQueueSize();
	static void pauseLoading(bool paused);

  private:
	EsTexture* mTexture;
};

#endif // ES_CORE_RESOURCES_TEXTURE_RESOURCE_H
