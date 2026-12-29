#include "guis/GuiOnlineProfile.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust_online_pages.h"
#include "guis/GuiMsgBox.h"
#include "guis/SettingsRow.h"
#include "online/OnlineKeyboard.h"
#include "utils/RustText.h"

using Utils::RustText::view;

void GuiOnlineProfile::typeName()
{
	const auto typed = [this](const std::string& text)
	{
		mDraft.name = OnlineProfile::cleanName(text);
		mPlace = static_cast<Place>(static_cast<int>(es_online_profile_after_name(view(mDraft.name), static_cast<EsOnlineProfilePlace>(static_cast<int>(mPlace)))));
	};
	OnlineKeyboard::ask(mWindow, _("YOUR NAME"), mDraft.name, typed);
}

void GuiOnlineProfile::save()
{
	if (!es_online_profile_can_save(view(mDraft.name)))
	{
		mPlace = Place::Name;
		mWindow->pushGui(new GuiMsgBox(mWindow, settingsRowText(es_online_message(EsOnlineMessage::MissingName)), _("OK")));
		return;
	}
	mDraft.save();
	const auto saved = mSaved;
	delete this;
	saved();
}
