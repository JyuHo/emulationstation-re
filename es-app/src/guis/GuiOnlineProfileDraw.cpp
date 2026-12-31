#include "guis/GuiOnlineProfile.h"

#include "LocaleES.h"
#include "es_rust_ui_more.h"

namespace
{
	OnlineArea toArea(const EsOnlineArea& area)
	{
		return { area.x, area.y, area.w, area.h };
	}
}   // namespace

// How the page of the profile looks
void GuiOnlineProfile::draw(OnlineCanvas& canvas)
{
	canvas.text(mIsNew ? _("CREATE YOUR PROFILE") : _("PROFILE"), { 80, 40, 1700, 80 }, { 52, OnlineColor::LIGHT, ALIGN_LEFT, true });
	drawCard(canvas);
	drawAvatars(canvas);
	drawColors(canvas);

	const OnlineArea save = { 1590, 860, 250, 76 };
	const bool isChosen = mPlace == Place::Save;
	canvas.card(save, isChosen ? OnlineColor::AMBER : OnlineColor::BUTTON, 14);
	canvas.text(_("SAVE"), save.inside(12), { 34, isChosen ? OnlineColor::GROUND : OnlineColor::LIGHT, ALIGN_CENTER, true });
	onClick(save, [this]
	    { this->save(); });
}

void GuiOnlineProfile::drawCard(OnlineCanvas& canvas)
{
	canvas.card({ 80, 150, 600, 786 }, OnlineColor::CARD);
	const OnlineArea picture = { 124, 194, 512, 370 };
	canvas.fill(picture, mDraft.background());
	canvas.sprite(mDraft.avatarFile(), { picture.x, picture.y + 24, picture.w, picture.h - 24 });

	canvas.text(_("Nickname"), { 124, 590, 512, 40 }, { 30, OnlineColor::GREY });
	const OnlineArea name = { 124, 636, 512, 92 };
	canvas.fill(name, mPlace == Place::Name ? OnlineColor::AMBER : OnlineColor::BUTTON);
	canvas.fill(name.inside(4), OnlineColor::GROUND);
	canvas.text(mDraft.name.empty() ? "..." : mDraft.name, { 148, 636, 464, 92 }, { 52, OnlineColor::LIGHT, ALIGN_LEFT, true });
	canvas.text(_("3 to 12 letters or digits"), { 124, 740, 512, 36 }, { 26, OnlineColor::GREY });
	onClick(name, [this]
	    { typeName(); });

	canvas.text(_("Friend code"), { 124, 790, 200, 44 }, { 30, OnlineColor::GREY });
	canvas.text(mDraft.friendCode, { 330, 790, 306, 44 }, { 36, OnlineColor::LIGHT, ALIGN_RIGHT, true });

	const OnlineArea key = { 124, 848, 512, 64 };
	const bool isChosen = mPlace == Place::Key;
	canvas.card(key, isChosen ? OnlineColor::AMBER : OnlineColor::BUTTON, 14);
	canvas.text(_("MY KEY"), key.inside(8), { 32, isChosen ? OnlineColor::GROUND : OnlineColor::LIGHT, ALIGN_CENTER, true });
	onClick(key, [this]
	    { openKey(); });
}

void GuiOnlineProfile::drawAvatars(OnlineCanvas& canvas)
{
	for (size_t i = 0; i < mAvatars.size(); i++)
	{
		const OnlineArea area = toArea(es_online_profile_avatar_area(i));
		const bool isChosen = i == mDraft.avatar;
		const bool isHere = isChosen && mPlace == Place::Avatars;
		canvas.card(area, isHere ? OnlineColor::AMBER : (isChosen ? OnlineColor::LIGHT : OnlineColor::CARD));
		OnlineProfile shown;
		shown.avatar = i;
		canvas.sprite(shown.avatarFile(), toArea(es_online_profile_avatar_sprite(i)));
		canvas.text(mAvatars[i], toArea(es_online_profile_avatar_label(i)), { 28, isChosen ? OnlineColor::GROUND : OnlineColor::LIGHT, ALIGN_CENTER, true });
		onClick(area, [this, i]
		    {
			    mDraft.avatar = i;
			    mPlace = Place::Avatars; });
	}
}

void GuiOnlineProfile::drawColors(OnlineCanvas& canvas)
{
	canvas.text(_("Background"), { 720, 866, 150, 64 }, { 30, OnlineColor::GREY });
	for (size_t i = 0; i < OnlineProfile::colorCount(); i++)
	{
		OnlineProfile shown;
		shown.color = i;
		const bool isChosen = i == mDraft.color;
		const OnlineArea area = toArea(es_online_profile_color_area(i));
		const EsOnlineColorAreas areas = es_online_profile_color_areas(i, isChosen);
		if (isChosen)
			canvas.fill(toArea(areas.frame), mPlace == Place::Colors ? OnlineColor::AMBER : OnlineColor::LIGHT);
		canvas.fill(toArea(areas.inner), shown.background());
		onClick(area, [this, i]
		    {
			    mDraft.color = i;
			    mPlace = Place::Colors; });
	}
}
