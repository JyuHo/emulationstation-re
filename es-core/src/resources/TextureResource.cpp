#include "resources/TextureResource.h"

#include "utils/FileSystemUtil.h"
#include "resources/TextureData.h"
#include <cstring>
#include "Settings.h"
#include "PowerSaver.h"
#include "Log.h"
#include "renderers/Renderer.h"

// Per-texture accessors. A TextureResource either owns its TextureData (images
// that cannot be dynamically reloaded) or asks the shared manager for it; every
// accessor below follows that split before touching pixels or GPU state. This
// keeps lazy-loaded textures lazy even when a caller only queries their size.
void TextureResource::updateFromExternalPixels(unsigned char* dataRGBA, size_t width, size_t height)
{
	// This is only valid if we have a local texture data object
	if (mTextureData == nullptr)
		return;

	mTextureData->updateFromExternalRGBA(dataRGBA, width, height);
}

void TextureResource::initFromPixels(unsigned char* dataRGBA, size_t width, size_t height)
{
	// This is only valid if we have a local texture data object
	if (mTextureData == nullptr)
		return;

	mTextureData->releaseVRAM();

	// FCA optimisation, if streamed image size is already the same, don't free/reallocate memory (which is slow), just copy bytes
	if (mTextureData->getDataRGBA() != nullptr && getSize().x() == (int)width && getSize().y() == (int)height)
	{
		memcpy(mTextureData->getDataRGBA(), dataRGBA, width * height * 4);
		return;
	}

	mTextureData->releaseRAM();
	mTextureData->initFromRGBA(dataRGBA, width, height);
}

void TextureResource::initFromMemory(const char* data, size_t length)
{
	// This is only valid if we have a local texture data object
	if (mTextureData == nullptr)
		return;

	mTextureData->releaseVRAM();
	mTextureData->releaseRAM();
	mTextureData->initImageFromMemory((const unsigned char*)data, length);
}

bool TextureResource::isTiled() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	return data ? data->tiled() : false;
}

bool TextureResource::isScalable() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	return data ? data->isScalable() : false;
}

void TextureResource::prioritize() const
{
	if (mTextureData == nullptr)
		sTextureDataManager.get(this, TextureLoadMode::MOVETOTOPONLY);
}

void TextureResource::setRequired(bool value) const
{
	if (mTextureData != nullptr)
		return;

	auto data = sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	if (data != nullptr)
		data->setRequired(value);
}

bool TextureResource::bind()
{
	if (mTextureData != nullptr)
	{
		mTextureData->uploadAndBind();
		return true;
	}

	return sTextureDataManager.bind(this);
}

void TextureResource::cancelAsync(std::shared_ptr<TextureResource> texture)
{
	if (texture != nullptr)
		sTextureDataManager.cancelAsync(texture.get());
}

// For scalable source images in textures we want to set the resolution to rasterize at
void TextureResource::rasterizeAt(size_t width, size_t height)
{
	// The sizes are unsigned: a negative theme size is mirrored by Math::rasterSize() before the
	// conversion, where a direct cast of a negative float would be undefined.
	auto data = mTextureData ? mTextureData : sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	if (data != nullptr)
		data->rasterizeAt((float)width, (float)height);
}

bool TextureResource::isLoaded() const
{
	if (mTextureData != nullptr)
		return mTextureData->isLoaded();

	auto data = sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	if (data != nullptr)
		return data->isLoaded();

	return true;
}

size_t TextureResource::getTotalMemoryUsage(MemoryUsageType type)
{
	size_t total = 0;

	// Count up all textures that manage their own texture data
	for (auto tex : sNonDynamicTextureResources)
		total += tex->mTextureData->getMemoryUsage(type);

	// Now get the committed memory from the manager
	total += sTextureDataManager.getTotalMemoryUsage(type);

	return total;
}

size_t TextureResource::getMemoryUsage(MemoryUsageType type)
{
	auto data = mTextureData ? mTextureData : sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	return data != nullptr ? data->getMemoryUsage(type) : 0;
}

bool TextureResource::unload()
{
	// Release the texture's resources
	auto data = mTextureData ? mTextureData : sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	if (data != nullptr && data->isLoaded())
	{
		data->releaseVRAM();
		data->releaseRAM();

		return true;
	}

	return false;
}

void TextureResource::reload(TextureLoadMode mode)
{
	// For dynamically loaded textures the texture manager will load them on demand.
	// For manually loaded textures we have to reload them here
	if (mTextureData)
	{
		if (!mTextureData->isLoaded())
			mTextureData->load();
	}
	else
		sTextureDataManager.get(this, mode);
}

void TextureResource::clearQueue()
{
	sTextureDataManager.clearQueue();
}

int TextureResource::getQueueSize()
{
	return sTextureDataManager.getQueueSize();
}

const Vector2i TextureResource::getSize() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	return data && data->isLoaded() ? data->getSize() : Vector2i::Zero();   //	mSize;
}

const Vector2f TextureResource::getPhysicalSize() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager.get(this, TextureLoadMode::NOLOAD);
	return data && data->isLoaded() ? data->getPhysicalSize() : Vector2f::Zero();   // mPhysicalSize;
}

void TextureResource::cleanupVRAM()
{
	sTextureDataManager.cleanupVRAM();
}