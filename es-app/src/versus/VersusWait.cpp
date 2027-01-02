#include "versus/VersusWait.h"

#include "Window.h"
#include "es_rust_online_play.h"
#include "guis/GuiOnlineOpponent.h"
#include "utils/RustText.h"
#include "versus/OnlinePlayHost.h"
#include "versus/VersusOffer.h"
#include "versus/VersusPresence.h"
#include "versus/VersusSearch.h"

namespace
{
	// What the player sees of it
	struct Screen
	{
		Window* window;
		std::shared_ptr<VersusSearch> search;
		VersusPresence presence;
		std::shared_ptr<VersusAnswer> answer = std::make_shared<VersusAnswer>(VersusReply::None);
	};

	struct Wait
	{
		Screen screen;
		std::unique_ptr<EsVersusWait, void (*)(EsVersusWait*)> work;   // the last one: it uses the screen
	};
	std::unique_ptr<Wait> current;

	// The thread of the search calls them

	Screen& read(void* context)
	{
		return *static_cast<Screen*>(context);
	}

	bool isAway(void* context) noexcept
	{
		return read(context).presence.isAway();
	}

	void notify(void* context, EsText text) noexcept
	{
		read(context).window->displayNotificationMessage(Utils::RustText::text(text));
	}

	// When the player accepts, the page that opens goes on with the search
	void ask(void* context) noexcept
	{
		const Screen& screen = read(context);
		screen.window->postToUiThread([window = screen.window, search = screen.search, answer = screen.answer]
		    { GuiOnlineOpponent::show(window, search, answer); });
	}

	uint8_t reply(void* context) noexcept
	{
		return static_cast<uint8_t>(read(context).answer->load());
	}

	uint8_t close(void* context) noexcept
	{
		auto given = VersusReply::None;
		read(context).answer->compare_exchange_strong(given, VersusReply::Late);
		return static_cast<uint8_t>(given);
	}
}   // namespace

void VersusWait::start(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game)
{
	stop();
	current.reset(new Wait{ { window, std::make_shared<VersusSearch>(versus, game), VersusPresence(window) }, { nullptr, es_versus_close_wait } });
	const EsVersusScreen screen{ &current->screen, isAway, notify, ask, reply, close };
	current->work.reset(es_versus_start_wait(OnlinePlayHost::get(), current->screen.search->get(), &screen));
}

bool VersusWait::isRunning(const Versus& versus)
{
	return current != nullptr && current->work != nullptr && es_versus_waits_for(current->work.get(), Utils::RustText::view(versus.id));
}

void VersusWait::cancel()
{
	if (current != nullptr && current->work != nullptr)
		es_versus_cancel_wait(current->work.get());
}

void VersusWait::stop()
{
	current.reset();
}
