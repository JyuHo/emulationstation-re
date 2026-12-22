// Input and per-frame update of the simple game list view: the short presses open the game, search
// or options, the long presses open the game options or the save states, and the letter jumps and
// system switching follow the quick navigation settings.
#include "views/gamelist/ISimpleGameListView.h"

#include "CollectionSystemManager.h"
#include "Settings.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"

#include <string>
#include "watchers/NetworkStateWatcher.h"

// A new IP address refreshes the {global.ip} bindings of the theme
void ISimpleGameListView::OnWatcherChanged(IWatcher* component)
{
	if (dynamic_cast<NetworkStateWatcher*>(component) != nullptr)
		mNetworkBindingsDirty = true;
}

void ISimpleGameListView::update(const int deltaTime)
{
	// watcher notifications arrive on a worker thread: refresh the theme here
	if (mNetworkBindingsDirty.exchange(false))
		updateThemeExtrasBindings();

	GuiComponent::update(deltaTime);

	if (mOKButton.isLongPressed(deltaTime))
	{
		if (Settings::getInstance()->getBool("GameOptionsAtNorth"))
			showSelectedGameSaveSnapshots();
		else
			showSelectedGameOptions();

		return;
	}

	if (mSelectButton.isLongPressed(deltaTime))
	{
		toggleFavoritesFilter();
		return;
	}

	if (mYButton.isLongPressed(deltaTime))
	{
		moveToRandomGame();
		return;
	}

	if (mXButton.isLongPressed(deltaTime))
	{
		if (UIModeController::getInstance()->isUIModeKid() && cursorHasSaveStatesEnabled())
		{
			if (Settings::getInstance()->getBool("GameOptionsAtNorth"))
				showSelectedGameOptions();
			else
				showSelectedGameSaveSnapshots();
		}
		else if (!UIModeController::getInstance()->isUIModeKid() && (mRoot->getSystem()->isGameSystem() || mRoot->getSystem()->isGroupSystem()))
			CollectionSystemManager::get()->toggleGameInCollection(getCursor(), "Favorites");
	}
}

bool ISimpleGameListView::input(InputConfig* config, Input input)
{
	if (mOKButton.isShortPressed(config, input))
	{
		launchSelectedGame();
		return true;
	}

	if (mYButton.isShortPressed(config, input))
	{
		showQuickSearch();
		return true;
	}

	if (mXButton.isShortPressed(config, input))
	{
		if (Settings::getInstance()->getBool("GameOptionsAtNorth"))
			showSelectedGameOptions();
		else
			showSelectedGameSaveSnapshots();

		return true;
	}

	if (!UIModeController::getInstance()->isUIModeKid() && mSelectButton.isShortPressed(config, input))
	{
		showGamelistOptions();
		return true;
	}

	if (config->isMappedTo(BUTTON_OK, input) || config->isMappedTo("x", input) || config->isMappedTo("y", input) || config->isMappedTo("select", input))
		return true;

	if (input.value == 0)
		return IGameListView::input(config, input);

	if (config->isMappedTo("l3", input))
	{
		showSelectedGameSaveSnapshots();
		return true;
	}

	if (config->isMappedTo(BUTTON_BACK, input))
	{
		goBack();
		return true;
	}
	else if ((Settings::getInstance()->getBool("QuickSystemSelect") && config->isMappedLike(getQuickSystemSelectRightButton(), input)) || (!Settings::getInstance()->getBool("QuickJumpLetter") && config->isMappedLike("r2", input)))
	{
		if (!mPopupSelfReference)
		{
			onFocusLost();
			ViewController::get()->goToNextGameList();
		}

		return true;
	}
	else if ((Settings::getInstance()->getBool("QuickSystemSelect") && config->isMappedLike(getQuickSystemSelectLeftButton(), input)) || (!Settings::getInstance()->getBool("QuickJumpLetter") && config->isMappedLike("l2", input)))
	{
		if (!mPopupSelfReference)
		{
			onFocusLost();
			ViewController::get()->goToPrevGameList();
		}

		return true;
	}
	else if (Settings::getInstance()->getBool("QuickJumpLetter") && config->isMappedLike("l2", input))
	{
		moveToPreviousLetter();
		return true;
	}
	else if (Settings::getInstance()->getBool("QuickJumpLetter") && config->isMappedLike("r2", input))
	{
		moveToNextLetter();
		return true;
	}
	return IGameListView::input(config, input);
}
