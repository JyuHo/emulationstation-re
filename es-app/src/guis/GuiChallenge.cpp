#include "guis/GuiChallenge.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust.h"
#include "es_rust_ui_more.h"
#include "guis/GuiChallengeText.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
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
	const EsChallengeSessionResult result = es_challenge_session_text(session.readable, session.saved, session.valid, session.runs, challenge.isTimed, session.best);
	if (result.kind == EsChallengeSessionText::NotReadable)
		return _("The score could not be read: the core does not give the memory of this game.");
	if (result.kind == EsChallengeSessionText::NotSaved)
		return _("Your score could not be saved: check the free space.");
	if (result.kind == EsChallengeSessionText::Score)
		return Utils::String::format((result.timed ? _("Your time: %s") : _("Your score: %s")).c_str(), challenge.show(result.score).c_str());
	if (result.kind == EsChallengeSessionText::DoesNotCount)
		return _("This game does not count: it was continued, or its settings were not the right ones.");
	return result.kind == EsChallengeSessionText::NoTime ? _("No time: only a finished race counts.") : _("No score this time.");
}

GuiChallenge::GuiChallenge(Window* window, const std::shared_ptr<const Challenge>& challenge, const Challenges::Ranking& ranking, const std::string& news)
    // "F-Zero, Big Blue" is too long for a title, and the rules below tell the course
    : GuiSettings(window, Utils::RustText::text(es_challenge_title(Utils::RustText::view(challenge->name)))), mChallenge(challenge), mRanking(ranking)
{
	const std::string rules = GuiChallengeText::rules(*challenge), describe = GuiChallengeText::describe(*challenge);
	std::string subtitle;
	es_challenge_subtitle(Utils::RustText::view(news), Utils::RustText::view(rules), Utils::RustText::view(describe), &subtitle, Utils::RustText::append);
	setSubTitle(subtitle);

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
		addWithDescription(_("PLAY"), settingsRowText(es_challenge_play_description(mChallenge->isTimed)), nullptr, [this, game]
		    { play(mWindow, mChallenge, game, mRanking); });
		return;
	}

	const auto games = mChallenge->games();
	const std::string systemName = GuiChallengeText::systemName(*mChallenge);
	std::string description;
	es_challenge_missing_game(Utils::RustText::view(systemName), Utils::RustText::view(games.front()), &description, Utils::RustText::append);
	addWithDescription(_("YOU DO NOT HAVE THIS GAME"), description, nullptr);
}

void GuiChallenge::play(Window* window, const std::shared_ptr<const Challenge>& challenge, FileData* game, const Challenges::Ranking& ranking)
{
	LaunchGameOptions options;
	options.challenge = challenge;
	options.versionSelected = true;
	const auto best = ranking.scores.empty() ? GuiChallengeText::bestRun(*challenge) : std::nullopt;
	auto rankingScores = const_cast<std::vector<ChallengeScore>*>(&ranking.scores);
	es_challenge_launch_scores(ranking.scores.size(), rankingScores, [](void* out, size_t index)
	    { return static_cast<const std::vector<ChallengeScore>*>(out)->at(index).score; }, best.has_value(), best ? best->score : 0, &options.challengeScores, [](void* out, int64_t score)
	    { static_cast<std::vector<int64_t>*>(out)->push_back(score); });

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
