#include "es_rust.h"
#include "guis/GuiOnlineRanking.h"

#include "LocaleES.h"
#include "es_rust_online_versus.h"
#include "es_rust_ui_more.h"
#include "guis/SettingsRow.h"
#include "online/OnlineAvatar.h"
#include "utils/StringUtil.h"

#include <algorithm>

// How the page of the ranking looks
namespace
{
	constexpr float TOP = 170;
	constexpr float WIDTH = 1096;
	constexpr size_t LINES = 8;

	OnlineArea toArea(const EsOnlineArea& area)
	{
		return { area.x, area.y, area.w, area.h };
	}

	std::string results(const EsVersusRecord& record)
	{
		const std::string pattern = settingsRowText(es_online_ranking_format(EsOnlineRankingFormat::Results));
		return Utils::String::format(pattern.c_str(), record.won, record.lost);
	}

	void drawLine(OnlineCanvas& canvas, const OnlineArea& area, size_t place, const VersusRanking::Player& player, bool isOwn)
	{
		const unsigned int color = isOwn ? OnlineColor::GROUND : OnlineColor::LIGHT;
		const unsigned int quiet = isOwn ? OnlineColor::GROUND : OnlineColor::GREY;
		canvas.card(area, isOwn ? OnlineColor::AMBER : OnlineColor::CARD, 14);
		canvas.text(std::to_string(place), { area.x + 16, area.y, 80, area.h }, { 34, color, ALIGN_CENTER, true });

		OnlineProfile shown;
		shown.color = es_online_ranking_color(player.color, OnlineProfile::colorCount());
		const OnlineArea picture = { area.x + 112, area.y + 7, area.h - 14, area.h - 14 };
		canvas.fill(picture, shown.background());
		if (const std::string file = OnlineAvatar::file(player.avatar); !file.empty())
			canvas.sprite(file, { picture.x, picture.y + 4, picture.w, picture.h - 4 });

		canvas.text(player.name, { area.x + 206, area.y, 390, area.h }, { 34, color, ALIGN_LEFT, true });
		canvas.text(results(player.record), { area.x + 606, area.y, 310, area.h }, { 28, quiet, ALIGN_RIGHT });
		canvas.text(std::to_string(player.record.rating), { area.x + 936, area.y, 136, area.h }, { 36, color, ALIGN_RIGHT, true });
	}
}   // namespace

void GuiOnlineRanking::draw(OnlineCanvas& canvas)
{
	drawHeader(canvas, _("RANKING"));
	drawPlayers(canvas);
	drawOwn(canvas);
}

void GuiOnlineRanking::drawPlayers(OnlineCanvas& canvas) const
{
	const auto& players = mRanking->players();
	if (players.empty())
	{
		const auto state = static_cast<EsOnlineRankingState>(static_cast<int>(mRanking->state()));
		canvas.paragraph(settingsRowText(es_online_ranking_empty(state)), { 80, TOP + 280, WIDTH, 160 }, { 34, OnlineColor::GREY, ALIGN_CENTER });
		return;
	}
	const size_t first = es_online_ranking_first(players.size(), mFirst);
	for (size_t i = first; i < std::min(players.size(), first + LINES); i++)
		drawLine(canvas, toArea(es_online_ranking_line_area(i - first)), i + 1, players[i], i + 1 == mRanking->own().place);
}

void GuiOnlineRanking::drawOwn(OnlineCanvas& canvas) const
{
	const OnlineArea area = { 1210, TOP, 630, 744 };
	const float left = area.x + 40;
	const float width = area.w - 80;
	canvas.card(area, OnlineColor::CARD);
	float top = area.y + 34;
	top += canvas.paragraph(mGames[mGame]->name, { left, top, width, 120 }, { 46, OnlineColor::LIGHT, ALIGN_LEFT, true }) + 30;

	const EsVersusOwnRank& own = mRanking->own();
	const auto state = static_cast<EsOnlineRankingState>(static_cast<int>(mRanking->state()));
	const EsOnlineRankingOwn ownState = es_online_ranking_own(own.known, state);
	if (ownState == EsOnlineRankingOwn::Known)
	{
		std::string place;
		if (own.place > 0)
		{
			const std::string pattern = settingsRowText(es_online_ranking_format(EsOnlineRankingFormat::Place));
			place = Utils::String::format(pattern.c_str(), own.place);
		}
		else
		{
			const EsOnlineRankingFormat format = es_online_ranking_place_format(own.missing);
			const std::string pattern = settingsRowText(es_online_ranking_format(format));
			place = Utils::String::format(pattern.c_str(), own.missing);
		}
		canvas.text(place, { left, top, width, 60 }, { 40, OnlineColor::AMBER, ALIGN_LEFT, true });
		const std::string pointsPattern = settingsRowText(es_online_ranking_format(EsOnlineRankingFormat::Points));
		canvas.text(Utils::String::format(pointsPattern.c_str(), own.record.rating), { left, top + 66, width, 50 }, { 34, OnlineColor::LIGHT });
		canvas.text(results(own.record), { left, top + 116, width, 46 }, { 30, OnlineColor::GREY });
	}
	else if (ownState == EsOnlineRankingOwn::Unplayed)
		canvas.paragraph(settingsRowText(es_online_ranking_unplayed()), { left, top, width, 120 }, { 32, OnlineColor::GREY });

	canvas.paragraph(settingsRowText(es_online_ranking_rules()), { left, area.y + area.h - 300, width, 270 }, { 28, OnlineColor::GREY });
}
