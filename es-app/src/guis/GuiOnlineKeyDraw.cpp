#include "guis/GuiOnlineKey.h"

#include "LocaleES.h"
#include "es_rust_ui_more.h"

// How the page of the key looks
void GuiOnlineKey::draw(OnlineCanvas& canvas)
{
	drawHeader(canvas, _("MY KEY"));
	canvas.card({ 80, 160, 1760, 440 }, OnlineColor::CARD);
	canvas.text(mKey, { 140, 200, 1640, 130 }, { 84, OnlineColor::AMBER, ALIGN_CENTER, true });
	const std::string advice = _("Write it down and keep it secret: who has this key plays in your place.") + "\n" +
	    _("It gives you back your friend code on another computer, or after a new installation.") + "\n" +
	    _("Nobody can find it again for you: there is no e-mail and no password.");
	canvas.paragraph(advice, { 180, 360, 1560, 220 }, { 32, OnlineColor::LIGHT, ALIGN_CENTER });

	for (size_t i = 0; i < mActions.size(); i++)
	{
		const EsOnlineArea placed = es_online_key_action_area(i);
		const OnlineArea area = { placed.x, placed.y, placed.w, placed.h };
		drawAction(canvas, area, mActions[i].name, mActions[i].details, i == mCursor);
		onClick(area, mActions[i].run);
	}
}
