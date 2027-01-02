#include "versus/VersusNews.h"

#include "Window.h"
#include "es_rust_online_play.h"
#include "utils/RustText.h"
#include "versus/OnlinePlayHost.h"

#include <memory>

namespace
{
	std::unique_ptr<EsVersusReporter, void (*)(EsVersusReporter*)> current(nullptr, es_versus_close_news);

	void tell(void* window, EsText text) noexcept
	{
		static_cast<Window*>(window)->displayNotificationMessage(Utils::RustText::text(text));
	}
}   // namespace

void VersusNews::start(Window* window, const std::string& ticket, const EsVersusWatch* watch)
{
	stop();
	current.reset(es_versus_start_news(OnlinePlayHost::get(), Utils::RustText::view(ticket), watch, window, tell));
}

void VersusNews::leave()
{
	if (current != nullptr)
		es_versus_leave_news(current.get());
}

void VersusNews::stop()
{
	current.reset();
}
