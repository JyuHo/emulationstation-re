// Navigation of the simple game list view: leaving a folder, the back action, the cursor stack and
// the repopulation after a file changed. The same list is shown for a group system and a regular
// system, so the parent group is used when a folder has no direct parent.
#include "views/gamelist/ISimpleGameListView.h"

#include "CollectionSystemManager.h"
#include "Sound.h"
#include "views/ViewController.h"

#include <string>

void ISimpleGameListView::onFileChanged(FileData* /*file*/, FileChangeType /*change*/)
{
	// we could be tricky here to be efficient;
	// but this shouldn't happen very often so we'll just always repopulate
	FileData* cursor = getCursor();
	if (!cursor->isPlaceHolder())
	{
		populateList(cursor->getParent()->getChildrenListToDisplay());
		setCursor(cursor);
	}
	else
	{
		while (mCursorStack.size())
			mCursorStack.pop();

		populateList(mRoot->getChildrenListToDisplay());
		setCursor(cursor);
	}
}

void ISimpleGameListView::moveToFolder(FolderData* folder)
{
	if (folder == nullptr || folder->getChildren().size() == 0)
		return;

	mCursorStack.push(folder);
	populateList(folder->getChildrenListToDisplay());

	FileData* cursor = getCursor();
	if (cursor != nullptr)
		setCursor(cursor);
}

FolderData* ISimpleGameListView::getCurrentFolder()
{
	if (mCursorStack.size())
	{
		auto top = mCursorStack.top();
		if (top->getType() == FOLDER)
			return (FolderData*)top;
	}

	return nullptr;
}

// The cursor stack holds the folders that were entered. Leaving one pops the stack and shows the
// parent folder list again; the playlists and collections have no parent system entry, so the
// parent group system is used to fill the gap, and the theme's "back" sound confirms the move.
void ISimpleGameListView::goBack()
{
	if (mCursorStack.size())
	{
		auto top = mCursorStack.top();
		mCursorStack.pop();

		FolderData* folder = top->getParent();
		if (folder == nullptr && getCursor()->getSystem()->getParentGroupSystem() != nullptr)
			folder = getCursor()->getSystem()->getParentGroupSystem()->getRootFolder();

		if (folder != nullptr)
		{
			populateList(folder->getChildrenListToDisplay());
			setCursor(top);
			Sound::getFromTheme(getTheme(), getName(), "back")->play();
		}
	}
	else if (mPopupSelfReference)
	{
		ViewController::get()->setActiveView(mPopupParentView);
		mPopupParentView->updateHelpPrompts();
		closePopupContext();
	}
	else
	{
		onFocusLost();
		SystemData* systemToView = getCursor()->getSystem();

		if (systemToView->isGroupChildSystem())
			systemToView = systemToView->getParentGroupSystem();
		else if (systemToView->isCollection())
			systemToView = CollectionSystemManager::get()->getSystemToView(systemToView);

		ViewController::get()->goToSystemView(systemToView);
	}
}

void ISimpleGameListView::repopulate()
{
	FolderData* folder = mRoot;

	if (mCursorStack.size())
	{
		auto top = mCursorStack.top();
		if (top->getType() == FOLDER)
			folder = (FolderData*)top;
	}

	populateList(folder->getChildrenListToDisplay());
}
