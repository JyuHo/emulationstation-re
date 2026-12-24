#include "guis/GuiOnlineProfile.h"

#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"

#include <algorithm>

namespace
{
	constexpr int COLUMNS = 4;
}   // namespace

GuiOnlineProfile::GuiOnlineProfile(Window* window, const std::function<void()>& saved)
    : OnlinePage(window), mIsNew(!OnlineProfile::load()), mSaved(saved), mAvatars(OnlineProfile::avatars()),
      mDraft(OnlineProfile::load().value_or(OnlineProfile::create())), mPlace(mDraft.name.empty() ? Place::Name : Place::Avatars)
{
}

void GuiOnlineProfile::move(int x, int y)
{
	switch (mPlace)
	{
	case Place::Name:
		if (x > 0)
			mPlace = Place::Avatars;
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
		mPlace = Place::Name;
	else if (next >= static_cast<int>(OnlineProfile::colorCount()))
		mPlace = Place::Save;
	else
		mDraft.color = static_cast<size_t>(next);
}

void GuiOnlineProfile::choose()
{
	switch (mPlace)
	{
	case Place::Name:
		typeName();
		break;
	case Place::Avatars:
		mPlace = Place::Colors;
		break;
	case Place::Colors:
		mPlace = Place::Save;
		break;
	case Place::Save:
		save();
		break;
	}
}

bool GuiOnlineProfile::press(InputConfig* config, Input input)
{
	if (!config->isMappedTo("y", input))
		return false;
	typeName();
	return true;
}

void GuiOnlineProfile::typeName()
{
	const auto typed = [this](const std::string& text)
	{
		mDraft.name = OnlineProfile::cleanName(text);
		if (!mDraft.name.empty())
			mPlace = Place::Avatars;
	};
	if (Settings::getInstance()->getBool("UseOSK"))
		mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("YOUR NAME"), mDraft.name, typed, false));
	else
		mWindow->pushGui(new GuiTextEditPopup(mWindow, _("YOUR NAME"), mDraft.name, typed, false));
}

void GuiOnlineProfile::save()
{
	if (mDraft.name.empty())
	{
		mPlace = Place::Name;
		mWindow->pushGui(new GuiMsgBox(mWindow, _("CHOOSE A NAME FIRST: 3 TO 12 LETTERS OR DIGITS."), _("OK")));
		return;
	}
	mDraft.save();
	const auto saved = mSaved;
	delete this;
	saved();
}

std::vector<HelpPrompt> GuiOnlineProfile::getHelpPrompts()
{
	auto prompts = OnlinePage::getHelpPrompts();
	prompts.emplace_back("y", _("CHANGE THE NAME"), [this]
	    { typeName(); });
	return prompts;
}
