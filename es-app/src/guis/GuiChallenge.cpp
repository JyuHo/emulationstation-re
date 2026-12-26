#include "guis/GuiChallenge.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust.h"
#include "guis/GuiChallengeText.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

void GuiChallenge::show(Window* window, const std::shared_ptr<const Challenge>& challenge, const std::string& news)
{
	if (!challenge->isRanked())
	{
		window->pushGui(new GuiChallenge(window, challenge, {}, news));
		return;
	}

	window->pushGui(new GuiLoading<Challenges::Ranking>(window, _("PLEASE WAIT"), [challenge](IGuiLoadingHandler*)
	    { return Challenges::synchronize(*challenge); }, [window, challenge, news](const Challenges::Ranking& ranking)
	    { window->pushGui(new GuiChallenge(window, challenge, ranking, news)); }));
}

std::string GuiChallenge::describe(const Challenge& challenge, const EsChallengeSession& session)
{
	if (!session.readable)
		return _("The score could not be read: the core does not give the memory of this game.");
	if (!session.saved)
		return _("Your score could not be saved: check the free space.");
	if (session.valid > 0)
		return Utils::String::format((challenge.isTimed ? _("Your time: %s") : _("Your score: %s")).c_str(), challenge.show(session.best).c_str());
	if (session.runs > 0)
		return _("This game does not count: it was continued, or its settings were not the right ones.");
	return challenge.isTimed ? _("No time: only a finished race counts.") : _("No score this time.");
}

GuiChallenge::GuiChallenge(Window* window, const std::shared_ptr<const Challenge>& challenge, const Challenges::Ranking& ranking, const std::string& news)
    // "F-Zero, Big Blue" is too long for a title, and the rules below tell the course
    : GuiSettings(window, challenge->name.substr(0, challenge->name.find(", "))), mChallenge(challenge), mRanking(ranking)
{
	std::vector<std::string> lines;
	for (const std::string& line : { news, GuiChallengeText::rules(*challenge), GuiChallengeText::describe(*challenge) })
		if (!line.empty())
			lines.push_back(line);
	setSubTitle(Utils::String::join(lines, "\n"));

	addPlay();
	addRuns();
	if (challenge->isRanked())
		addRanking();
}

void GuiChallenge::addPlay()
{
	int64_t days = 0;
	if (mChallenge->state(days) != Challenge::State::Running)
		return;

	if (FileData* game = Challenges::findGame(*mChallenge))
	{
		addWithDescription(_("PLAY"), mChallenge->isTimed ? _("Without save states, cheats or rewind.") : _("One credit, without save states, cheats or rewind."), nullptr, [this, game]
		    { play(mWindow, mChallenge, game, mRanking); });
		return;
	}

	const auto games = mChallenge->games();
	addWithDescription(_("YOU DO NOT HAVE THIS GAME"), GuiChallengeText::systemName(*mChallenge) + ": " + games.front(), nullptr);
}

void GuiChallenge::play(Window* window, const std::shared_ptr<const Challenge>& challenge, FileData* game, const Challenges::Ranking& ranking)
{
	LaunchGameOptions options;
	options.challenge = challenge;
	options.versionSelected = true;
	for (const ChallengeScore& score : ranking.scores)
		options.challengeScores.push_back(score.score);
	if (options.challengeScores.empty())
		if (const auto best = GuiChallengeText::bestRun(*challenge))
			options.challengeScores.push_back(best->score);

	window->pushGui(new GuiLoading<bool>(window, _("PLEASE WAIT"), [challenge, game](IGuiLoadingHandler*)
	    { return Challenges::isRightVersion(*challenge, game); }, [window, game, options](bool isRight)
	    {
		    if (!isRight)
		    {
			    window->pushGui(new GuiMsgBox(window, _("YOUR VERSION OF THIS GAME IS NOT THE ONE OF THE CHALLENGE."), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
			    return;
		    }

		    // once this page is no longer being updated
		    window->postToUiThread([window, game, options]
		        {
			        while (window->peekGui() != nullptr && window->peekGui() != ViewController::get())
				        delete window->peekGui();
			        ViewController::get()->launch(game, options); }); }));
}
