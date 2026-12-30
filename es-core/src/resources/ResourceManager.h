#pragma once
#ifndef ES_CORE_RESOURCES_RESOURCE_MANAGER_H
#define ES_CORE_RESOURCES_RESOURCE_MANAGER_H

#include <list>
#include <memory>
#include <string>
#include <vector>

//The ResourceManager exists to...
//Allow loading resources embedded into the executable like an actual file.
//Allow embedded resources to be optionally remapped to actual files for further customization.

struct ResourceData
{
	const std::shared_ptr<unsigned char> ptr;
	const size_t length;
};

class ResourceManager;
struct EsResourceManager;

class ResourceManager
{
public:
	static std::shared_ptr<ResourceManager>& getInstance();

	// The pictures and the fonts, when the renderer closes and opens again
	static void unloadAll();
	static void reloadAll();

	~ResourceManager();

	std::string getResourcePath(const std::string& path) const;
	std::vector<std::string> getResourcePaths() const;

	const ResourceData getFileData(const std::string& path) const;
	bool fileExists(const std::string& path) const;

private:
	ResourceManager();

	static std::shared_ptr<ResourceManager> sInstance;

	EsResourceManager* mState;
};

#endif // ES_CORE_RESOURCES_RESOURCE_MANAGER_H
