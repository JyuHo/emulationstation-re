#include "challenges/ChallengePlay.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "challenges/Challenges.h"
#include "guis/GuiChallenge.h"

ChallengePlay::ChallengePlay(Window* window, const LaunchGameOptions& options)
    : mWindow(window), mOptions(options)
{
}

bool ChallengePlay::start(const es::launcher::Launch* launch)
{
	const int port = commandPort(launch);
	if (port != 0)
		mSession = std::make_unique<ChallengeSession>(mOptions.challenge, static_cast<uint16_t>(port), mOptions.challengeScores,
		    ChallengeSession::Messages{ _("The challenge starts. Good luck!"), _("Continued: this game no longer counts"),
		        mOptions.challenge->isTimed ? _("Not the right course: this race does not count") : _("The difficulty or the lives were changed: this game does not count"), _("Your rank:") });

	if (mSession != nullptr && mSession->isRunning())
		return true;

	LOG(LogError) << "Challenges: " << mOptions.challenge->id << " cannot be followed, port " << port;
	showError(mWindow, _("THE CHALLENGE CANNOT START."));
	return false;
}

void ChallengePlay::finish()
{
	mNews = GuiChallenge::describe(*mOptions.challenge, mSession->finish(Challenges::history()));
}

void ChallengePlay::show() const
{
	GuiChallenge::show(mWindow, mOptions.challenge, mNews);
}
