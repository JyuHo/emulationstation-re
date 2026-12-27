#include "GuiGamelistOptions.h"

#include "FileFilterIndex.h"
#include "LocaleES.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"
#include "renderers/Renderer.h"

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): table initialized once at startup
std::vector<std::string> GuiGamelistOptions::gridSizes{
	"automatic",
	"1x1", "1x2", "1x3", "1x4", "1x5", "1x6", "1x7",
	"2x1", "2x2", "2x3", "2x4", "2x5", "2x6", "2x7",
	"3x1", "3x2", "3x3", "3x4", "3x5", "3x6", "3x7",
	"4x1", "4x2", "4x3", "4x4", "4x5", "4x6", "4x7",
	"5x1", "5x2", "5x3", "5x4", "5x5", "5x6", "5x7",
	"6x1", "6x2", "6x3", "6x4", "6x5", "6x6", "6x7",
	"7x1", "7x2", "7x3", "7x4", "7x5", "7x6", "7x7"
};

GuiGamelistOptions::GuiGamelistOptions(Window* window, IGameListView* gamelist, SystemData* system, bool showGridFeatures)
    : GuiComponent(window),
      mMenu(window, _("VIEW OPTIONS")), mSystem(system), fromPlaceholder(false), mFiltersChanged(false), mGamelist(nullptr)
{
	auto idx = system->getIndex(false);

	bool isInRelevancyMode = (idx != nullptr && idx->hasRelevency());
	if (isInRelevancyMode)
		mGamelist = gamelist;

	addChild(&mMenu);

	mMenu.addButton(_("BACK"), _("go back"), [this]
	    { delete this; });

	// check it's not a placeholder folder - if it is, only show "Filter Options"
	mCursor = getGamelist()->getCursor();
	fromPlaceholder = mCursor->isPlaceHolder();

	setupViewStyles();
	addEntries();
	if (UIModeController::getInstance()->isUIModeFull())
		fromPlaceholder = !isRealGame();   // the sort is not kept

	mMenu.setMaxHeight(Renderer::getScreenHeight() * 0.85f);

	// center the menu
	setSize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	mMenu.animateTo(Vector2f((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2));
}

IGameListView* GuiGamelistOptions::getGamelist()
{
	if (mGamelist != nullptr)
		return mGamelist;

	return ViewController::get()->getGameListView(mSystem).get();
}
