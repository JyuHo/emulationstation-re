// Polling of a scraper search: the screen gives the results back, resolves the media of the
// accepted result before calling its callback, and runs its search again with the name that the
// player types. Rust decides the frames and the actions; ScraperSearchUpdateHost does them.
#include "components/ScraperSearchComponent.h"

#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"

#include <string>

void ScraperSearchComponent::returnResult(ScraperSearchResult result)
{
	ScraperSearchUpdateHost::returnResult(*this, std::move(result));
}

void ScraperSearchComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);
	ScraperSearchUpdateHost::update(*this, deltaTime);
}

void ScraperSearchComponent::openInputScreen(ScraperSearchParams& params)
{
	auto searchForFunc = [&](const std::string& name)
	{
		params.nameOverride = name;
		search(params);
	};

	stop();

	if (Settings::getInstance()->getBool("UseOSK"))
	{
		mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("SEARCH FOR"),
		    // initial value is last search if there was one, otherwise the clean path name
		    params.nameOverride.empty() ? params.game->getCleanName() : params.nameOverride,
		    searchForFunc, false, "SEARCH"));
	}
	else
	{
		mWindow->pushGui(new GuiTextEditPopup(mWindow, _("SEARCH FOR"),
		    // initial value is last search if there was one, otherwise the clean path name
		    params.nameOverride.empty() ? params.game->getCleanName() : params.nameOverride,
		    searchForFunc, false, "SEARCH"));
	}
}
