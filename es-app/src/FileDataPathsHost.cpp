// The host that gives FileData to the path and breadcrumb rules of Rust.
//
// FileData.cpp keeps the objects and their caches; Rust decides what a path, a breadcrumb, a
// configuration name, a display name and a name are.
#include "FileData.h"
#include "es_rust_file_paths.h"
#include "CollectionSystemManager.h"
#include "MameNames.h"
#include "utils/RustText.h"

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void* filePathParent(void*, void* file)
	{
		return static_cast<FileData*>(file)->getParent();
	}

	void* filePathSystem(void*, void* file)
	{
		return static_cast<FileData*>(file)->getSystem();
	}

	void* filePathSourceSystem(void*, void* file)
	{
		FileData* source = static_cast<FileData*>(file)->getSourceFileData();
		return source != nullptr ? source->getSystem() : nullptr;
	}

	void* filePathRootFolder(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr ? data->getRootFolder() : nullptr;
	}

	void* filePathParentGroup(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr ? data->getParentGroupSystem() : nullptr;
	}

	void filePathName(void*, void* file, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		if (data != nullptr)
			appendText(data->getName(), out, append);
	}

	void filePathPath(void*, void* file, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		if (data != nullptr)
			appendText(data->getPath(), out, append);
	}

	void filePathOwnPath(void*, void* file, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		if (data != nullptr)
			es_tree_path(data->getNode(), out, append);
	}

	void filePathStartPath(void*, void* file, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		SystemEnvironmentData* environment = data != nullptr ? data->getSystemEnvData() : nullptr;
		if (environment != nullptr)
			appendText(environment->mStartPath, out, append);
	}

	void filePathSystemName(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = static_cast<SystemData*>(system);
		if (data != nullptr)
			appendText(data->getName(), out, append);
	}

	void filePathCollectionBundleName(void*, void* out, EsAppend append)
	{
		CollectionSystemManager* manager = CollectionSystemManager::get();
		SystemData* bundle = manager != nullptr ? manager->getCustomCollectionsBundle() : nullptr;
		if (bundle != nullptr)
			appendText(bundle->getName(), out, append);
	}

	void filePathMetadataName(void*, void* file, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		if (data != nullptr)
			appendText(data->getMetadata().getName(), out, append);
	}

	void filePathDisplayName(void*, void* file, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		if (data != nullptr)
			appendText(data->getDisplayName(), out, append);
	}

	void filePathMameRealName(void*, EsText stem, void* out, EsAppend append)
	{
		const std::string name = Utils::RustText::text(stem);
		MameNames* mame = MameNames::getInstance();
		appendText(mame != nullptr ? mame->getRealName(name) : name, out, append);
	}

	bool filePathIsGame(void*, void* file)
	{
		FileData* data = static_cast<FileData*>(file);
		return data != nullptr && data->getType() == GAME;
	}

	bool filePathIsCollection(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isCollection();
	}

	bool filePathIsGroupChild(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isGroupChildSystem();
	}

	bool filePathIsArcadeOrNeoGeo(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && (data->hasPlatformId(PlatformIds::ARCADE) || data->hasPlatformId(PlatformIds::NEOGEO));
	}

	bool filePathShowFilenames(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->getShowFilenames();
	}
}   // namespace

namespace FileDataPaths
{
	// Fields in the order of EsFilePathsHost.
	const EsFilePathsHost& filePathsHost()
	{
		static const EsFilePathsHost host = {
			nullptr,
			filePathParent,
			filePathSystem,
			filePathSourceSystem,
			filePathRootFolder,
			filePathParentGroup,
			filePathName,
			filePathPath,
			filePathOwnPath,
			filePathStartPath,
			filePathSystemName,
			filePathCollectionBundleName,
			filePathMetadataName,
			filePathDisplayName,
			filePathMameRealName,
			filePathIsGame,
			filePathIsCollection,
			filePathIsGroupChild,
			filePathIsArcadeOrNeoGeo,
			filePathShowFilenames,
		};
		return host;
	}
}   // namespace FileDataPaths
