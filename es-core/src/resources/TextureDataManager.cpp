#include "resources/TextureDataManager.h"

#include "resources/TextureData.h"
#include "resources/TextureResource.h"
#include "Settings.h"
#include "Log.h"
#include "utils/Platform.h"
#include "es_rust.h"
#include <vector>
#include <SDL3/SDL.h>

TextureDataManager::TextureDataManager()
{
	mLoader = new TextureLoader(this);
}

TextureDataManager::~TextureDataManager()
{
	delete mLoader;
}

std::shared_ptr<TextureData> TextureDataManager::add(const TextureResource* key, bool tiled, bool linear)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	// Find the entry in the list
	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
	{
		// Remove the list entry
		mTextures.erase((*it).second);
		// And the lookup
		mTextureLookup.erase(it);
	}

	std::shared_ptr<TextureData> data = std::make_shared<TextureData>(tiled, linear);
	mTextures.push_front(data);
	mTextureLookup[key] = mTextures.cbegin();

	return data;
}

void TextureDataManager::remove(const TextureResource* key)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	// Find the entry in the list
	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
	{
		// Remove the list entry
		mTextures.erase((*it).second);
		// And the lookup
		mTextureLookup.erase(it);
	}
}

void TextureDataManager::cancelAsync(const TextureResource* key)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
		mLoader->remove(*(*it).second);
}

std::shared_ptr<TextureData> TextureDataManager::get(const TextureResource* key, TextureLoadMode enableLoading)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	// If it's in the cache then we want to remove it from it's current location and
	// move it to the top
	std::shared_ptr<TextureData> tex;
	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
	{
		tex = *(*it).second;

		if (enableLoading == TextureLoadMode::NOLOAD)
			return tex;

		if (mTextures.cbegin() != (*it).second)
		{
			// Remove the list entry
			mTextures.erase((*it).second);
			// Put it at the top
			mTextures.push_front(tex);
			// Store it back in the lookup
			mTextureLookup[key] = mTextures.cbegin();
		}

		// Make sure it's loaded or queued for loading
		if (enableLoading != TextureLoadMode::MOVETOTOPONLY && !tex->isLoaded())
		{
			// lock.unlock();
			load(tex);
		}
	}

	return tex;
}

bool TextureDataManager::bind(const TextureResource* key)
{
	std::shared_ptr<TextureData> tex = get(key);
	bool bound = false;
	if (tex != nullptr)
		bound = tex->uploadAndBind();
	if (!bound)
		getBlankTexture()->uploadAndBind();
	return bound;
}

size_t TextureDataManager::getTotalMemoryUsage(MemoryUsageType type)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	size_t total = 0;

	for (const auto& tex : mTextures)
		total += tex->getMemoryUsage(type);

	return total;
}

void TextureDataManager::release(MemoryUsageType type, size_t limit)
{
	// From the last one that was used
	const std::vector<std::shared_ptr<TextureData>> textures(mTextures.cbegin(), mTextures.cend());
	std::vector<size_t> sizes;
	for (const auto& tex : textures)
		sizes.push_back(tex->isReloadable() && !tex->isRequired() && tex->isLoaded() ? tex->getMemoryUsage(type) : 0);

	std::vector<size_t> released;
	es_textures_to_release({ sizes.data(), sizes.size() }, TextureResource::getTotalMemoryUsage(type), limit, &released, [](void* out, size_t index)
	    { static_cast<std::vector<size_t>*>(out)->push_back(index); });

	for (size_t index : released)
	{
		const auto& tex = textures.at(index);
		LOG(LogDebug) << "Cleanup memory\tReleased : " << tex->getPath() << ", " << tex->getSize().x() << "x" << tex->getSize().y();

		if (type != MemoryUsageType::RAM)
			tex->releaseVRAM();

		tex->releaseRAM();
	}
}

void TextureDataManager::cleanupVRAM()
{
	const auto now = std::chrono::steady_clock::now();
	if (now - mLastCleanup < std::chrono::milliseconds(500))
		return;

	mLastCleanup = now;

	std::unique_lock<std::recursive_mutex> lock(mMutex);

	release(MemoryUsageType::Allocated, (size_t)Settings::getInstance()->getInt("MaxVRAM") * 1024 * 1024);

	// On x86 platforms, perform cleanup on textures stored in RAM, limit to 250Mb
	if (sizeof(void*) == 4)
		release(MemoryUsageType::RAM, (size_t)250 * 1024 * 1024);
}

void TextureDataManager::load(const std::shared_ptr<TextureData>& tex, bool block)
{
	// See if it's already loaded
	if (tex->isLoaded() && !tex->isMaxSizeValid() && tex->getMemoryUsage(MemoryUsageType::Allocated) > 0)
	{
		tex->releaseVRAM();
		tex->releaseRAM();

		block = true;   // Reload instantly or other instances will fade again
	}

	mLoader->remove(tex);

	if (!block)
		mLoader->load(tex);
	else
		tex->load();
}

void TextureDataManager::clearQueue()
{
	mBlank = nullptr;

	if (mLoader != nullptr)
		mLoader->clearQueue();
}

int TextureDataManager::getQueueSize()
{
	return mLoader ? mLoader->getQueueSize() : 0;
}

std::shared_ptr<TextureData> TextureDataManager::getBlankTexture()
{
	if (mBlank == nullptr)
	{
		mBlank = std::make_shared<TextureData>(false, false);

		int size = 8;
		unsigned char* data = new unsigned char[size * size * 4];
		for (int i = 0; i < size * size; ++i)
		{
			data[i * 4] = 0;
			data[i * 4 + 1] = 0;
			data[i * 4 + 2] = 0;
			data[i * 4 + 3] = 0;
		}

		mBlank->initFromRGBA(data, size, size);
	}

	return mBlank;
}
