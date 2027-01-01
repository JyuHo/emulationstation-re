// The item callbacks of the folder display host: the items of a folder, the hidden versions,
// the filter index and the walk to the cursor with its stack.
#include "FileDataFolderRustHost.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "GameVersions.h"
#include "SystemData.h"

#include <algorithm>
#include <stack>
#include <vector>

namespace FileDataFolderHost
{
	void folderItems(void*, void* folder, bool flat, void* viewSystem, void* out, EsFolderAddFile add)
	{
		FolderData* data = static_cast<FolderData*>(folder);
		if (data == nullptr)
			return;

		const std::vector<FileData*> items = flat ? data->getFlatGameList(false, static_cast<SystemData*>(viewSystem)) : data->getChildren();
		for (FileData* item : items)
			if (item != nullptr)
				add(out, item);
	}

	void folderHiddenVersions(void*, const void* const* items, size_t count, bool isCollection, uint8_t* hidden)
	{
		if (hidden == nullptr)
			return;
		if (count == 0 || items == nullptr)
			return;

		std::vector<FileData*> files;
		files.reserve(count);
		for (size_t i = 0; i < count; ++i)
		{
			FileData* file = static_cast<FileData*>(const_cast<void*>(items[i]));
			if (file == nullptr)
			{
				std::fill(hidden, hidden + count, static_cast<uint8_t>(0));
				return;
			}
			files.push_back(file);
		}

		const std::unordered_set<FileData*> versions = GameVersions::hiddenVersions(files, isCollection);
		for (size_t i = 0; i < count; ++i)
		{
			FileData* source = files[i]->getSourceFileData();
			hidden[i] = source != nullptr && versions.count(source) > 0 ? 1 : 0;
		}
	}

	void* systemIndex(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr ? data->getIndex(false) : nullptr;
	}

	bool indexIsFiltered(void*, void* index)
	{
		FileFilterIndex* data = static_cast<FileFilterIndex*>(index);
		return data != nullptr && data->isFiltered();
	}

	int32_t indexScore(void*, void* index, void* file)
	{
		FileFilterIndex* data = static_cast<FileFilterIndex*>(index);
		FileData* game = static_cast<FileData*>(file);
		return data != nullptr && game != nullptr ? data->showFile(game) : 0;
	}

	bool indexHasRelevancy(void*, void* index)
	{
		FileFilterIndex* data = static_cast<FileFilterIndex*>(index);
		return data != nullptr && data->hasRelevency();
	}

	void folderDisplayedChildren(void*, void* folder, void* out, EsFolderAddFile add)
	{
		FolderData* data = static_cast<FolderData*>(folder);
		if (data == nullptr)
			return;

		for (FileData* item : data->getChildrenListToDisplay())
			if (item != nullptr)
				add(out, item);
	}

	void cursorStackPush(void* context, void* folder)
	{
		auto* stack = static_cast<std::stack<FileData*>*>(context);
		if (stack != nullptr)
			stack->push(static_cast<FileData*>(folder));
	}

	void cursorStackPop(void* context)
	{
		auto* stack = static_cast<std::stack<FileData*>*>(context);
		if (stack != nullptr && !stack->empty())
			stack->pop();
	}

	bool cursorStackEmpty(void* context)
	{
		const auto* stack = static_cast<const std::stack<FileData*>*>(context);
		return stack == nullptr || stack->empty();
	}
}   // namespace FileDataFolderHost
