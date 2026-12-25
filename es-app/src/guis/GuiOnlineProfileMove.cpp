#include "guis/GuiOnlineProfile.h"

// Where the directions go: the card on the left, the avatars, then the colours and the button below them
namespace
{
	constexpr int COLUMNS = 4;
}   // namespace

void GuiOnlineProfile::move(int x, int y)
{
	switch (mPlace)
	{
	case Place::Name:
	case Place::Key:
		if (x > 0)
			mPlace = mPlace == Place::Key ? Place::Colors : Place::Avatars;
		else if (y != 0)
			mPlace = y > 0 ? Place::Key : Place::Name;
		break;
	case Place::Avatars:
		moveInAvatars(x, y);
		break;
	case Place::Colors:
		moveInColors(x, y);
		break;
	case Place::Save:
		if (x < 0)
			mPlace = Place::Colors;
		else if (y < 0)
			mPlace = Place::Avatars;
		break;
	}
}

// What the cursor is on is the choice: the player sees it at once
void GuiOnlineProfile::moveInAvatars(int x, int y)
{
	const auto place = static_cast<int>(mDraft.avatar);
	const auto count = static_cast<int>(mAvatars.size());
	const int column = place % COLUMNS + x;
	const int next = place + x + y * COLUMNS;
	if (column < 0)
		mPlace = Place::Name;
	else if (next >= count && y > 0)
		mPlace = Place::Colors;
	else if (column < COLUMNS && next >= 0 && next < count)
		mDraft.avatar = static_cast<size_t>(next);
}

void GuiOnlineProfile::moveInColors(int x, int y)
{
	const int next = static_cast<int>(mDraft.color) + x;
	if (y < 0)
		mPlace = Place::Avatars;
	else if (next < 0)
		mPlace = Place::Key;
	else if (next >= static_cast<int>(OnlineProfile::colorCount()))
		mPlace = Place::Save;
	else
		mDraft.color = static_cast<size_t>(next);
}
