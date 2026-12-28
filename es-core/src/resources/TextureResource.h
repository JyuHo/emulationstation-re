#pragma once
#ifndef ES_CORE_RESOURCES_TEXTURE_RESOURCE_H
#define ES_CORE_RESOURCES_TEXTURE_RESOURCE_H

#include "ImageIO.h"
#include "math/Vector2i.h"
#include "math/Vector2f.h"
#include "resources/ResourceManager.h"

#include <map>
#include <memory>
#include <string>
#include <tuple>

struct EsTexture;

enum class MemoryUsageType
{
	Allocated,
	VRAM,
	RAM,
	Estimated
};

// A picture that components show (es-utils/src/texture_store): threads read it when it is shown, and it leaves the
// memory when there are too many. Created again after the renderer.
class TextureResource : public IReloadable
{
  public:
	// dynamic: it can leave the memory. allowAsync: it can be read later, by a thread
	TextureResource(const std::string& path, bool tile, bool linear, bool dynamic, bool allowAsync, const MaxSizeInfo* maxSize = nullptr);
	~TextureResource();
	TextureResource(const TextureResource&) = delete;
	TextureResource& operator=(const TextureResource&) = delete;

	// Components that show the same picture share it, unless their shareId is different
	static std::shared_ptr<TextureResource> get(const std::string& path, bool tile = false, bool linear = false, bool forceLoad = false, bool dynamic = true, bool asReloadable = true, const MaxSizeInfo* maxSize = nullptr, const std::string& shareId = "");
	static void cleanupTextureResourceCache();

	static void cancelAsync(const std::shared_ptr<TextureResource>& texture);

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

	bool unload() override;
	void reload() override;

	static size_t getTotalMemoryUsage(MemoryUsageType type = MemoryUsageType::Allocated);   // in bytes
	static void cleanupVRAM();
	static void clearQueue();
	static int getQueueSize();
	static void pauseLoading(bool paused);

  private:
	void showIn(const MaxSizeInfo& maxSize) const;

	EsTexture* mTexture;

	typedef std::tuple<std::string, bool, bool, std::string> TextureKeyType;
	static std::map<TextureKeyType, std::weak_ptr<TextureResource>> sTextureMap;
};

#endif // ES_CORE_RESOURCES_TEXTURE_RESOURCE_H
