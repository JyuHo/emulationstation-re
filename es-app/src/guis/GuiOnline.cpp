#include "guis/GuiOnline.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiOnlineProfile.h"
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
	const float step = static_cast<float>(deltaTime) / 180;
	for (size_t i = 0; i < mOpenness.size(); i++)
		mOpenness[i] = std::clamp(mOpenness[i] + (i == mCursor ? step : -step), 0.0F, 1.0F);

	if (!mPlayers.update(deltaTime))
		return;
	int count = 0;
	for (const auto& versus : mGames)
		count += mPlayers.waiting(*versus);
	mWaiting = count > 0 ? Utils::String::format(ngettext("%i player is waiting", "%i players are waiting", count), count) : "";
}

// After the last panel comes the first one
void GuiOnline::move(int x, int y)
{
	const auto count = static_cast<int>(mPanels.size());
	mCursor = static_cast<size_t>((static_cast<int>(mCursor) + x + y + count) % count);
}

void GuiOnline::choose()
{
	mPanels[mCursor].open();
}
