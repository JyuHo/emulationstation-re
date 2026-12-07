// Polling of a scraper search: update() drains the finished engines, retries the ones that returned
// nothing, and resolves the media of the accepted result before handing it back. The input screen
// runs the search again with the name the user types.
#include "components/ScraperSearchComponent.h"
#include "components/ScraperSearchAsync.h"

#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "LocaleES.h"
#include "Window.h"
#include "Settings.h"
#include "utils/StringUtil.h"

#include <memory>
#include <string>

void ScraperSearchComponent::returnResult(ScraperSearchResult result)
{
	mBlockAccept = true;
	mBusyAnim.setText(_("Downloading"));

	// resolve metadata image before returning
	if (result.hasMedia())
	{
		mMDResolveHandle = result.resolveMetaDataAssets(mInitialSearch);
		return;
	}

	mAcceptCallback(result);
}

// An engine that finished without results gets a second chance: the asynchronous builder exposes
// the handle it produced, and the component either uses it or asks the engine for a search again
// with the game name. A finishing engine marks the search done; the last one closes the search.
void ScraperSearchComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (mBlockAccept)
	{
		if (mMDResolveHandle && mMDResolveHandle->status() == ASYNC_IN_PROGRESS)
			mBusyAnim.setText(_("Downloading") + " " + Utils::String::toUpper(mMDResolveHandle->getCurrentItem()));
		else
		{
			for (auto engine : mScrapEngines)
			{
				if (engine->searchHandle && engine->searchHandle->status() == ASYNC_IN_PROGRESS)
				{
					mBusyAnim.setText(_("Searching"));
					break;
				}
			}
		}

		mBusyAnim.update(deltaTime);
	}

	bool checkDone = false;

	for (auto engine : mScrapEngines)
	{
		if (engine->searchHandle == nullptr || engine->searchHandle->status() == ASYNC_IN_PROGRESS)
			continue;

		auto status = engine->searchHandle->status();
		auto results = engine->searchHandle->getResults();
		auto statusString = engine->searchHandle->getStatusString();

		if (status == ASYNC_DONE && results.size() == 0 && engine->params.nameOverride.empty())
		{
			ScraperAsyncRequestsBuilder* handle = dynamic_cast<ScraperAsyncRequestsBuilder*>(engine->searchHandle.get());
			if (handle != nullptr)
			{
				ScraperSearchHandle* newHandle = handle->ExtractSearchHandle();
				if (newHandle != nullptr)
					engine->searchHandle = std::unique_ptr<ScraperSearchHandle>(newHandle);
				else
					engine->searchHandle = Scraper::getScraper(engine->name)->search(engine->params);
			}
			else
			{
				// ScreenScraper in UI mode -> jeuInfo has no result, try with jeuRecherche
				engine->params.nameOverride = engine->params.game->getName();
				engine->searchHandle = Scraper::getScraper(engine->name)->search(engine->params);
			}
		}
		else
		{
			// we reset here because onSearchDone in auto mode can call mSkipCallback() which can call
			// another search() which will set our mSearchHandle to something important
			engine->searchHandle.reset();

			if (status == ASYNC_DONE)
			{
				engine->results = results;
				checkDone = true;
			}
			else if (status == ASYNC_ERROR)
			{
				engine->error = statusString;

				if (mScrapEngines.size() > 1)
					checkDone = true;
				else
					onSearchError(statusString);
			}
		}
	}

	if (checkDone && !std::any_of(mScrapEngines.cbegin(), mScrapEngines.cend(), [](ScraperSearch* x)
	                     { return x->searchHandle != nullptr; }))
		onSearchDone();
	else if (mBlockAccept && mMDResolveHandle == nullptr)
	{
		if (checkDone)
			onSearchDone(false);

		updateBusyAnim();
	}

	if (mMDResolveHandle && mMDResolveHandle->status() != ASYNC_IN_PROGRESS)
	{
		if (mMDResolveHandle->status() == ASYNC_DONE)
		{
			ScraperSearchResult result = mMDResolveHandle->getResult();
			mMDResolveHandle.reset();

			// this might end in us being deleted, depending on mAcceptCallback - so make sure this is the last thing we do in update()
			returnResult(result);
		}
		else if (mMDResolveHandle->status() == ASYNC_ERROR)
		{
			onSearchError(mMDResolveHandle->getStatusString());
			mMDResolveHandle.reset();
		}
	}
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
