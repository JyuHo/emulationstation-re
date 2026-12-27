// The entries of the main menu, that Rust chooses (rust/es-utils/src/option_menus/main.rs).
#include "guis/GuiMenuInternal.h"

#include "es_rust_option_menus.h"
#include "guis/GuiOnlineServices.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

namespace
{
	// ES has these two icons: the other rows must have one too
	std::string entryIcon(const EsMenuEntry& entry)
	{
		const std::string icon = Utils::RustText::text(entry.icon);
		const bool isOwn = entry.action == EsMenuAction::Online || entry.action == EsMenuAction::Services;
		return isOwn ? GuiOnlineServices::icon(icon) : icon;
	}

	void launchKodi(Window* window, GuiComponent* menu)
	{
		delete menu;
		if (!ApiSystem::getInstance()->launchKodi(window))
			LOG(LogWarning) << "Shutdown terminated with non-zero result!";
	}
}   // namespace

void GuiMenu::addEntries()
{
	es_option_menu(EsOptionMenu::Main, facts(), this, [](void* context, const EsMenuEntry* entry)
	    {
		auto menu = static_cast<GuiMenu*>(context);
		menu->addEntry(settingsRowText(entry->label), entry->kind == EsMenuEntryKind::Page, [menu, action = entry->action]
		    { menu->follow(action); }, entryIcon(*entry)); });
}

void GuiMenu::follow(EsMenuAction action)
{
	static const std::map<EsMenuAction, void (*)(GuiMenu& menu)> ACTIONS = {
		{ EsMenuAction::Kodi, [](GuiMenu& menu)
		    { launchKodi(menu.mWindow, &menu); } },
		{ EsMenuAction::OnlineAchievements, [](GuiMenu& menu)
		    { if (menu.checkNetwork())
				    GuiRetroAchievements::show(menu.mWindow); } },
		{ EsMenuAction::Online, [](GuiMenu& menu)
		    { GuiOnline::show(menu.mWindow); } },
		{ EsMenuAction::GameSettings, [](GuiMenu& menu)
		    { menu.openGamesSettings(); } },
		{ EsMenuAction::Interface, [](GuiMenu& menu)
		    { menu.openUISettings(); } },
		{ EsMenuAction::Controllers, [](GuiMenu& menu)
		    { GuiControllersSettings::openControllersSettings(menu.mWindow); } },
		{ EsMenuAction::ConfigureInput, [](GuiMenu& menu)
		    { menu.openConfigInput(); } },
		{ EsMenuAction::Sound, [](GuiMenu& menu)
		    { menu.openSoundSettings(); } },
		{ EsMenuAction::Network, [](GuiMenu& menu)
		    { menu.openNetworkSettings(); } },
		{ EsMenuAction::Services, [](GuiMenu& menu)
		    { menu.mWindow->pushGui(new GuiOnlineServices(menu.mWindow)); } },
		{ EsMenuAction::CollectionSettings, [](GuiMenu& menu)
		    { menu.openCollectionSystemSettings(); } },
		{ EsMenuAction::EmulatorSettings, [](GuiMenu& menu)
		    { menu.openEmulatorSettings(); } },
		{ EsMenuAction::Scraper, [](GuiMenu& menu)
		    { menu.openScraperSettings(); } },
		{ EsMenuAction::Updates, [](GuiMenu& menu)
		    { menu.openUpdatesSettings(); } },
		{ EsMenuAction::EmulatorCatalog, [](GuiMenu& menu)
		    { menu.mWindow->pushGui(new GuiEmulatorCatalog(menu.mWindow)); } },
		{ EsMenuAction::System, [](GuiMenu& menu)
		    { menu.openSystemSettings(); } },
		{ EsMenuAction::Information, [](GuiMenu& menu)
		    { menu.openSystemInformations(); } },
		{ EsMenuAction::Unlock, [](GuiMenu& menu)
		    { menu.exitKidMode(); } },
		{ EsMenuAction::Quit, [](GuiMenu& menu)
		    { openQuitMenu_static(menu.mWindow); } },
	};
	ACTIONS.at(action)(*this);
}
