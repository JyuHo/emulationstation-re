#include "versus/VersusPlay.h"

#include "LocaleES.h"
#include "Log.h"
#include "guis/GuiVersus.h"
#include "utils/RustText.h"

#include <utility>

using Utils::RustText::view;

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

	const std::string started = _("The match starts. Good luck!");
	const std::string won = _("You win this match!");
	const std::string lost = _("You lose this match");
	const std::string draw = _("This match is a draw");

	// RetroArch gives the first place, on the left, to the host
	const int port = commandPort(launch);
	if (port != 0)
		mWatch = es_versus_watch(mMatch->versus->get(), static_cast<uint16_t>(port), mMatch->isHost() ? 0 : 1, view(started), view(won), view(lost), view(draw));
	if (mWatch != nullptr)
		return true;

	LOG(LogError) << "Versus: " << mMatch->versus->id << " cannot be followed, port " << port;
	showError(mWindow, _("THE MATCH CANNOT START."));
	return false;
}

void VersusPlay::finish()
{
	if (EsVersusWatch* watch = std::exchange(mWatch, nullptr))
		mScore = es_versus_finish(watch);
}

void VersusPlay::show() const
{
	if (!mMatch->versus->isCoop)
		GuiVersus::showScore(mWindow, *mMatch, mScore);
}
