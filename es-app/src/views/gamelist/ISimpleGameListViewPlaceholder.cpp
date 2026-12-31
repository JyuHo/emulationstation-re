// Placeholders of the simple game list view: the ".." folder that leads back to the parent, and the
// row shown when a folder has no entries. Both are owned by the view and freed on the next rebuild.
#include "views/gamelist/ISimpleGameListView.h"

#include "LocaleES.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "views/gamelist/GameListViewHosts.h"

#include <string>

FolderData* ISimpleGameListView::createParentFolderData()
{
	SystemData* system = mCursorStack.size() ? mCursorStack.top()->getSystem() : mRoot->getSystem();
	auto folder = new FolderData("..", system);
	folder->setMetadata(MetaDataId::Name, ". .");

	FileData* neighbor = nullptr;
	if (mCursorStack.size() > 1)
	{
		std::stack<FileData*> tempStack = mCursorStack;
		tempStack.pop();
		neighbor = tempStack.top();
	}

	const std::string neighborName = neighbor != nullptr ? neighbor->getName() : "";
	const GameListViewHosts::ParentFolderPlan plan = GameListViewHosts::parentFolderChoice(mCursorStack.size(), neighborName,
	    mRoot->getSystem()->getName());

	if (plan.choice.copiesMedia && neighbor != nullptr)
	{
		folder->setMetadata(MetaDataId::Image, neighbor->getMetadata(MetaDataId::Image));
		folder->setMetadata(MetaDataId::Thumbnail, neighbor->getMetadata(MetaDataId::Thumbnail));
		folder->setMetadata(MetaDataId::Marquee, neighbor->getMetadata(MetaDataId::Marquee));
	}

	auto backTo = GameListViewHosts::namedTemplate(_("Back to %s"), plan.destination);
	folder->setMetadata(MetaDataId::Desc, backTo);   // _("Parent folder")

	if (plan.choice.usesSystemLogo)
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
	FileData* placeholder = new FileData(PLACEHOLDER, GameListViewHosts::bracketed(_("No Entries Found")), mRoot->getSystem());

	if (mLastParentFolderData != nullptr)
		delete mLastParentFolderData;

	mLastParentFolderData = placeholder;

	return placeholder;
}
