#include "resources/TextureResource.h"

#include "utils/FileSystemUtil.h"

// Components that show the same picture share it. The map keeps weak references, so an unused picture disappears.
std::map<TextureResource::TextureKeyType, std::weak_ptr<TextureResource>> TextureResource::sTextureMap;

void TextureResource::cleanupTextureResourceCache()
{
	std::erase_if(sTextureMap, [](const auto& item)
	    { return item.second.expired(); });
}

std::shared_ptr<TextureResource> TextureResource::get(const std::string& path, bool tile, bool linear, bool forceLoad, bool dynamic, bool asReloadable, const MaxSizeInfo* maxSize, const std::string& shareId)
{
	const auto& resources = ResourceManager::getInstance();

	const std::string canonicalPath = Utils::FileSystem::getCanonicalPath(path);
	if (canonicalPath.empty())
	{
		auto texture = std::make_shared<TextureResource>("", tile, linear, false, false);
		resources->addReloadable(texture);   // make sure we get properly deinitialized even though we do nothing on reinitialization
		return texture;
	}

	const TextureKeyType key(canonicalPath, tile, linear, shareId);
	const auto found = sTextureMap.find(key);
	if (found != sTextureMap.cend())
	{
		if (auto texture = found->second.lock())
		{
			if (maxSize != nullptr)
				texture->showIn(*maxSize);

			return texture;
		}

		if (!asReloadable)
			sTextureMap.erase(found);
	}

	// The files of ES do not leave the memory
	const bool canLeave = dynamic && canonicalPath[0] != ':';
	auto texture = std::make_shared<TextureResource>(canonicalPath, tile, linear, canLeave, !forceLoad, maxSize);
	if (asReloadable)
	{
		sTextureMap[key] = texture;
		resources->addReloadable(texture);
	}

	return texture;
}
