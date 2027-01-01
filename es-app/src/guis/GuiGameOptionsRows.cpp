// The entries of the menu, that Rust chooses (rust/es-utils/src/option_menus/game.rs).
#include "guis/GuiGameOptions.h"

#include "es_rust_option_menus.h"
#include "guis/GameActions.h"
#include "guis/SettingsRow.h"

#include <algorithm>
#include <map>

namespace
{
	// The entries that only need the game
	struct Link
	{
		EsMenuAction action;
		void (*open)(Window* window, FileData* game);
	};
	constexpr Link LINKS[] = {
		{ EsMenuAction::Manual, GameActions::openManual },
		{ EsMenuAction::Magazine, GameActions::openMagazine },
		{ EsMenuAction::Map, GameActions::openMap },
		{ EsMenuAction::Video, GameActions::openVideo },
		{ EsMenuAction::Medias, GameActions::openMedias },
		{ EsMenuAction::SaveStates, GameActions::openSaveStates },
		{ EsMenuAction::Launch, GameActions::launchGame },
		{ EsMenuAction::Netplay, GameActions::openNetplay },
		{ EsMenuAction::Similar, GameActions::findSimilarGames },
		{ EsMenuAction::Scrape, GameActions::scrape },
		{ EsMenuAction::EditKeys, GameActions::editKeys },
		{ EsMenuAction::ViewKeys, GameActions::viewKeys },
		{ EsMenuAction::Advanced, GameActions::openAdvancedOptions },
	};
}   // namespace

void GuiGameOptions::addEntries()
{
	es_option_menu(EsOptionMenu::Game, facts(), this, [](void* context, const EsMenuEntry* entry)
	    { static_cast<GuiGameOptions*>(context)->addMenuEntry(*entry); });
}

void GuiGameOptions::addMenuEntry(const EsMenuEntry& entry)
{
	if (entry.kind == EsMenuEntryKind::Group)
		mMenu.addGroup(settingsRowText(entry.label));
	else if (entry.kind == EsMenuEntryKind::Own)
		follow(entry.action);
	else
		mMenu.addEntry(settingsRowText(entry.label), false, [this, action = entry.action]
		    { follow(action); });
	mHasAdvancedGameOptions |= entry.action == EsMenuAction::Advanced;   // the X button opens them too
}

// What an entry does, or the rows that are made here
void GuiGameOptions::follow(EsMenuAction action)
{
	static const std::map<EsMenuAction, void (GuiGameOptions::*)()> OWN = {
		{ EsMenuAction::Achievements, &GuiGameOptions::addAchievements },
		{ EsMenuAction::Download, &GuiGameOptions::download },
		{ EsMenuAction::Delete, &GuiGameOptions::askToDelete },
		{ EsMenuAction::WriteTag, &GuiGameOptions::writeTag },
		{ EsMenuAction::Collections, &GuiGameOptions::addCollections },
		{ EsMenuAction::DeleteCollection, &GuiGameOptions::deleteCollection },
		{ EsMenuAction::MetaData, &GuiGameOptions::openMetaDataEd },
	};

	if (const auto own = OWN.find(action); own != OWN.cend())
		return (this->*own->second)();

	const auto link = std::find_if(std::cbegin(LINKS), std::cend(LINKS), [action](const Link& link)
	    { return link.action == action; });
	if (link == std::cend(LINKS))
		return;
	link->open(mWindow, mGame);
	close();
}
