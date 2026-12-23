#include "guis/GuiChallenges.h"

#include "FileData.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "Window.h"
#include "challenges/ChallengeServer.h"
#include "components/TextComponent.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "views/ViewController.h"

#include <algorithm>
#include <optional>

namespace
{
	constexpr size_t MAX_RUNS = 10;
	constexpr size_t MAX_SCORES = 100;

	std::shared_ptr<TextComponent> makeText(Window* window, const std::string& text)
	{
		const auto& theme = ThemeData::getMenuTheme();
		return std::make_shared<TextComponent>(window, text, theme->Text.font, theme->Text.color);
	}

	std::string systemName(const Challenge& challenge)
	{
		SystemData* system = SystemData::getSystem(challenge.system);
		return system != nullptr ? system->getFullName() : challenge.system;
	}

	std::string describePeriod(const Challenge& challenge)
	{
		int64_t days = 0;
		switch (challenge.state(days))
		{
		case Challenge::State::Coming:
			return Utils::String::format(ngettext("Starts in %i day", "Starts in %i days", static_cast<int>(days)), static_cast<int>(days));
		case Challenge::State::Over:
			return _("Over");
		case Challenge::State::Running:
			break;
		}

		if (days < 0)
			return _("No end date");
		if (days == 0)
			return _("Last day");
		return Utils::String::format(ngettext("%i day left", "%i days left", static_cast<int>(days)), static_cast<int>(days));
	}

	std::optional<ChallengeRun> bestRun(const Challenge& challenge)
	{
		const auto runs = Challenges::history().runs(challenge.id);
		if (runs.empty() || !runs.front().counts())   // they are sorted
			return std::nullopt;
		return runs.front();
	}
}   // namespace

void GuiChallenges::show(Window* window)
{
	if (!Challenges::hasServer())
	{
		window->pushGui(new GuiChallenges(window, Challenges::load()));
		return;
	}

	window->pushGui(new GuiLoading<Challenges::List>(window, _("PLEASE WAIT"), [](IGuiLoadingHandler*)
	    { return Challenges::load(); }, [window](const Challenges::List& list)
	    { window->pushGui(new GuiChallenges(window, list)); }));
}

GuiChallenges::GuiChallenges(Window* window, const Challenges::List& list) : GuiSettings(window, _("CHALLENGES"))
{
	if (!list.error.empty())
		setSubTitle(_("The server does not answer") + ": " + list.error);
	else if (list.challenges.empty())
		setSubTitle(_("There is no challenge. Put definitions in this folder, or choose a server in the game settings:") + "\n" + Challenges::folder());

	std::optional<Challenge::State> group;
	for (const auto& challenge : list.challenges)
	{
		int64_t days = 0;
		const Challenge::State state = challenge->state(days);
		if (group != state)
		{
			group = state;
			const std::string title = state == Challenge::State::Running ? _("IN PROGRESS") : (state == Challenge::State::Coming ? _("COMING SOON") : _("OVER"));
			mMenu.addGroup(title, true);   // even if the theme hides the groups
		}

		const auto best = bestRun(*challenge);
		addWithDescription(challenge->name, systemName(*challenge) + " - " + describePeriod(*challenge),
		    makeText(mWindow, best ? std::to_string(best->score) : ""), [this, challenge]
		    { GuiChallenge::show(mWindow, challenge); });
	}
}

void GuiChallenge::show(Window* window, const std::shared_ptr<const Challenge>& challenge, const std::string& news)
{
	if (!challenge->fromServer)
	{
		window->pushGui(new GuiChallenge(window, challenge, {}, news));
		return;
	}

	window->pushGui(new GuiLoading<Challenges::Ranking>(window, _("PLEASE WAIT"), [challenge](IGuiLoadingHandler*)
	    { return Challenges::synchronize(*challenge); }, [window, challenge, news](const Challenges::Ranking& ranking)
	    { window->pushGui(new GuiChallenge(window, challenge, ranking, news)); }));
}

std::string GuiChallenge::describe(const EsChallengeSession& session)
{
	if (!session.readable)
		return _("The score could not be read: the core does not give the memory of this game.");
	if (!session.saved)
		return _("Your score could not be saved: check the free space.");
	if (session.valid > 0)
		return Utils::String::format(_("Your score: %s").c_str(), std::to_string(session.best).c_str());
	if (session.runs > 0)
		return _("This game does not count: it was continued, or its settings were not the right ones.");
	return _("No score this time.");
}

