#include "versus/VersusOffer.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiOnlineOpponent.h"

#include <chrono>
#include <thread>

void VersusOffer::ask(Window* window, const std::shared_ptr<VersusSearch>& search, const std::atomic<bool>& isCancelled)
{
	using Clock = std::chrono::steady_clock;
	constexpr auto patience = std::chrono::seconds(25);   // the server waits 35

	const auto answer = std::make_shared<VersusAnswer>(VersusReply::None);
	window->postToUiThread([window, search, answer]
	    { GuiOnlineOpponent::show(window, search, answer); });

	const auto end = Clock::now() + patience;
	while (*answer == VersusReply::None && Clock::now() < end && !isCancelled)
		std::this_thread::sleep_for(std::chrono::milliseconds(50));

	auto given = VersusReply::None;
	if (answer->compare_exchange_strong(given, VersusReply::Late) && !isCancelled)
		window->displayNotificationMessage(_("You did not answer: you do not wait for an opponent anymore."));
	if (given != VersusReply::Yes)
		search->leave();
}
