#include "es_rust.h"
#include "guis/GuiOnlineRanking.h"

#include "LocaleES.h"
#include "online/OnlineAvatar.h"
#include "utils/StringUtil.h"

#include <algorithm>

// How the page of the ranking looks
namespace
{
	constexpr float TOP = 170;
	constexpr float LINE = 84;
	constexpr float WIDTH = 1096;
	constexpr size_t LINES = 8;

	std::string results(const EsVersusRecord& record)
	{
		return Utils::String::format(_("%i won, %i lost").c_str(), record.won, record.lost);
	}

	void drawLine(OnlineCanvas& canvas, const OnlineArea& area, size_t place, const VersusRanking::Player& player, bool isOwn)
	{
		const unsigned int color = isOwn ? OnlineColor::GROUND : OnlineColor::LIGHT;
		const unsigned int quiet = isOwn ? OnlineColor::GROUND : OnlineColor::GREY;
		canvas.card(area, isOwn ? OnlineColor::AMBER : OnlineColor::CARD, 14);
		canvas.text(std::to_string(place), { area.x + 16, area.y, 80, area.h }, { 34, color, ALIGN_CENTER, true });

		OnlineProfile shown;
		shown.color = std::min(player.color, OnlineProfile::colorCount() - 1);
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
		std::string text = _("Nobody has a place yet: ten matches are needed.");
		if (mRanking->state() != VersusRanking::State::Ready)
			text = mRanking->state() == VersusRanking::State::Asking ? _("PLEASE WAIT") : _("The server does not answer");
		canvas.paragraph(text, { 80, TOP + 280, WIDTH, 160 }, { 34, OnlineColor::GREY, ALIGN_CENTER });
		return;
	}
	const size_t first = std::min(mFirst, players.size() > LINES ? players.size() - LINES : 0);
	for (size_t i = first; i < std::min(players.size(), first + LINES); i++)
		drawLine(canvas, { 80, TOP + static_cast<float>(i - first) * (LINE + 10), WIDTH, LINE }, i + 1, players[i], i + 1 == mRanking->own().place);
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
	if (own.known)
	{
		const std::string place = own.place > 0 ? Utils::String::format(_("PLACE %i").c_str(), own.place)
		                                        : Utils::String::format(ngettext("%i match before a place", "%i matches before a place", own.missing), own.missing);
		canvas.text(place, { left, top, width, 60 }, { 40, OnlineColor::AMBER, ALIGN_LEFT, true });
		canvas.text(Utils::String::format(_("%i points").c_str(), own.record.rating), { left, top + 66, width, 50 }, { 34, OnlineColor::LIGHT });
		canvas.text(results(own.record), { left, top + 116, width, 46 }, { 30, OnlineColor::GREY });
	}
	else if (mRanking->state() == VersusRanking::State::Ready)
		canvas.paragraph(_("You did not play this game for the ranking yet."), { left, top, width, 120 }, { 32, OnlineColor::GREY });

	canvas.paragraph(_("Only quick matches count, between two players who have a profile and do not share the same connection. Leaving after a round loses the match."),
	    { left, area.y + area.h - 300, width, 270 }, { 28, OnlineColor::GREY });
}
