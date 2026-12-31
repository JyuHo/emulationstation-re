#include "guis/GuiOnlineChallenges.h"

#include "LocaleES.h"
#include "es_rust_online_versus.h"
#include "es_rust_ui_more.h"

#include <algorithm>
#include <cstdint>
#include <vector>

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
	std::vector<uint8_t> isPlayer;
	isPlayer.reserve(mDetails.rows.size());
	for (const Row& row : mDetails.rows)
		isPlayer.push_back(row.isPlayer ? 1 : 0);
	std::vector<size_t> visible;
	es_online_challenge_visible(isPlayer.data(), isPlayer.size(), &visible, [](void* out, size_t row)
	    { static_cast<std::vector<size_t>*>(out)->push_back(row); });
	for (size_t i = 0; i < std::min(most, visible.size()); i++)
	{
		const Row& row = mDetails.rows[visible[i]];
		const EsOnlineArea placed = es_online_challenge_row_area(i);
		const OnlineArea line = { placed.x, placed.y, placed.w, placed.h };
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
	const bool hasScore = es_online_challenge_has_score(mDetails.runs.size(), !mDetails.runs.empty() && mDetails.runs.front().counts());
	const Challenge& challenge = *mList.challenges[mCursor];
	const std::vector<std::pair<std::string, std::string>> results = {
		{ challenge.isTimed ? _("My best time") : _("My best score"), hasScore ? challenge.show(mDetails.runs.front().score) : "-" },
		{ _("My rank"), mDetails.rank.empty() ? "-" : mDetails.rank },
		{ _("My games"), std::to_string(mDetails.runs.size()) },
	};
	for (size_t index = 0; index < results.size(); ++index)
	{
		const auto& [name, value] = results[index];
		const float left = es_online_challenge_result_x(index);
		canvas.text(name, { left, area.y + 40, 300, 42 }, { 30, OnlineColor::GREY });
		canvas.text(value, { left, area.y + 88, 300, 90 }, { 64, OnlineColor::LIGHT, ALIGN_LEFT, true });
	}
}
