#include "guis/GuiOnlineChallenges.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiChallenge.h"
#include "guis/GuiLoading.h"

void GuiOnlineChallenges::show(Window* window)
{
	if (!Challenges::hasServer())
	{
		window->pushGui(new GuiOnlineChallenges(window, Challenges::load()));
		return;
	}
	window->pushGui(new GuiLoading<Challenges::List>(window, _("PLEASE WAIT"), [](IGuiLoadingHandler*)
	    { return Challenges::load(); }, [window](const Challenges::List& list)
	    { window->pushGui(new GuiOnlineChallenges(window, list)); }));
}

GuiOnlineChallenges::GuiOnlineChallenges(Window* window, const Challenges::List& list)
    : OnlinePage(window), mList(list)
{
	if (!mList.challenges.empty())
		open(0);
}

void GuiOnlineChallenges::open(size_t index)
{
	mCursor = index;
	const auto& challenge = mList.challenges[index];
	const auto known = mRankings.find(index);
	read(known != mRankings.end() ? known->second : Challenges::Ranking());
	if (!challenge->isRanked() || known != mRankings.end())
		return;

	// once this page is shown, the first time
	mWindow->postToUiThread([this, index, challenge]
	    { mWindow->pushGui(new GuiLoading<Challenges::Ranking>(mWindow, _("PLEASE WAIT"), [challenge](IGuiLoadingHandler*)
		      { return Challenges::synchronize(*challenge); }, [this, index](const Challenges::Ranking& ranking)
		      {
			      mRankings[index] = ranking;
			      read(ranking); })); }, this);
}

void GuiOnlineChallenges::move(int x, int y)
{
	const auto count = static_cast<int>(mList.challenges.size());
	if (count > 1)
		open(static_cast<size_t>((static_cast<int>(mCursor) + x + y + count) % count));
}

void GuiOnlineChallenges::choose()
{
	if (!mList.challenges.empty() && mDetails.isRunning && mDetails.game != nullptr)
		GuiChallenge::play(mWindow, mList.challenges[mCursor], mDetails.game, mDetails.ranking);
}

bool GuiOnlineChallenges::press(InputConfig* config, Input input)
{
	if (!config->isMappedTo("y", input))
		return false;
	showScores();
	return true;
}

void GuiOnlineChallenges::showScores()
{
	if (!mList.challenges.empty())
		GuiChallenge::show(mWindow, mList.challenges[mCursor]);
}

std::vector<HelpPrompt> GuiOnlineChallenges::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = { HelpPrompt(BUTTON_BACK, _("BACK"), [this]
		{ back(); }) };
	if (mList.challenges.empty())
		return prompts;
	prompts.emplace_back(BUTTON_OK, _("PLAY"), [this]
	    { choose(); });
	prompts.emplace_back("y", _("ALL THE SCORES"), [this]
	    { showScores(); });
	if (mList.challenges.size() > 1)
		prompts.emplace_back("left/right", _("OTHER CHALLENGES"));
	return prompts;
}
