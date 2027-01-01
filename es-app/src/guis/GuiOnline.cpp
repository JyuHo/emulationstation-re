#include "guis/GuiOnline.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust_online_pages.h"
#include "es_rust_ui_texts.h"
#include "guis/GuiOnlineProfile.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "versus/VersusGames.h"

#include <algorithm>

void GuiOnline::show(Window* window)
{
	const auto open = [window]
	{ window->pushGui(new GuiOnline(window)); };
	if (OnlineProfile::load())
		open();
	else
		window->pushGui(new GuiOnlineProfile(window, open));
}

GuiOnline::GuiOnline(Window* window)
    : OnlinePage(window), mGames(VersusGames::load())
{
	addPanels();
	mOpenness.assign(mPanels.size(), 0);
	mOpenness[mCursor] = 1;
}

// The home shows the new name and the new avatar at once
void GuiOnline::openProfile()
{
	mWindow->pushGui(new GuiOnlineProfile(mWindow, [this]
	    { readProfile(); }));
}

void GuiOnline::update(int deltaTime)
{
	OnlinePage::update(deltaTime);
	// a panel takes less than a fifth of a second to open or to close
	es_online_home_openness(mOpenness.data(), mOpenness.size(), mCursor, deltaTime);

	if (!mPlayers.update(deltaTime))
		return;
	int count = 0;
	for (const auto& versus : mGames)
		count += mPlayers.waiting(*versus);
	mWaiting.clear();
	es_online_waiting_message(count, &UiTexts::host(), &mWaiting, Utils::RustText::append);
}

// After the last panel comes the first one
void GuiOnline::move(int x, int y)
{
	mCursor = es_online_home_move(mCursor, x, y, mPanels.size());
}

void GuiOnline::choose()
{
	mPanels[mCursor].open();
}
