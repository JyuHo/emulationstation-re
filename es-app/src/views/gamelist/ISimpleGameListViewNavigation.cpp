// Navigation of the simple game list view: leaving a folder, the back action, the cursor stack and
// the repopulation after a file changed. The same list is shown for a group system and a regular
// system, so the parent group is used when a folder has no direct parent.
#include "views/gamelist/ISimpleGameListView.h"

#include "CollectionSystemManager.h"
#include "Sound.h"
#include "views/ViewController.h"
#include "es_rust_ui_final_views.h"

#include <string>

void ISimpleGameListView::onFileChanged(FileData* /*file*/, FileChangeType /*change*/)
{
	// we could be tricky here to be efficient;
	// but this shouldn't happen very often so we'll just always repopulate
	FileData* cursor = getCursor();
	switch (es_final_changed_list(cursor->isPlaceHolder()))
	{
	case EsFinalChangedList::Parent:
		populateList(cursor->getParent()->getChildrenListToDisplay());
		setCursor(cursor);
		break;
	case EsFinalChangedList::RootAndClearStack:
		while (mCursorStack.size())
			mCursorStack.pop();

		populateList(mRoot->getChildrenListToDisplay());
		setCursor(cursor);
		break;
	}
}

void ISimpleGameListView::moveToFolder(FolderData* folder)
{
	if (!es_final_can_enter_folder(folder != nullptr, folder != nullptr ? folder->getChildCount() : 0))
		return;

	mCursorStack.push(folder);
	populateList(folder->getChildrenListToDisplay());

	FileData* cursor = getCursor();
	if (cursor != nullptr)
		setCursor(cursor);
}

// The cursor stack holds the folders that were entered. Leaving one pops the stack and shows the
// parent folder list again; the playlists and collections have no parent system entry, so the
// parent group system is used to fill the gap, and the theme's "back" sound confirms the move.
void ISimpleGameListView::goBack()
{
	switch (es_final_back_action(mCursorStack.size(), mPopup.list != nullptr))
	{
	case EsFinalBackAction::PopStack:
	{
		auto top = mCursorStack.top();
		mCursorStack.pop();

		FolderData* folder = top->getParent();
		SystemData* groupParent = folder == nullptr ? getCursor()->getSystem()->getParentGroupSystem() : nullptr;
		switch (es_final_back_folder(folder != nullptr, groupParent != nullptr))
		{
		case EsFinalBackFolder::Parent:
			break;
		case EsFinalBackFolder::GroupRoot:
			folder = groupParent->getRootFolder();
			break;
		case EsFinalBackFolder::None:
			break;
		}

		if (folder != nullptr)
		{
			populateList(folder->getChildrenListToDisplay());
			setCursor(top);
			Sound::getFromTheme(getTheme(), getName(), "back")->play();
		}
		break;
	}
	case EsFinalBackAction::ClosePopup:
		ViewController::get()->setActiveView(mPopup.parent);
		mPopup.parent->updateHelpPrompts();
		closePopupContext();
		break;
	case EsFinalBackAction::Leave:
	{
		onFocusLost();
		SystemData* systemToView = getCursor()->getSystem();
		switch (es_final_leave_target(systemToView->isGroupChildSystem(), systemToView->isCollection()))
		{
		case EsFinalLeaveTarget::GroupParent:
			systemToView = systemToView->getParentGroupSystem();
			break;
		case EsFinalLeaveTarget::CollectionView:
			systemToView = CollectionSystemManager::get()->getSystemToView(systemToView);
			break;
		case EsFinalLeaveTarget::SelfSystem:
			break;
		}

		ViewController::get()->goToSystemView(systemToView);
		break;
	}
	}
}

void ISimpleGameListView::repopulate()
{
	FolderData* folder = mRoot;
	const bool topIsFolder = mCursorStack.size() && mCursorStack.top()->getType() == FOLDER;
	if (es_final_repopulate_uses_top(mCursorStack.size(), topIsFolder))
		folder = (FolderData*)mCursorStack.top();

	populateList(folder->getChildrenListToDisplay());
}
