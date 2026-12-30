#include "guis/GuiOnlineOpponent.h"

#include "LocaleES.h"
#include "es_rust_online_versus.h"
#include "guis/SettingsRow.h"
#include "online/OnlineAvatar.h"

// How the page looks: both players face to face, then the question below them
void GuiOnlineOpponent::draw(OnlineCanvas& canvas)
{
	drawSides(canvas);
	drawQuestion(canvas);
}

void GuiOnlineOpponent::drawSides(OnlineCanvas& canvas) const
{
	const OnlineArea screen = canvas.screen();
	const OnlineArea field = { screen.x, 170, screen.w, 620 };
	const bool isCoop = mSearch->versus()->isCoop;
	const std::string sign = isCoop ? "+" : "VS";
	canvas.fill(field, isCoop ? 0x1C7F70FF : 0xA92A35FF);
	canvas.slope(field, 1080, 880, OnlineColor::GROUND);
	canvas.slope(field, 1100, 900, 0x2F4AA8FF);
	canvas.stripes(field, 120);
	canvas.sprite(mPlayer.avatarFile(), { 150, 210, 580, 580 });
	const std::string picture = OnlineAvatar::file(mSearch->opponent().avatar);
	const OnlineArea right = { 1190, 210, 580, 580 };
	if (picture.empty())   // without a profile, or with a picture of a newer ES
	{
		canvas.sprite(":/online/boxer.png", right, true, 0x10121CFF);
		canvas.text("?", { 1190, 300, 580, 260 }, { 200, OnlineColor::LIGHT, ALIGN_CENTER, true });
	}
	else
		canvas.sprite(picture, right, true);
	canvas.text(sign, { 769, 370, 400, 220 }, { 180, OnlineColor::GROUND, ALIGN_CENTER, true });
	canvas.text(sign, { 760, 360, 400, 220 }, { 180, OnlineColor::LIGHT, ALIGN_CENTER, true });
	canvas.text(settingsRowText(es_online_opponent_title(isCoop)), { 80, 30, 1760, 120 }, { 88, OnlineColor::AMBER, ALIGN_CENTER, true });
}
