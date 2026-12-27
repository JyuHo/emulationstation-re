// The entries of the menu, that Rust chooses (rust/es-utils/src/option_menus/list.rs).
#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "es_rust_option_menus.h"
#include "guis/GuiMenu.h"
#include "guis/SettingsRow.h"

void GuiGamelistOptions::addEntries()
{
	es_option_menu(EsOptionMenu::List, facts(), this, [](void* context, const EsMenuEntry* entry)
	    { static_cast<GuiGamelistOptions*>(context)->addMenuEntry(*entry); });
}

void GuiGamelistOptions::addMenuEntry(const EsMenuEntry& entry)
{
	struct Link
	{
		EsMenuAction action;
		void (*open)(GuiGamelistOptions& menu);
	};
	static const Link LINKS[] = {
		{ EsMenuAction::ResetFilters, [](GuiGamelistOptions& menu)
		    { menu.resetFilters(); } },
		{ EsMenuAction::TextFilter, [](GuiGamelistOptions& menu)
		    { menu.addTextFilterToMenu(); } },
		{ EsMenuAction::Filters, [](GuiGamelistOptions& menu)
		    { menu.addFilters(); } },
		{ EsMenuAction::RandomGame, [](GuiGamelistOptions& menu)
		    { menu.selectRandomGame(); } },
		{ EsMenuAction::Letters, [](GuiGamelistOptions& menu)
		    { menu.addJumpToLetterRow(); } },
		{ EsMenuAction::Sort, [](GuiGamelistOptions& menu)
		    { menu.addSortRow(); } },
		{ EsMenuAction::CollectionFilters, [](GuiGamelistOptions& menu)
		    { menu.addCollectionFilters(); } },
		{ EsMenuAction::DeleteCollection, [](GuiGamelistOptions& menu)
		    { menu.deleteCollection(); } },
		{ EsMenuAction::CreateCollection, [](GuiGamelistOptions& menu)
		    { menu.createNewCollectionFilter(); } },
		{ EsMenuAction::ViewStyle, [](GuiGamelistOptions& menu)
		    { menu.mMenu.addWithLabel(_("GAMELIST VIEW STYLE"), menu.mViewMode); } },
		{ EsMenuAction::Customize, [](GuiGamelistOptions& menu)
		    { GuiMenu::openThemeConfiguration(menu.mWindow, &menu, nullptr, menu.mSystem->getThemeFolder()); } },
		{ EsMenuAction::ViewKeys, [](GuiGamelistOptions& menu)
		    { GuiMenu::editKeyboardMappings(menu.mWindow, menu.mCursor, false); } },
		{ EsMenuAction::ViewSystemKeys, [](GuiGamelistOptions& menu)
		    { GuiMenu::editKeyboardMappings(menu.mWindow, menu.mCursor->getSourceFileData()->getSystem(), false); } },
		{ EsMenuAction::Advanced, [](GuiGamelistOptions& menu)
		    { GuiMenu::popSystemConfigurationGui(menu.mWindow, menu.getOptionsSystem()); } },
	};

	if (entry.kind == EsMenuEntryKind::Group)
		mMenu.addGroup(settingsRowText(entry.label));

	for (const auto& link : LINKS)
	{
		if (link.action != entry.action)
			continue;
		if (entry.kind == EsMenuEntryKind::Own)
			link.open(*this);
		else
			mMenu.addEntry(settingsRowText(entry.label), entry.kind == EsMenuEntryKind::Page, [this, open = link.open]
			    { open(*this); });
	}
}
