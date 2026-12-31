#include "guis/GuiOnlineChallenges.h"

#include "FileData.h"
#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "guis/GuiChallengeText.h"

// How the page of the challenges looks
void GuiOnlineChallenges::draw(OnlineCanvas& canvas)
{
	drawHeader(canvas, _("CHALLENGES"));
	if (mList.challenges.empty())
	{
		const std::string text = mList.error.empty()
		    ? _("There is no challenge. Put definitions in this folder, or choose a server in the game settings:") + "\n" + Challenges::folder()
		    : _("The server does not answer") + ": " + mList.error;
		canvas.sprite(":/online/trophy.png", { 760, 240, 400, 300 }, false, 0x3A3D49FF);
		canvas.paragraph(text, { 460, 600, 1000, 300 }, { 34, OnlineColor::LIGHT, ALIGN_CENTER });
		return;
	}
	drawFilter(canvas, mFilter);
	drawChallenge(canvas, *mList.challenges[mCursor]);
	drawRows(canvas);
	drawResults(canvas);
}

void GuiOnlineChallenges::drawChallenge(OnlineCanvas& canvas, const Challenge& challenge)
{
	const OnlineArea area = { 80, 170, 640, 744 };
	const float left = area.x + 40;
	const float width = area.w - 80;
	canvas.card(area, OnlineColor::CARD);
	const OnlineArea art = { left, area.y + 40, width, 300 };
	canvas.fill(art, OnlineColor::AMBER);
	if (mDetails.game == nullptr || !canvas.picture(mDetails.game->getImagePath(), art))
		canvas.sprite(":/online/trophy.png", art.inside(30), false, 0x4A3A1CFF);

	float top = art.y + art.h + 22;
	top += canvas.paragraph(challenge.name, { left, top, width, 110 }, { 44, OnlineColor::LIGHT, ALIGN_LEFT, true }) + 6;
	top += canvas.paragraph(GuiChallengeText::rules(challenge), { left, top, width, 80 }, { 29, OnlineColor::LIGHT }) + 6;
	canvas.text(GuiChallengeText::describe(challenge), { left, top, width, 40 }, { 28, OnlineColor::GREY });

	const EsOnlineChallengeButton state = es_online_challenge_button(mDetails.game != nullptr, mDetails.isRunning);
	const bool canPlay = state == EsOnlineChallengeButton::Play;
	const OnlineArea button = { left, area.y + area.h - 116, width, 84 };
	canvas.card(button, canPlay ? OnlineColor::AMBER : OnlineColor::BUTTON, 14);
	const std::string label = state == EsOnlineChallengeButton::MissingGame ? _("YOU DO NOT HAVE THIS GAME") : (canPlay ? _("PLAY") : _("OVER"));
	canvas.text(label, button.inside(14), { 36, canPlay ? OnlineColor::GROUND : OnlineColor::GREY, ALIGN_CENTER, true });
	onClick(button, [this]
	    { choose(); });
}
