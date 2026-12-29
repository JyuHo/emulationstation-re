#include "guis/GuiOnlineProfile.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust_online_pages.h"
#include "guis/GuiOnlineKey.h"
#include "online/OnlineAvatar.h"

GuiOnlineProfile::GuiOnlineProfile(Window* window, const std::function<void()>& saved)
    : OnlinePage(window), mIsNew(!OnlineProfile::load()), mSaved(saved), mAvatars(OnlineAvatar::labels()),
      mDraft(OnlineProfile::load().value_or(OnlineProfile::create())),
      mPlace(static_cast<Place>(static_cast<int>(es_online_profile_initial_place(mDraft.name.empty()))))
{
}

void GuiOnlineProfile::choose()
{
	switch (es_online_profile_choose(static_cast<EsOnlineProfilePlace>(static_cast<int>(mPlace))))
	{
	case EsOnlineProfileChoice::TypeName:
		typeName();
		break;
	case EsOnlineProfileChoice::OpenKey:
		openKey();
		break;
	case EsOnlineProfileChoice::Colors:
		mPlace = Place::Colors;
		break;
	case EsOnlineProfileChoice::SavePlace:
		mPlace = Place::Save;
		break;
	case EsOnlineProfileChoice::Save:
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

std::vector<HelpPrompt> GuiOnlineProfile::getHelpPrompts()
{
	auto prompts = OnlinePage::getHelpPrompts();
	prompts.emplace_back("y", _("CHANGE THE NAME"), [this]
	    { typeName(); });
	return prompts;
}
