#include "versus/VersusPlay.h"

#include "LocaleES.h"
#include "Log.h"
#include "es_rust.h"
#include "guis/GuiVersus.h"
#include "versus/VersusNews.h"
#include "versus/VersusReferee.h"

#include <es-launcher/Launcher.h>

#include <utility>

VersusPlay::VersusPlay(Window* window, std::shared_ptr<const VersusMatch> match)
    : mWindow(window), mMatch(std::move(match))
{
}

VersusPlay::~VersusPlay()
{
	finish();
}

bool VersusPlay::start(const es::launcher::Launch* launch)
{
	if (mMatch->versus->isCoop)
		return true;

	const int port = commandPort(launch);
	if (port != 0)
		mWatch = VersusReferee::start(*mMatch, static_cast<uint16_t>(port), launch->context().paths.cache.string());
	if (mWatch != nullptr)
	{
		if (!mMatch->ticket.empty())
			VersusNews::start(mWindow, mMatch->ticket, mWatch);
		return true;
	}

	LOG(LogError) << "Versus: " << mMatch->versus->id << " cannot be followed, port " << port;
	showError(mWindow, _("THE MATCH CANNOT START."));
	return false;
}

void VersusPlay::finish()
{
	if (mWatch == nullptr)
		return;
	VersusNews::leave();   // it reads the watch
	mScore = es_versus_finish(std::exchange(mWatch, nullptr));
}

void VersusPlay::show() const
{
	if (!mMatch->versus->isCoop)
		GuiVersus::showScore(mWindow, *mMatch, mScore);
}
