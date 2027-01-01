// The object callbacks of the folder display host: the links, the kinds, the texts and the unique
// game of the FileData and FolderData objects.
#include "FileDataFolderRustHost.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "SystemData.h"

namespace FileDataFolderHost
{
	void* folderSystem(void*, void* folder)
	{
		FolderData* data = static_cast<FolderData*>(folder);
		return data != nullptr ? data->getSystem() : nullptr;
	}

	void* fileSource(void*, void* file)
	{
		FileData* data = static_cast<FileData*>(file);
		return data != nullptr ? data->getSourceFileData() : nullptr;
	}

	void* systemToView(void*, void* system)
	{
		CollectionSystemManager* manager = CollectionSystemManager::get();
		SystemData* data = static_cast<SystemData*>(system);
		return manager != nullptr && data != nullptr ? manager->getSystemToView(data) : data;
	}

	bool fileIsGame(void*, void* file)
	{
		FileData* data = static_cast<FileData*>(file);
		return data != nullptr && data->getType() == GAME;
	}

	bool fileIsFolder(void*, void* file)
	{
		FileData* data = static_cast<FileData*>(file);
		return data != nullptr && data->getType() == FOLDER;
	}

	bool folderIsVirtualStorage(void*, void* folder)
	{
		FolderData* data = static_cast<FolderData*>(folder);
		return data != nullptr && data->isVirtualStorage();
	}

	bool fileHidden(void*, void* file)
	{
		FileData* data = static_cast<FileData*>(file);
		return data != nullptr && data->getHidden();
	}

	bool fileKidGame(void*, void* file)
	{
		FileData* data = static_cast<FileData*>(file);
		return data != nullptr && data->getKidGame();
	}

	size_t folderChildCount(void*, void* folder)
	{
		FolderData* data = static_cast<FolderData*>(folder);
		return data != nullptr ? data->getChildCount() : 0;
	}

	void fileFileName(void*, void* file, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		if (data != nullptr)
			appendText(data->getFileName(), out, append);
	}

	void* folderUniqueGame(void*, void* folder)
	{
		FolderData* data = static_cast<FolderData*>(folder);
		return data != nullptr ? data->findUniqueGameForFolder() : nullptr;
	}

	void systemName(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = static_cast<SystemData*>(system);
		if (data != nullptr)
			appendText(data->getName(), out, append);
	}

	void systemFolderViewMode(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = static_cast<SystemData*>(system);
		if (data != nullptr)
			appendText(data->getFolderViewMode(), out, append);
	}

	bool systemIsGameSystem(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isGameSystem();
	}

	bool systemIsCollection(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isCollection();
	}

	bool systemIsGroupChild(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isGroupChildSystem();
	}
}   // namespace FileDataFolderHost
