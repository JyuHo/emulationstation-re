#include "GuiGamelistOptions.h"

#include "FileFilterIndex.h"
#include "LocaleES.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"
#include "renderers/Renderer.h"
#include "es_rust_ui_final_guards.h"
#include "utils/RustText.h"

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): table initialized once at startup
std::vector<std::string> GuiGamelistOptions::gridSizes = []
{
	std::vector<std::string> sizes;
	es_theme_grid_sizes(&sizes, Utils::RustText::addItem);
	return sizes;
}();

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
