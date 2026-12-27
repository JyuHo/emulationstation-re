#include "guis/GuiOnlineChallenges.h"

#include "LocaleES.h"

#include <algorithm>

// How the right side of the page of a challenge looks: the best scores, then what the player did
void GuiOnlineChallenges::drawRows(OnlineCanvas& canvas) const
{
	constexpr size_t most = 6;
	const OnlineArea area = { 750, 170, 1090, 500 };
	const float left = area.x + 40;
	canvas.card(area, OnlineColor::CARD);
	canvas.text(mDetails.isRanking ? _("Ranking") : _("My scores"), { left, area.y + 24, 600, 60 }, { 42, OnlineColor::LIGHT, ALIGN_LEFT, true });
	if (mDetails.rows.empty())
	{
		canvas.text(mDetails.ranking.error.empty() ? _("Nothing yet") : mDetails.ranking.error, { left, area.y + 100, area.w - 80, 50 }, { 31, OnlineColor::GREY });
		return;
	}

	// the player is always there: on the last line when they are further
	const auto player = std::ranges::find_if(mDetails.rows, &Row::isPlayer);
	const auto place = static_cast<size_t>(player - mDetails.rows.cbegin());
	for (size_t i = 0; i < std::min(most, mDetails.rows.size()); i++)
	{
		const bool isLast = i == most - 1 && place < mDetails.rows.size() && place > i;
		const Row& row = isLast ? *player : mDetails.rows[i];
		const OnlineArea line = { left, area.y + 96 + static_cast<float>(i) * 64, area.w - 80, 58 };
		if (row.isPlayer)
			canvas.fill(line, OnlineColor::AMBER);
		const unsigned int color = row.isPlayer ? OnlineColor::GROUND : OnlineColor::LIGHT;
		canvas.text(row.rank, { line.x + 16, line.y, 90, line.h }, { 32, color, ALIGN_LEFT, true });
		canvas.text(row.name, { line.x + 116, line.y, 560, line.h }, { 32, color, ALIGN_LEFT, true });
		canvas.text(row.score, { line.x + 690, line.y, 304, line.h }, { 34, color, ALIGN_RIGHT, true });
	}
}

void GuiOnlineChallenges::drawResults(OnlineCanvas& canvas) const
{
	const OnlineArea area = { 750, 694, 1090, 220 };
	canvas.card(area, OnlineColor::CARD);
	// they are sorted: the ones that do not count are the last
	const bool hasScore = !mDetails.runs.empty() && mDetails.runs.front().counts();
	const Challenge& challenge = *mList.challenges[mCursor];
	const std::vector<std::pair<std::string, std::string>> results = {
		{ challenge.isTimed ? _("My best time") : _("My best score"), hasScore ? challenge.show(mDetails.runs.front().score) : "-" },
		{ _("My rank"), mDetails.rank.empty() ? "-" : mDetails.rank },
		{ _("My games"), std::to_string(mDetails.runs.size()) },
	};
	float left = area.x + 40;
	for (const auto& [name, value] : results)
	{
		canvas.text(name, { left, area.y + 40, 300, 42 }, { 30, OnlineColor::GREY });
		canvas.text(value, { left, area.y + 88, 300, 90 }, { 64, OnlineColor::LIGHT, ALIGN_LEFT, true });
		left += 345;
	}
}