GuiChallenge::GuiChallenge(Window* window, const std::shared_ptr<const Challenge>& challenge, const Challenges::Ranking& ranking, const std::string& news)
    : GuiSettings(window, challenge->name), mChallenge(challenge), mRanking(ranking)
{
	std::vector<std::string> lines;
	for (const std::string& line : { news, challenge->description, systemName(*challenge) + " - " + describePeriod(*challenge) })
		if (!line.empty())
			lines.push_back(line);
	setSubTitle(Utils::String::join(lines, "\n"));

	addPlay();
	addRuns();
	if (challenge->fromServer)
		addRanking();
}

void GuiChallenge::addPlay()
{
	int64_t days = 0;
	if (mChallenge->state(days) != Challenge::State::Running)
		return;

	if (FileData* game = Challenges::findGame(*mChallenge))
	{
		addWithDescription(_("PLAY"), _("One credit, without save states, cheats or rewind."), nullptr, [this, game]
		    { play(game); });
		return;
	}

	const auto games = mChallenge->games();
	addWithDescription(_("YOU DO NOT HAVE THIS GAME"), systemName(*mChallenge) + ": " + games.front(), nullptr);
}

void GuiChallenge::addRuns()
{
	mMenu.addGroup(_("MY SCORES"), true);   // even if the theme hides the groups

	const auto runs = Challenges::history().runs(mChallenge->id);
	if (runs.empty())
		addEntry(_("NONE YET"));

	for (size_t i = 0; i < std::min(runs.size(), MAX_RUNS); i++)
	{
		const ChallengeRun& run = runs[i];
		std::string details = Utils::Time::timeToString(run.time, Utils::Time::getSystemDateFormat(true)) + " - " + Utils::Time::secondsToString(run.seconds);
		if (run.finished)
			details += " - " + _("Game finished");
		if (run.refused == "continue")
			details += " - " + _("Does not count: continued");
		else if (!run.counts())
			details += " - " + _("Does not count: wrong settings");
		else if (run.sent)
			details += " - " + _("Sent");

		addWithDescription(std::to_string(run.score), details, nullptr);
	}
}

void GuiChallenge::addRanking()
{
	mMenu.addGroup(_("RANKING"), true);   // even if the theme hides the groups

	if (!mRanking.error.empty())
		addWithDescription(_("AN ERROR OCCURRED"), mRanking.error, nullptr);
	else if (mRanking.scores.empty())
		addEntry(_("NONE YET"));

	int64_t rank = 0;
	for (size_t i = 0; i < std::min(mRanking.scores.size(), MAX_SCORES); i++)
	{
		const ChallengeScore& score = mRanking.scores[i];
		if (i == 0 || score.score != mRanking.scores[i - 1].score)   // the same score has the same rank
			rank = static_cast<int64_t>(i) + 1;
		addWithLabel(std::to_string(rank) + ". " + score.player, makeText(mWindow, std::to_string(score.score)));
	}
}

void GuiChallenge::play(FileData* game)
{
	LaunchGameOptions options;
	options.challenge = mChallenge;
	options.versionSelected = true;
	for (const ChallengeScore& score : mRanking.scores)
		options.challengeScores.push_back(score.score);
	if (options.challengeScores.empty())
		if (const auto best = bestRun(*mChallenge))
			options.challengeScores.push_back(best->score);

	Window* window = mWindow;
	const auto challenge = mChallenge;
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

GuiChallengesSettings::GuiChallengesSettings(Window* window) : GuiSettings(window, _("CHALLENGES SETTINGS"))
{
	addSwitch(_("SHOW CHALLENGES IN MAIN MENU"), "ChallengesMenuitem", true);

	addGroup(_("SERVER"));
	addInputTextConfigRow(_("SERVER ADDRESS"), Challenges::CONF_URL, false);
	addInputTextConfigRow(_("PLAYER NAME"), Challenges::CONF_PLAYER, false);
	addInputTextConfigRow(_("ACCESS KEY"), Challenges::CONF_TOKEN, true);

	addSaveFunc([window]
	    {
		    const std::string url = SystemConf::getInstance()->get(Challenges::CONF_URL);
		    if (!Utils::String::trim(url).empty() && ChallengeServer::normalizeUrl(url).empty())
			    window->pushGui(new GuiMsgBox(window, _("The address of the server must start with https:// or http://"), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR)); });
}
