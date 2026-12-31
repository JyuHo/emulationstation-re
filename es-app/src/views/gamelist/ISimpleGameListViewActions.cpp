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
#include "es_rust_ui_views.h"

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
	if (ViewController::get()->isInTransition())
		return;

	FileData* cursor = getCursor();

	const bool isFolder = cursor->getType() == FOLDER;
	const EsGameListEntryKind kind = cursor->getType() == GAME ? EsGameListEntryKind::Game
	    : isFolder                                             ? EsGameListEntryKind::Folder
	    : cursor->getType() == PLACEHOLDER                     ? EsGameListEntryKind::Placeholder
	                                                           : EsGameListEntryKind::Other;
	const bool checkParent = mCursorStack.size() && (cursor->getType() == PLACEHOLDER || isFolder);
	const bool isParent = checkParent && cursor->getPath() == "..";

	switch (es_game_list_selected_action(mCursorStack.size() != 0, kind, isParent))
	{
	case EsSelectedAction::Back:
		goBack();
		break;
	case EsSelectedAction::Launch:
		launchSelectedVersion(cursor);
		break;
	case EsSelectedAction::Folder:
		moveToFolder((FolderData*)cursor);
		break;
	case EsSelectedAction::None:
		break;
	}
}

// Parent / clone group: ViewController::launch shows the version list when asked to, else its default version is launched
void ISimpleGameListView::launchSelectedVersion(FileData* cursor)
{
	const bool hasVersions = cursor->hasVersions();
	const bool askAtLaunch = hasVersions && cursor->askVersionAtLaunch();
	const bool selectVersion = es_view_pick_version(false, hasVersions, askAtLaunch) == EsVersionPick::Selector;
	FileData* game = selectVersion ? cursor : cursor->getDefaultVersion();
	if (selectVersion || !ViewController::askSaveStateAtLaunch(game))
	{
		Sound::getFromTheme(getTheme(), getName(), "launch")->play();
		launch(game);
		return;
	}

	mWindow->pushGui(new GuiSaveState(mWindow, game, [this, game](SaveState* state)
	    {
		Sound::getFromTheme(getTheme(), getName(), "launch")->play();

		LaunchGameOptions options;
		options.saveStateInfo = state;
		options.versionSelected = true;
		ViewController::get()->launch(game, options); }));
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
