#include "guis/GuiOnlineProfile.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiOnlineKey.h"
#include "online/OnlineAvatar.h"
#include "online/OnlineKeyboard.h"

GuiOnlineProfile::GuiOnlineProfile(Window* window, const std::function<void()>& saved)
    : OnlinePage(window), mIsNew(!OnlineProfile::load()), mSaved(saved), mAvatars(OnlineAvatar::labels()),
      mDraft(OnlineProfile::load().value_or(OnlineProfile::create())), mPlace(mDraft.name.empty() ? Place::Name : Place::Avatars)
{
}

void GuiOnlineProfile::choose()
{
	switch (mPlace)
	{
	case Place::Name:
		typeName();
		break;
	case Place::Key:
		openKey();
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
	OnlineKeyboard::ask(mWindow, _("YOUR NAME"), mDraft.name, typed);
}

// With another key, the friend code changes. Without a profile anymore, the page has nothing to show.
void GuiOnlineProfile::openKey()
{
	mWindow->pushGui(new GuiOnlineKey(mWindow, [this]
	    {
		    mDraft.friendCode = OnlineProfile::create().friendCode;
		    if (mIsNew || OnlineProfile::load())
			    return;
		    const auto saved = mSaved;
		    delete this;
		    saved(); }));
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
