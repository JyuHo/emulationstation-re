// The index of the filters of a system.
//
// It has the values of all the games of the system, also those of its folders. It is made when a
// menu, a view or a saved filter needs it, then follows the games that are added and removed.
#include "SystemData.h"

#include "FileData.h"
#include "FileFilterIndex.h"

FileFilterIndex* SystemData::getIndex(bool createIndex)
{
	if (mFilterIndex == nullptr && createIndex)
	{
		mFilterIndex = new FileFilterIndex();
		indexAllGameFilters(mRootFolder);
		mFilterIndex->setUIModeFilters();
	}

	return mFilterIndex;
}

void SystemData::deleteIndex()
{
	if (mFilterIndex != nullptr)
	{
		delete mFilterIndex;
		mFilterIndex = nullptr;
	}
}

// Folders are not games: only what is in them goes in the index
void SystemData::indexAllGameFilters(const FolderData* folder)
{
	for (FileData* child : folder->getChildren())
	{
		if (child->getType() == GAME)
			mFilterIndex->addToIndex(child);
		else if (child->getType() == FOLDER)
			indexAllGameFilters(static_cast<FolderData*>(child));
	}
}
