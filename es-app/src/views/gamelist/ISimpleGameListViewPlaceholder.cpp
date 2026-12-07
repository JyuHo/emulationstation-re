// Placeholders of the simple game list view: the ".." folder that leads back to the parent, and the
// row shown when a folder has no entries. Both are owned by the view and freed on the next rebuild.
#include "views/gamelist/ISimpleGameListView.h"

#include "LocaleES.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <string>

FolderData* ISimpleGameListView::createParentFolderData()
{
	SystemData* system = mCursorStack.size() ? mCursorStack.top()->getSystem() : mRoot->getSystem();
	auto folder = new FolderData("..", system);
	folder->setMetadata(MetaDataId::Name, ". .");

	std::string dest = mRoot->getSystem()->getName();

	if (mCursorStack.size() > 1)
	{
		std::stack<FileData*> tempStack = mCursorStack;
		tempStack.pop();

		FileData* top = tempStack.top();

		dest = top->getName();
		folder->setMetadata(MetaDataId::Image, top->getMetadata(MetaDataId::Image));
		folder->setMetadata(MetaDataId::Thumbnail, top->getMetadata(MetaDataId::Thumbnail));
		folder->setMetadata(MetaDataId::Marquee, top->getMetadata(MetaDataId::Marquee));
	}

	auto backTo = Utils::String::format(_("Back to %s").c_str(), dest.c_str());
	folder->setMetadata(MetaDataId::Desc, backTo);   // _("Parent folder")

	if (mCursorStack.size() <= 1)
	{
		auto logo = mRoot->getSystem()->getProperty("logo");
		if (Utils::FileSystem::exists(logo.toString()))
		{
			folder->setMetadata(MetaDataId::Image, logo.toString());
			folder->setMetadata(MetaDataId::Marquee, logo.toString());
		}
	}

	if (mLastParentFolderData != nullptr)
		delete mLastParentFolderData;

	mLastParentFolderData = folder;

	return folder;
}

FileData* ISimpleGameListView::createNoEntriesPlaceholder()
{
	// empty grid - add a placeholder
	FileData* placeholder = new FileData(PLACEHOLDER, "<" + _("No Entries Found") + ">", mRoot->getSystem());

	if (mLastParentFolderData != nullptr)
		delete mLastParentFolderData;

	mLastParentFolderData = placeholder;

	return placeholder;
}
