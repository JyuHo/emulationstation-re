#include "guis/GuiOnlineOpponent.h"

#include "Window.h"
#include "es_rust_online_versus.h"
#include "versus/VersusQuickMatch.h"

#include <algorithm>

namespace
{
	// False when it is too late
	bool reply(VersusAnswer& answer, VersusReply given)
	{
		auto before = VersusReply::None;
		return answer.compare_exchange_strong(before, given);
	}
}   // namespace

GuiOnlineOpponent::GuiOnlineOpponent(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer)
    : OnlinePage(window), mSearch(search), mAnswer(answer), mPlayer(OnlineProfile::load().value_or(OnlineProfile::create()))
{
}

void GuiOnlineOpponent::show(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer)
{
	if (*answer != VersusReply::None)
		return;
	window->cancelScreenSaver();
	window->pushGui(new GuiOnlineOpponent(window, search, answer));
}

void GuiOnlineOpponent::update(int deltaTime)
{
	OnlinePage::update(deltaTime);
	mTime = es_online_opponent_time(mTime, deltaTime);
	if (*mAnswer == VersusReply::Late)
		delete this;
}

void GuiOnlineOpponent::move(int x, int y)
{
	mWillPlay = es_online_opponent_will_play(mWillPlay, x);
}

void GuiOnlineOpponent::choose()
{
	if (es_online_opponent_accepts(mWillPlay))
		accept();
	else
		back();
}

void GuiOnlineOpponent::back()
{
	reply(*mAnswer, VersusReply::No);
	OnlinePage::back();
}

void GuiOnlineOpponent::accept()
{
	Window* window = mWindow;
	const auto search = mSearch;
	const bool isInTime = reply(*mAnswer, VersusReply::Yes);
	OnlinePage::back();
	if (isInTime)
		VersusQuickMatch::meet(window, search);
}
