#include "versus/VersusWait.h"

#include "LocaleES.h"
#include "Window.h"
#include "versus/VersusOffer.h"
#include "versus/VersusPresence.h"
#include "versus/VersusSearch.h"

#include <atomic>
#include <chrono>
#include <thread>

namespace
{
	using Clock = std::chrono::steady_clock;

	struct Wait
	{
		std::string id;   // of the game
		std::atomic<bool> isCancelled = false;
		std::atomic<bool> isOver = false;
		std::thread thread;
	};
	std::unique_ptr<Wait> current;

	void work(Window* window, Wait& wait, const std::shared_ptr<VersusSearch>& search)
	{
		const VersusPresence presence(window);
		const auto end = Clock::now() + std::chrono::hours(1);
		const auto isOver = [&wait, end]
		{ return wait.isCancelled || Clock::now() > end; };
		const VersusProgress progress{ [&presence, isOver]
			{ return isOver() || presence.isAway(); }, [](const std::string&) {} };

		std::string error;
		while (!isOver() && error.empty())
		{
			if (presence.isAway())
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
			else if (search->find(progress, error))
				return VersusOffer::ask(window, search, wait.isCancelled);
		}
		if (!wait.isCancelled)
			window->displayNotificationMessage(error.empty() ? _("No opponent for an hour: the search has stopped.") : error);
	}
}   // namespace

void VersusWait::start(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game)
{
	stop();
	current = std::make_unique<Wait>();
	current->id = versus->id;
	const auto search = std::make_shared<VersusSearch>(versus, game);
	current->thread = std::thread([window, search, &wait = *current]
	    {
		    work(window, wait, search);
		    wait.isOver = true; });
}

bool VersusWait::isRunning(const Versus& versus)
{
	return current != nullptr && !current->isOver && !current->isCancelled && current->id == versus.id;
}

void VersusWait::cancel()
{
	if (current != nullptr)
		current->isCancelled = true;
}

void VersusWait::stop()
{
	cancel();
	if (current != nullptr)
		current->thread.join();
	current.reset();
}
