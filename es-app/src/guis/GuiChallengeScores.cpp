#include "guis/GuiChallenge.h"

#include "LocaleES.h"
#include "components/TextComponent.h"
#include "es_rust_ui_more.h"
#include "es_rust_ui_texts.h"
#include "guis/GuiChallengeText.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

// The scores of the page of a challenge: the ones of the player, and the ranking
namespace
{
	// When it was played, for how long, and why it does not count
	std::string describeRun(const ChallengeRun& run)
	{
		const std::string time = Utils::Time::timeToString(run.time, Utils::Time::getSystemDateFormat(true));
		const std::string seconds = Utils::Time::secondsToString(run.seconds);
		std::string details;
		es_challenge_run_message(Utils::RustText::view(time), Utils::RustText::view(seconds), run.finished, Utils::RustText::view(run.refused), run.sent, &UiTexts::host(), &details, Utils::RustText::append);
		return details;
	}
}   // namespace

void GuiChallenge::addRuns()
{
	mMenu.addGroup(_("MY SCORES"), true);   // even if the theme hides the groups

	const auto runs = Challenges::history().runs(mChallenge->id, mChallenge->isTimed);
	if (runs.empty())
		addEntry(_("NONE YET"));

	const size_t shown = es_challenge_shown_runs(runs.size());
	for (size_t i = 0; i < shown; i++)
		addWithDescription(mChallenge->show(runs[i].score), describeRun(runs[i]), nullptr);
}

void GuiChallenge::addRanking()
{
	mMenu.addGroup(_("RANKING"), true);   // even if the theme hides the groups

	if (!mRanking.error.empty())
		addWithDescription(_("AN ERROR OCCURRED"), mRanking.error, nullptr);
	else if (mRanking.scores.empty())
		addEntry(_("NONE YET"));

	int64_t rank = 0;
	const size_t shown = es_challenge_shown_scores(mRanking.scores.size());
	for (size_t i = 0; i < shown; i++)
	{
		const ChallengeScore& score = mRanking.scores[i];
		const bool hasPrevious = i > 0;
		const int64_t previousScore = hasPrevious ? mRanking.scores[i - 1].score : 0;
		rank = es_challenge_rank(rank, i, score.score, hasPrevious, previousScore, mChallenge->source == Challenge::Source::Official);
		std::string label;
		es_challenge_rank_label(rank, Utils::RustText::view(score.player), &label, Utils::RustText::append);
		addWithLabel(label, GuiChallengeText::makeText(mWindow, mChallenge->show(score.score)));
	}
}
