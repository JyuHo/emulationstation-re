#include "guis/GuiOnlineKey.h"

#include "Window.h"
#include "es_rust_online_pages.h"
#include "guis/SettingsRow.h"
#include "online/OnlineKey.h"

GuiOnlineKey::GuiOnlineKey(Window* window, const std::function<void()>& changed)
    : OnlinePage(window), mChanged(changed), mKey(OnlineKey::own())
{
	es_online_key_actions(OnlineProfile::load().has_value(), this, [](void* out, const EsOnlineKeyAction* action)
	    {
		    auto* page = static_cast<GuiOnlineKey*>(out);
		    const std::string name = settingsRowText(action->name);
		    const std::string details = settingsRowText(action->details);
		    switch (action->kind)
		    {
		    case EsOnlineKeyActionKind::Type:
			    page->mActions.push_back({ name, details, [page]
			        { page->typeKey(); } });
			    break;
		    case EsOnlineKeyActionKind::Replace:
			    page->mActions.push_back({ name, details, [page]
			        { page->askToReplace(); } });
			    break;
		    case EsOnlineKeyActionKind::Delete:
			    page->mActions.push_back({ name, details, [page]
			        { page->askToDelete(); } });
			    break;
		    } });
}

void GuiOnlineKey::move(int x, int y)
{
	mCursor = es_online_key_move(mCursor, y, mActions.size());
}
