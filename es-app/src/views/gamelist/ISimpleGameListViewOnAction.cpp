// What the actions of the simple game list view do, whether they come from a button, the help bar or a theme.

#include "views/gamelist/ISimpleGameListView.h"

#include "CollectionSystemManager.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/GameMedia.h"

bool ISimpleGameListView::onAction(const std::string& action)
{
	return run(es_game_list_named(Utils::RustText::view(action)));
}

bool ISimpleGameListView::run(EsGameListAction action)
{
	using enum EsGameListAction;
	switch (action)
	{
	case None:
		return false;
	case Launch:
		launchSelectedGame();
		return true;
	case Search:
		showQuickSearch();
		return true;
	case ListOptions:
		showGamelistOptions();
		return true;
	case GameOptions:
		showSelectedGameOptions();
		return true;
	case SaveStates:
		showSelectedGameSaveSnapshots();
		return true;
	case Video:
	case Manual:
	case Map:
	case Medias:
	case Achievements:
		GameMedia::show(mWindow, getCursor(), action);
		return true;
	default:
		return runOnList(action);
	}
}

// The actions that move or change the list
bool ISimpleGameListView::runOnList(EsGameListAction action)
{
	using enum EsGameListAction;
	switch (action)
	{
	case Back:
		goBack();
		break;
	case FilterFavorites:
		toggleFavoritesFilter();
		break;
	case Random:
		moveToRandomGame();
		break;
	case Favorite:
		CollectionSystemManager::get()->toggleGameInCollection(getCursor(), "Favorites");
		break;
	case NextSystem:
		onFocusLost();
		ViewController::get()->goToNextGameList();
		break;
	case PreviousSystem:
		onFocusLost();
		ViewController::get()->goToPrevGameList();
		break;
	case NextLetter:
		moveToNextLetter();
		break;
	case PreviousLetter:
		moveToPreviousLetter();
		break;
	default:
		break;
	}
	return true;
}
