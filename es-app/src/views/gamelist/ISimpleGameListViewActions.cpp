// Actions of the simple game list view: the options menu of the list, the game options and save
// state dialogs, the launch of the selected game and the text filter. Every action runs on the
// cursor of the list, and a missing cursor simply does nothing.
#include "views/gamelist/ISimpleGameListView.h"

#include "CollectionSystemManager.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "Sound.h"
#include "views/ViewController.h"
#include "guis/GuiGameOptions.h"
#include "guis/GuiGamelistOptions.h"
#include "guis/GuiSaveState.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"

#include <string>
#include <vector>

void ISimpleGameListView::showGamelistOptions()
{
	FileData* cursor = getCursor();
	if (cursor == nullptr)
		return;

	auto idx = mRoot->getSystem()->getIndex(false);
	if (idx != nullptr && idx->hasRelevency())
		return;

	Sound::getFromTheme(mTheme, getName(), "menuOpen")->play();
	mWindow->pushGui(new GuiGamelistOptions(mWindow, this, this->mRoot->getSystem()));
}

void ISimpleGameListView::showSelectedGameOptions()
{
	FileData* cursor = getCursor();
	if (cursor == nullptr)
		return;

	// Parent / clone group: the options of its default version
	if (cursor->hasVersions())
		cursor = cursor->getDefaultVersion();

	Sound::getFromTheme(mTheme, getName(), "menuOpen")->play();
	mWindow->pushGui(new GuiGameOptions(mWindow, cursor));
}

bool ISimpleGameListView::cursorHasSaveStatesEnabled()
{
	FileData* cursor = getCursor();
	if (cursor == nullptr || cursor->getType() != GAME)
		return false;

	return SaveStateRepository::isEnabled(cursor);
}

void ISimpleGameListView::showSelectedGameSaveSnapshots()
{
	FileData* cursor = getCursor();
	if (cursor == nullptr || cursor->getType() != GAME)
		return;

	// Parent / clone group: the save states of the version picked in the list, or of the default version
	if (cursor->hasVersions() && cursor->askVersionAtLaunch())
	{
		Sound::getFromTheme(mTheme, getName(), "menuOpen")->play();
		LaunchGameOptions options;
		options.forceShowSaveState = true;
		ViewController::get()->launch(cursor, options);
		return;
	}

	cursor = cursor->getDefaultVersion();
	if (SaveStateRepository::isEnabled(cursor))
	{
		Sound::getFromTheme(mTheme, getName(), "menuOpen")->play();

		mWindow->pushGui(new GuiSaveState(mWindow, cursor, [this, cursor](SaveState* state)
		    {
			Sound::getFromTheme(getTheme(), getName(), "launch")->play();

			LaunchGameOptions options;
			options.saveStateInfo = state;
			ViewController::get()->launch(cursor, options); }));
	}
}

void ISimpleGameListView::launchSelectedGame()
{
	// Don't launch game if transition is still running
	if (ViewController::get()->isAnimationPlaying(0))
		return;

	FileData* cursor = getCursor();

	if (mCursorStack.size() && (cursor->getType() == PLACEHOLDER || cursor->getType() == FOLDER) && cursor->getPath() == "..")
	{
		auto top = mCursorStack.top();
		mCursorStack.pop();

		FolderData* folder = top->getParent();
		if (folder == nullptr)
			folder = getCursor()->getSystem()->getParentGroupSystem()->getRootFolder();

		populateList(folder->getChildrenListToDisplay());
		setCursor(top);
		Sound::getFromTheme(getTheme(), getName(), "back")->play();
	}
	else
	{
		if (cursor->getType() == GAME)
		{
			// Parent / clone group: ViewController::launch shows the version list when asked to, else its default version is launched
			bool selectVersion = cursor->hasVersions() && cursor->askVersionAtLaunch();
			FileData* game = selectVersion ? cursor : cursor->getDefaultVersion();

			if (!selectVersion && ViewController::askSaveStateAtLaunch(game))
			{
				mWindow->pushGui(new GuiSaveState(mWindow, game, [this, game](SaveState* state)
				    {
					Sound::getFromTheme(getTheme(), getName(), "launch")->play();

					LaunchGameOptions options;
					options.saveStateInfo = state;
					options.versionSelected = true;
					ViewController::get()->launch(game, options); }));
			}
			else
			{
				Sound::getFromTheme(getTheme(), getName(), "launch")->play();
				launch(game);
			}
		}
		else if (cursor->getType() == FOLDER)
			moveToFolder((FolderData*)cursor);
	}
}

void ISimpleGameListView::showQuickSearch()
{
	std::string searchText;

	auto idx = mRoot->getSystem()->getIndex(false);
	if (idx != nullptr)
		searchText = idx->getTextFilter();

	auto updateVal = [this](const std::string& newVal)
	{
		auto index = mRoot->getSystem()->getIndex(!newVal.empty());
		if (index != nullptr)
		{
			index->setTextFilter(newVal);
			if (!index->isFiltered())
				mRoot->getSystem()->deleteIndex();
		}

		if (mRoot->getSystem()->isCollection())
			CollectionSystemManager::get()->reloadCollection(mRoot->getSystem()->getName());
		else
			ViewController::get()->reloadGameListView(mRoot->getSystem());
	};

	if (Settings::getInstance()->getBool("UseOSK"))
		mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("FILTER GAMES BY TEXT"), searchText, updateVal, false));
	else
		mWindow->pushGui(new GuiTextEditPopup(mWindow, _("FILTER GAMES BY TEXT"), searchText, updateVal, false));
}
