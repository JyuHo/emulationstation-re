#include "challenges/ChallengePlay.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "Window.h"
#include "challenges/Challenges.h"
#include "guis/GuiChallenge.h"
#include "guis/GuiMsgBox.h"

#include <es-launcher/Launcher.h>

ChallengePlay::ChallengePlay(Window* window, const LaunchGameOptions& options)
    : mWindow(window), mOptions(options)
{
}

bool ChallengePlay::start(const es::launcher::Launch* launch)
{
	if (mOptions.challenge == nullptr)
		return true;

	int port = 0;
	if (launch != nullptr && launch->context().challenge.has_value())
		port = launch->context().challenge->commandPort;
	if (port != 0)
		mSession = std::make_unique<ChallengeSession>(mOptions.challenge, static_cast<uint16_t>(port), mOptions.challengeScores,
		    ChallengeSession::Messages{ _("The challenge starts. Good luck!"), _("Continued: this game no longer counts"), _("Your rank:") });

	if (mSession != nullptr && mSession->isRunning())
		return true;

	LOG(LogError) << "Challenges: " << mOptions.challenge->id << " cannot be followed, port " << port;
	mWindow->pushGui(new GuiMsgBox(mWindow, _("THE CHALLENGE CANNOT START."), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
	return false;
}

void ChallengePlay::finish()
{
	if (mSession != nullptr)
		mNews = GuiChallenge::describe(mSession->finish(Challenges::history()));
}

void ChallengePlay::show() const
{
	if (mOptions.challenge != nullptr)
		GuiChallenge::show(mWindow, mOptions.challenge, mNews);
}
