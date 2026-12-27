#include "guis/GuiChallenge.h"

#include "LocaleES.h"
#include "components/TextComponent.h"
#include "guis/GuiChallengeText.h"
#include "utils/TimeUtil.h"

#include <algorithm>

// The scores of the page of a challenge: the ones of the player, and the ranking
namespace
{
	constexpr size_t MAX_RUNS = 10;
	constexpr size_t MAX_SCORES = 100;

	// When it was played, for how long, and why it does not count
	std::string describeRun(const ChallengeRun& run)
	{
		std::string details = Utils::Time::timeToString(run.time, Utils::Time::getSystemDateFormat(true)) + " - " + Utils::Time::secondsToString(run.seconds);
		if (run.finished)
			details += " - " + _("Game finished");
		if (run.refused == "continue")
			details += " - " + _("Does not count: continued");
		else if (!run.counts())
			details += " - " + _("Does not count: wrong settings");
		else if (run.sent)
			details += " - " + _("Sent");
		return details;
	}
}   // namespace

void GuiChallenge::addRuns()
{
	mMenu.addGroup(_("MY SCORES"), true);   // even if the theme hides the groups

	const auto runs = Challenges::history().runs(mChallenge->id, mChallenge->isTimed);
	if (runs.empty())
		addEntry(_("NONE YET"));

	for (size_t i = 0; i < std::min(runs.size(), MAX_RUNS); i++)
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
	for (size_t i = 0; i < std::min(mRanking.scores.size(), MAX_SCORES); i++)
	{
		const ChallengeScore& score = mRanking.scores[i];
		if (mChallenge->source == Challenge::Source::Official || i == 0 || score.score != mRanking.scores[i - 1].score)   // see GuiOnlineChallengesRanking.cpp
			rank = static_cast<int64_t>(i) + 1;
		addWithLabel(std::to_string(rank) + ". " + score.player, GuiChallengeText::makeText(mWindow, mChallenge->show(score.score)));
	}
}
