#include "guis/GuiOnlineProfile.h"

#include "es_rust_online_pages.h"

void GuiOnlineProfile::move(int x, int y)
{
	const EsOnlineProfileMove moved = es_online_profile_move(static_cast<EsOnlineProfilePlace>(static_cast<int>(mPlace)), mDraft.avatar, mDraft.color, x, y, mAvatars.size(), OnlineProfile::colorCount());
	mPlace = static_cast<Place>(static_cast<int>(moved.place));
	mDraft.avatar = moved.avatar;
	mDraft.color = moved.color;
}
