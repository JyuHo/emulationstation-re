//! The menu of a game or of a folder.

use super::{entry, group, own, Action, Entry};
use crate::settings_page::{raw, tr};

pub mod fact {
    //! What is true of the game.

    pub const GAME: u32 = 1 << 0;
    pub const FOLDER: u32 = 1 << 1;
    /// The system is the one of the pictures.
    pub const IMAGES: u32 = 1 << 2;
    /// Not a real game or folder: an empty list, a storage, a folder of a collection.
    pub const PLACEHOLDER: u32 = 1 << 3;
    /// A folder of the custom collections.
    pub const COLLECTION: u32 = 1 << 4;
    /// The game can be put in a collection.
    pub const CAN_COLLECT: u32 = 1 << 5;
    /// The interface is not locked.
    pub const FULL: u32 = 1 << 6;
    pub const MANUAL: u32 = 1 << 7;
    pub const MAGAZINE: u32 = 1 << 8;
    pub const MAP: u32 = 1 << 9;
    pub const VIDEO: u32 = 1 << 10;
    pub const MEDIAS: u32 = 1 << 11;
    pub const ACHIEVEMENTS: u32 = 1 << 12;
    /// Its savestates can be shown.
    pub const SAVES: u32 = 1 << 13;
    pub const NETPLAY: u32 = 1 << 14;
    /// There is a list of all the games.
    pub const ALL_GAMES: u32 = 1 << 15;
    /// It is only on the RomM server.
    pub const REMOTE: u32 = 1 << 16;
    pub const ZAPAROO: u32 = 1 << 17;
    pub const NFC: u32 = 1 << 18;
    /// It has a pad to keyboard profile.
    pub const KEYS: u32 = 1 << 19;
    /// Its emulator accepts such a profile.
    pub const CAN_MAP: u32 = 1 << 20;
    /// Its emulator has options.
    pub const ADVANCED: u32 = 1 << 21;
}
use fact::*;

const ALL_MEDIAS: u32 = MANUAL | MAGAZINE | MAP | VIDEO | MEDIAS | ACHIEVEMENTS;

/// Of these, only the profile of the keys can be seen.
const FIXED: u32 = PLACEHOLDER | IMAGES | COLLECTION;

pub const ENTRIES: &[Entry] = &[
    group(tr("GAME MEDIA")).when_any(ALL_MEDIAS),
    entry(tr("VIEW GAME MANUAL"), Action::Manual).when(MANUAL),
    entry(tr("VIEW GAME MAGAZINE"), Action::Magazine).when(MAGAZINE),
    entry(tr("VIEW GAME MAP"), Action::Map).when(MAP),
    entry(tr("VIEW FULLSCREEN VIDEO"), Action::Video).when(VIDEO),
    entry(tr("VIEW GAME MEDIA"), Action::Medias).when(MEDIAS),
    own(Action::Achievements).when(ACHIEVEMENTS),
    group(tr("GAME")).when(GAME),
    entry(tr("SAVESTATES"), Action::SaveStates).when(GAME | SAVES),
    entry(tr("OPEN"), Action::Launch)
        .when(GAME | IMAGES)
        .unless(SAVES),
    entry(tr("LAUNCH"), Action::Launch)
        .when(GAME)
        .unless(SAVES | IMAGES),
    entry(tr("START A NETPLAY GAME"), Action::Netplay).when(GAME | NETPLAY),
    entry(tr("FIND SIMILAR GAMES..."), Action::Similar)
        .when(GAME | ALL_GAMES)
        .unless(IMAGES),
    entry(tr("DOWNLOAD FROM ROMM"), Action::Download).when(GAME | REMOTE),
    entry(tr("DELETE ITEM"), Action::Delete)
        .when(GAME | FULL | IMAGES)
        .unless(REMOTE),
    entry(tr("DELETE GAME"), Action::Delete)
        .when(GAME | FULL)
        .unless(REMOTE | IMAGES),
    group(raw("ZAPAROO")).when(ZAPAROO),
    group(tr("NFC")).when(NFC).unless(ZAPAROO),
    entry(tr("WRITE AN NFC TAG FOR THIS GAME"), Action::WriteTag).when_any(ZAPAROO | NFC),
    group(tr("COLLECTIONS"))
        .when(FULL)
        .when_any(COLLECTION | CAN_COLLECT),
    own(Action::Collections).when(FULL | CAN_COLLECT),
    entry(tr("DELETE COLLECTION"), Action::DeleteCollection).when(FULL | COLLECTION),
    group(tr("OPTIONS")).when(FULL).unless(FIXED),
    entry(tr("SCRAPE"), Action::Scrape).when(FULL).unless(FIXED),
    entry(tr("EDIT PADTOKEY PROFILE"), Action::EditKeys)
        .when(FULL | KEYS)
        .unless(FIXED | FOLDER),
    entry(tr("CREATE PADTOKEY PROFILE"), Action::EditKeys)
        .when(FULL | CAN_MAP)
        .unless(FIXED | FOLDER | KEYS),
    entry(tr("ADVANCED GAME OPTIONS"), Action::Advanced)
        .when(FULL | ADVANCED)
        .unless(FIXED | FOLDER),
    entry(tr("EDIT FOLDER METADATA"), Action::MetaData)
        .when(FULL | FOLDER)
        .unless(FIXED),
    entry(tr("EDIT THIS GAME'S METADATA"), Action::MetaData)
        .when(FULL)
        .unless(FIXED | FOLDER),
    entry(tr("VIEW PAD TO KEYBOARD INFORMATION"), Action::ViewKeys)
        .when(KEYS)
        .unless(FULL),
    entry(tr("VIEW PAD TO KEYBOARD INFORMATION"), Action::ViewKeys)
        .when(KEYS | FULL)
        .when_any(FIXED),
];
