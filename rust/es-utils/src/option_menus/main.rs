//! The main menu.

use super::{entry, page, Action, Entry};
use crate::settings_page::{raw, tr};

pub mod fact {
    //! What is true of ES and of the machine.

    /// Kodi is installed.
    pub const KODI: u32 = 1 << 0;
    /// The player has an account, and wants it here.
    pub const ACHIEVEMENTS: u32 = 1 << 1;
    /// ES-ONLINE is wanted here.
    pub const ONLINE: u32 = 1 << 2;
    /// The interface is not locked.
    pub const FULL: u32 = 1 << 3;
    /// The system has settings for the games.
    pub const GAME_SETTINGS: u32 = 1 << 4;
    /// A system has several emulators.
    pub const EMULATORS: u32 = 1 << 5;
    /// Themes can be downloaded.
    pub const THEMES: u32 = 1 << 6;
    /// The player may unlock the interface.
    pub const CAN_UNLOCK: u32 = 1 << 7;
}
use fact::*;

pub const ENTRIES: &[Entry] = &[
    entry(tr("KODI MEDIA CENTER"), Action::Kodi)
        .icon("iconKodi")
        .when(KODI),
    page(tr("RETROACHIEVEMENTS"), Action::OnlineAchievements)
        .icon("iconRetroachievements")
        .when(ACHIEVEMENTS),
    page(raw("ES-ONLINE"), Action::Online)
        .icon("iconOnline")
        .when(ONLINE),
    page(tr("GAME SETTINGS"), Action::GameSettings)
        .icon("iconGames")
        .when(FULL | GAME_SETTINGS),
    page(tr("USER INTERFACE SETTINGS"), Action::Interface)
        .icon("iconUI")
        .when(FULL),
    page(tr("CONTROLLER & BLUETOOTH SETTINGS"), Action::Controllers)
        .icon("iconControllers")
        .when(FULL | GAME_SETTINGS),
    page(tr("CONFIGURE INPUT"), Action::ConfigureInput)
        .icon("iconControllers")
        .when(FULL)
        .unless(GAME_SETTINGS),
    page(tr("SOUND SETTINGS"), Action::Sound)
        .icon("iconSound")
        .when(FULL),
    page(tr("NETWORK SETTINGS"), Action::Network)
        .icon("iconNetwork")
        .when(FULL),
    page(tr("ACCOUNTS & SERVICES"), Action::Services)
        .icon("iconCloud")
        .when(FULL),
    page(tr("GAME COLLECTION SETTINGS"), Action::CollectionSettings)
        .icon("iconAdvanced")
        .when(FULL),
    page(tr("EMULATOR SETTINGS"), Action::EmulatorSettings)
        .icon("iconGames")
        .when(FULL | EMULATORS)
        .unless(GAME_SETTINGS),
    page(tr("SCRAPER"), Action::Scraper)
        .icon("iconScraper")
        .when(FULL),
    page(tr("UPDATES & DOWNLOADS"), Action::Updates)
        .icon("iconUpdates")
        .when(FULL | THEMES),
    // Works offline too: the last catalog is kept, so what is installed can be removed
    page(tr("EMULATOR CATALOG"), Action::EmulatorCatalog)
        .icon("iconGames")
        .when(FULL),
    page(tr("SYSTEM SETTINGS"), Action::System)
        .icon("iconSystem")
        .when(FULL),
    page(tr("INFORMATION"), Action::Information)
        .icon("iconSystem")
        .unless(FULL),
    page(tr("UNLOCK USER INTERFACE MODE"), Action::Unlock)
        .icon("iconAdvanced")
        .when(CAN_UNLOCK)
        .unless(FULL),
    page(tr("QUIT"), Action::Quit).icon("iconQuit"),
];
