// Help prompts, theme extras and popup context of the simple game list view: the prompts follow
// the UI mode and the north button setting, the extras are rebound to the cursor, and the popup
// context remembers which view to return to.
#include "views/gamelist/ISimpleGameListView.h"

#include "BindingManager.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"
#include "Settings.h"
#include "views/UIModeController.h"

#include <string>
#include <vector>

void ISimpleGameListView::setPopupContext(std::shared_ptr<IGameListView> pThis, std::shared_ptr<GuiComponent> parentView, const std::string label, const std::function<void()>& onExitTemporary)   // NOLINT(performance-unnecessary-value-param)
{
	mPopupSelfReference = std::move(pThis);
	mPopupParentView = std::move(parentView);
	mOnExitPopup = onExitTemporary;

	if (mHeaderImage.hasImage())
	{
		mHeaderText.setText(_("Games similar to") + " " + label);   //

		mHeaderImage.setImage("");
		addChild(&mHeaderText);
		removeChild(&mHeaderImage);
	}
}

void ISimpleGameListView::closePopupContext()
{
	if (!mPopupSelfReference)
		return;

	auto exitPopup = mOnExitPopup;

	mPopupParentView.reset();
	mPopupSelfReference.reset();

	if (exitPopup != nullptr)
		exitPopup();
}

std::vector<HelpPrompt> ISimpleGameListView::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;

	if (Renderer::getScreenProportion() > 1.4)
	{
		if (mPopupSelfReference == nullptr && Settings::getInstance()->getBool("QuickSystemSelect") && getQuickSystemSelectLeftButton() == "left")
			prompts.push_back(HelpPrompt("left/right", _("SYSTEM")));

		prompts.push_back(HelpPrompt("up/down", _("CHOOSE")));
	}

	bool invertNorthButton = Settings::getInstance()->getBool("GameOptionsAtNorth");

	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK"), [&]
	    { goBack(); }));

	if (invertNorthButton)
		prompts.push_back(HelpPrompt(BUTTON_OK, _("SAVESTATES (HOLD)"), [&]
		    { showSelectedGameSaveSnapshots(); }));
	else
		prompts.push_back(HelpPrompt(BUTTON_OK, _("GAME OPTIONS (HOLD)"), [&]
		    { showSelectedGameOptions(); }));

	if (!UIModeController::getInstance()->isUIModeKid())
		prompts.push_back(HelpPrompt("select", _("OPTIONS"), [&]
		    { showGamelistOptions(); }));

	if (cursorHasSaveStatesEnabled())
	{
		if (invertNorthButton)
		{
			if (UIModeController::getInstance()->isUIModeKid())
				prompts.push_back(HelpPrompt("x", _("GAME OPTIONS"), [&]
				    { showSelectedGameOptions(); }));
			else
				prompts.push_back(HelpPrompt("x", _("GAME OPTIONS") + std::string("/") + _("FAVORITE"), [&]
				    { showSelectedGameOptions(); }));
		}
		else
		{
			if (UIModeController::getInstance()->isUIModeKid())
				prompts.push_back(HelpPrompt("x", _("SAVESTATES"), [&]
				    { showSelectedGameSaveSnapshots(); }));
			else
				prompts.push_back(HelpPrompt("x", _("SAVESTATES") + std::string("/") + _("FAVORITE"), [&]
				    { showSelectedGameSaveSnapshots(); }));
		}
	}
	else if (!UIModeController::getInstance()->isUIModeKid())
		prompts.push_back(HelpPrompt("x", _("FAVORITE")));

	prompts.push_back(HelpPrompt("y", _("SEARCH") + std::string("/") + _("RANDOM"), [&]
	    { showQuickSearch(); }));

	return prompts;
}

void ISimpleGameListView::updateThemeExtrasBindings()
{
	FileData* file = getCursor();
	if (file == nullptr)
		return;

	for (auto extra : mThemeExtras)
		BindingManager::updateBindings(extra, file);
}
