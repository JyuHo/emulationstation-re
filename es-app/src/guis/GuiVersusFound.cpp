#include "guis/GuiVersusFound.h"

#include "Window.h"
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

GuiVersusFound::GuiVersusFound(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer)
    : OnlinePage(window), mSearch(search), mAnswer(answer), mPlayer(OnlineProfile::load().value_or(OnlineProfile::create()))
{
}

void GuiVersusFound::show(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer)
{
	if (*answer != VersusReply::None)
		return;
	window->cancelScreenSaver();
	window->pushGui(new GuiVersusFound(window, search, answer));
}

void GuiVersusFound::update(int deltaTime)
{
	OnlinePage::update(deltaTime);
	mTime = std::min(mTime + deltaTime, PATIENCE);
	if (*mAnswer == VersusReply::Late)
		delete this;
}

void GuiVersusFound::move(int x, int y)
{
	if (x != 0)
		mWillPlay = x < 0;
}

void GuiVersusFound::choose()
{
	if (mWillPlay)
		accept();
	else
		back();
}

void GuiVersusFound::back()
{
	reply(*mAnswer, VersusReply::No);
	OnlinePage::back();
}

void GuiVersusFound::accept()
{
	Window* window = mWindow;
	const auto search = mSearch;
	const bool isInTime = reply(*mAnswer, VersusReply::Yes);
	OnlinePage::back();
	if (isInTime)
		VersusQuickMatch::meet(window, search);
}
