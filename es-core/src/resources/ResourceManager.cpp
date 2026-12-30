#include "ResourceManager.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust_resource_manager.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <cerrno>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void deleteArray(unsigned char* p)
	{
		delete[] p;
	}

	void give(const std::string& value, void* out, EsAppend append) noexcept
	{
		if (!value.empty())
		{
			const EsText piece = view(value);
			append(out, piece.data, piece.length);
		}
	}

	void addItem(const std::string& value, void* out, EsAppend add) noexcept
	{
		const EsText piece = view(value);
		add(out, piece.data, piece.length);
	}

	void themeSet(void*, void* out, EsAppend append) noexcept
	{
		give(Settings::getInstance()->getString("ThemeSet"), out, append);
	}

	void userThemesPath(void*, void* out, EsAppend append) noexcept
	{
		give(Paths::getUserThemesPath(), out, append);
	}

	void themesPath(void*, void* out, EsAppend append) noexcept
	{
		give(Paths::getThemesPath(), out, append);
	}

	void dataPath(void*, void* out, EsAppend append) noexcept
	{
		give(Paths::getDataPath(), out, append);
	}

	void emulationStationPath(void*, void* out, EsAppend append) noexcept
	{
		give(Paths::getEmulationStationPath(), out, append);
	}

	void exePath(void*, void* out, EsAppend append) noexcept
	{
		give(Paths::getExePath(), out, append);
	}

	void systemDataPaths(void*, void* out, EsAppend add) noexcept
	{
		for (const std::string& folder : Paths::getSystemDataPaths())
			addItem(folder, out, add);
	}

	void cwdPath(void*, void* out, EsAppend append) noexcept
	{
		give(Utils::FileSystem::getCWDPath(), out, append);
	}

	bool isDirectory(void*, EsText path) noexcept
	{
		return Utils::FileSystem::isDirectory(text(path));
	}

	bool exists(void*, EsText path) noexcept
	{
		return Utils::FileSystem::exists(text(path));
	}

	void canonicalPath(void*, EsText path, void* out, EsAppend append) noexcept
	{
		give(Utils::FileSystem::getCanonicalPath(text(path)), out, append);
	}

	bool readFile(void*, EsText pathText, void* out, EsAppend append, void* error, EsAppend appendError) noexcept
	{
		const std::string path = text(pathText);
		std::ifstream stream(WINSTRINGW(path), std::ios::binary | std::ios::ate);
		if (!stream || !stream.is_open())
		{
			const std::string reason = std::strerror(errno);
			give(reason, error, appendError);
			return false;
		}

		stream.seekg(0, stream.end);
		const size_t size = static_cast<size_t>(stream.tellg());
		stream.seekg(0, stream.beg);

		std::unique_ptr<unsigned char[]> data(new unsigned char[size]);
		stream.read(reinterpret_cast<char*>(data.get()), static_cast<std::streamsize>(size));
		stream.close();

		if (size != 0)
			append(out, data.get(), size);
		return true;
	}

	void log(void*, EsResourceLevel level, EsText message) noexcept
	{
		if (level == EsResourceLevel::Error)
			LOG(LogError) << text(message);
		else
			LOG(LogDebug) << text(message);
	}

	const EsResourceHost HOST = { nullptr,
		themeSet,
		userThemesPath,
		themesPath,
		dataPath,
		emulationStationPath,
		exePath,
		systemDataPaths,
		cwdPath,
		isDirectory,
		exists,
		canonicalPath,
		readFile,
		log };
}   // namespace

std::shared_ptr<ResourceManager> ResourceManager::sInstance = nullptr;

ResourceManager::ResourceManager()
    : mState(es_resource_manager_new())
{
}

ResourceManager::~ResourceManager()
{
	es_resource_manager_free(mState);
}

std::shared_ptr<ResourceManager>& ResourceManager::getInstance()
{
	if (!sInstance)
		sInstance = std::shared_ptr<ResourceManager>(new ResourceManager());

	return sInstance;
}

std::vector<std::string> ResourceManager::getResourcePaths() const
{
	std::vector<std::string> paths;
	es_resource_manager_paths(mState, &HOST, &paths, Utils::RustText::addItem);
	return paths;
}

std::string ResourceManager::getResourcePath(const std::string& path) const
{
	std::string result;
	es_resource_manager_path(mState, &HOST, view(path), &result, Utils::RustText::append);
	return result;
}

const ResourceData ResourceManager::getFileData(const std::string& path) const
{
	std::string content;
	if (!es_resource_manager_file_data(mState, &HOST, view(path), &content, Utils::RustText::append))
	{
		ResourceData empty = { NULL, 0 };
		return empty;
	}

	const size_t length = content.size();
	std::shared_ptr<unsigned char> data(new unsigned char[length], deleteArray);
	if (length != 0)
		std::memcpy(data.get(), content.data(), length);

	ResourceData ret = { data, length };
	return ret;
}

bool ResourceManager::fileExists(const std::string& path) const
{
	return es_resource_manager_file_exists(mState, &HOST, view(path));
}

void ResourceManager::unloadAll()
{
	TextureResource::unloadAll();
	Font::unloadAll();
}

void ResourceManager::reloadAll()
{
	TextureResource::reloadAll();
	Font::reloadAll();
}
