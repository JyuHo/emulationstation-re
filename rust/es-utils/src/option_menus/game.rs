//! The menu of a game or of a folder.

use super::{entry, group, own, Action, Entry};
use crate::case::upper;
use crate::settings_page::{raw, tr, Label};
use crate::ui_texts::{self, Texts, Value};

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

/// A custom collection, as the page of a game sees it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct CollectionInfo<'a> {
    pub name: &'a [u8],
    /// It is made by a filter, not by the player.
    pub is_dynamic: bool,
    pub is_enabled: bool,
    /// The game is already in it.
    pub is_included: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum CollectionEntryKind {
    Toggle,
    Picker,
}

/// An entry of the collection submenu of a game.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct CollectionEntry {
    pub kind: CollectionEntryKind,
    /// The template of the line: `ADD TO %s` or `REMOVE FROM %s`, or the title of the picker.
    pub label: Label,
    /// The name that fills the template, with its own translation rule.
    pub target: Vec<u8>,
    pub target_is_translated: bool,
    /// The name given to the collection manager. Empty for the picker.
    pub collection: Vec<u8>,
}

/// The entries of the collection submenu: Favorites, then the custom collections that can receive the game.
/// With several targets it offers a picker instead of one entry per collection.
pub fn collection_entries(
    is_favorite: bool,
    collections: &[CollectionInfo],
) -> Vec<CollectionEntry> {
    let add_template = if is_favorite {
        tr("REMOVE FROM %s")
    } else {
        tr("ADD TO %s")
    };
    let mut entries = vec![CollectionEntry {
        kind: CollectionEntryKind::Toggle,
        label: add_template,
        target: tr("FAVORITES").text.as_bytes().to_vec(),
        target_is_translated: true,
        collection: b"Favorites".to_vec(),
    }];

    let count = collections
        .iter()
        .filter(|collection| {
            !collection.is_dynamic && collection.is_enabled && !collection.is_included
        })
        .count();
    if count > 1 {
        entries.push(CollectionEntry {
            kind: CollectionEntryKind::Picker,
            label: tr("ADD TO CUSTOM COLLECTION..."),
            target: Vec::new(),
            target_is_translated: false,
            collection: Vec::new(),
        });
    }

    for collection in collections {
        if collection.is_dynamic || !collection.is_enabled {
            continue;
        }
        let exists = collection.is_included;
        if !exists && count > 1 {
            continue;
        }
        entries.push(CollectionEntry {
            kind: CollectionEntryKind::Toggle,
            label: if exists {
                tr("REMOVE FROM %s")
            } else {
                tr("ADD TO %s")
            },
            target: upper(collection.name),
            target_is_translated: false,
            collection: collection.name.to_vec(),
        });
    }
    entries
}

/// The line of an entry of the collection submenu: its translated template filled with the target.
pub fn collection_entry_message(
    label: &[u8],
    label_is_translated: bool,
    target: &[u8],
    target_is_translated: bool,
    texts: &mut impl Texts,
) -> Vec<u8> {
    let template = texts.translate(label, label_is_translated);
    let target = texts.translate(target, target_is_translated);
    ui_texts::format_limited(&template, &[Value::Text(&target)], 1024)
}

/// Whether a custom collection is offered in the dialog that adds a game to one: static, enabled, and not
/// already holding the game.
pub fn collection_dialog_wanted(is_static: bool, is_enabled: bool, is_included: bool) -> bool {
    is_static && is_enabled && !is_included
}

/// The entries of the dialog that chooses a custom collection: only those that are enabled, static, and not
/// already holding the game. The label is the name in capitals.
pub fn collection_dialog_entries(collections: &[CollectionInfo]) -> Vec<(Vec<u8>, Vec<u8>)> {
    collections
        .iter()
        .filter(|collection| {
            collection_dialog_wanted(
                !collection.is_dynamic,
                collection.is_enabled,
                collection.is_included,
            )
        })
        .map(|collection| (upper(collection.name), collection.name.to_vec()))
        .collect()
}

/// What is written under the achievements entry when the core of the game cannot show them. True when the
/// entry has no description, as the core supports them.
pub fn achievements_row(
    supported: bool,
    core: &[u8],
    emulator: &[u8],
    compatible: &[u8],
    out: &mut dyn FnMut(&[u8], bool),
) -> bool {
    if supported {
        return true;
    }
    out("\u{F06A}  ".as_bytes(), false);
    out(tr("CURRENT CORE IS NOT COMPATIBLE").text.as_bytes(), true);
    out(b": ", false);
    let chosen = if core.is_empty() { emulator } else { core };
    out(&upper(chosen), false);
    if !compatible.is_empty() {
        out("\r\n\u{F05A}  ".as_bytes(), false);
        out(tr("COMPATIBLE CORE(S)").text.as_bytes(), true);
        out(b": ", false);
        out(&upper(compatible), false);
    }
    false
}

/// The size and the animation of the panel of the options of a game. In full screen, the place is the centre of the
/// screen for the current size of the menu. Otherwise, the panel slides in from the right.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct GameOptionsPanel {
    pub width: f32,
    pub height: f32,
    pub max_height: f32,
    pub from_x: f32,
    pub from_y: f32,
    pub to_x: f32,
    pub to_y: f32,
    pub full_screen: bool,
}

pub fn game_options_panel(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
    text_s_width: f32,
    menu_width: f32,
    menu_height: f32,
) -> GameOptionsPanel {
    if full_screen {
        let x = (screen_width - menu_width) / 2.0;
        let y = (screen_height - menu_height) / 2.0;
        return GameOptionsPanel {
            width: screen_width,
            height: screen_height,
            max_height: screen_height * 0.85,
            from_x: x,
            from_y: y,
            to_x: x,
            to_y: y,
            full_screen: true,
        };
    }
    let half = screen_width * 0.5;
    let by_text = text_s_width * 33.0;
    let smallest = if half < by_text { half } else { by_text };
    let third = f64::from(screen_width) / 3.0;
    let third = third as f32;
    let width = if smallest > third { smallest } else { third };
    GameOptionsPanel {
        width,
        height: screen_height + 2.0,
        max_height: 0.0,
        from_x: screen_width,
        from_y: -1.0,
        to_x: screen_width - width - 1.0,
        to_y: -1.0,
        full_screen: false,
    }
}

#[cfg(test)]
mod page_tests {
    use super::*;

    fn info(
        name: &[u8],
        is_dynamic: bool,
        is_enabled: bool,
        is_included: bool,
    ) -> CollectionInfo<'_> {
        CollectionInfo {
            name,
            is_dynamic,
            is_enabled,
            is_included,
        }
    }

    #[test]
    fn collection_entries_choose_a_picker_or_one_row() {
        let one = [info(b"Fight", false, true, false)];
        let entries = collection_entries(false, &one);
        assert_eq!(entries.len(), 2);
        assert_eq!(entries[0].label, tr("ADD TO %s"));
        assert_eq!(entries[0].target, b"FAVORITES");
        assert!(entries[0].target_is_translated);
        assert_eq!(entries[0].collection, b"Favorites");
        assert_eq!(entries[1].kind, CollectionEntryKind::Toggle);
        assert_eq!(entries[1].label, tr("ADD TO %s"));
        assert_eq!(entries[1].target, b"FIGHT");
        assert_eq!(entries[1].collection, b"Fight");

        let favorite = collection_entries(true, &one);
        assert_eq!(favorite[0].label, tr("REMOVE FROM %s"));
        assert_eq!(favorite[0].target, b"FAVORITES");

        let several = [
            info(b"RPG", false, true, false),
            info(b"Action", false, true, false),
            info(b"Dynamic", true, true, false),
            info(b"Disabled", false, false, false),
            info(b"Shmups", false, true, true),
        ];
        let entries = collection_entries(false, &several);
        assert_eq!(entries.len(), 3);
        assert_eq!(entries[1].kind, CollectionEntryKind::Picker);
        assert_eq!(entries[1].label, tr("ADD TO CUSTOM COLLECTION..."));
        assert_eq!(entries[2].collection, b"Shmups");
        assert_eq!(entries[2].label, tr("REMOVE FROM %s"));
        assert_eq!(entries[2].target, b"SHMUPS");
        assert!(entries
            .iter()
            .all(|entry| entry.collection != b"Dynamic" && entry.collection != b"Disabled"));
    }

    struct CollectionTexts {
        seen: Vec<(Vec<u8>, bool)>,
    }

    impl Texts for CollectionTexts {
        fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
            self.seen.push((text.to_vec(), is_translated));
            if is_translated {
                match text {
                    b"FAVORITES" => b"FAVORIS".to_vec(),
                    _ => b"100%% %s !".to_vec(),
                }
            } else {
                text.to_vec()
            }
        }

        fn plural(&mut self, _plural: crate::ui_texts::Plural, _count: i32) -> Vec<u8> {
            unreachable!()
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            text.to_vec()
        }
    }

    #[test]
    fn a_collection_entry_fills_its_translated_template() {
        let mut texts = CollectionTexts { seen: Vec::new() };
        assert_eq!(
            collection_entry_message(b"ADD TO %s", true, b"FAVORITES", true, &mut texts),
            b"100% FAVORIS !"
        );
        assert_eq!(
            texts.seen,
            [(b"ADD TO %s".to_vec(), true), (b"FAVORITES".to_vec(), true)]
        );
        assert_eq!(
            collection_entry_message(b"RAW %s", false, b"x", false, &mut texts),
            b"RAW x"
        );
        let long = vec![b'z'; 2000];
        assert_eq!(
            collection_entry_message(b"ADD TO %s", true, &long, false, &mut texts).len(),
            1023
        );
        assert_eq!(
            collection_entry_message(b"ADD TO %s", true, b"a\0b", false, &mut texts),
            b"100% a !"
        );
    }

    #[test]
    fn collection_dialog_lists_only_what_can_receive_the_game() {
        let collections = [
            info(b"RPG", false, true, false),
            info(b"Dynamic", true, true, false),
            info(b"Disabled", false, false, false),
            info(b"Shmups", false, true, true),
            info("Pokémon".as_bytes(), false, true, false),
        ];
        assert!(collection_dialog_wanted(true, true, false));
        assert!(!collection_dialog_wanted(false, true, false));
        assert!(!collection_dialog_wanted(true, false, false));
        assert!(!collection_dialog_wanted(true, true, true));
        assert_eq!(
            collection_dialog_entries(&collections),
            vec![
                (b"RPG".to_vec(), b"RPG".to_vec()),
                ("POKÉMON".as_bytes().to_vec(), "Pokémon".as_bytes().to_vec())
            ]
        );
    }

    #[test]
    fn the_achievements_entry_explains_an_incompatible_core() {
        let text = |core: &[u8], emulator: &[u8], compatible: &[u8]| {
            let mut pieces: Vec<(Vec<u8>, bool)> = Vec::new();
            let supported = achievements_row(
                false,
                core,
                emulator,
                compatible,
                &mut |piece, translated| {
                    pieces.push((piece.to_vec(), translated));
                },
            );
            assert!(!supported);
            let joined: Vec<u8> = pieces
                .iter()
                .flat_map(|(piece, _)| piece.iter().copied())
                .collect();
            (String::from_utf8(joined).unwrap(), pieces)
        };
        let (shown, pieces) = text(b"", b"fceumm", b"");
        assert_eq!(shown, "\u{F06A}  CURRENT CORE IS NOT COMPATIBLE: FCEUMM");
        assert!(pieces[1].1 && !pieces[0].1 && !pieces[2].1);
        let (shown, pieces) = text(b"mesen", b"fceumm", b"mesen, fceumm");
        assert_eq!(
            shown,
            "\u{F06A}  CURRENT CORE IS NOT COMPATIBLE: MESEN\r\n\u{F05A}  COMPATIBLE CORE(S): MESEN, FCEUMM"
        );
        assert!(pieces.iter().filter(|(_, translated)| *translated).count() == 2);
        let mut called = false;
        assert!(achievements_row(true, b"", b"", b"", &mut |_, _| called = true));
        assert!(!called);
    }

    #[test]
    fn the_panel_uses_the_theme_text_width_and_the_edges_of_the_screen() {
        let small = game_options_panel(1920.0, 1080.0, false, 10.0, 0.0, 0.0);
        assert_eq!(small.width, 640.0);
        assert_eq!(small.height, 1082.0);
        assert_eq!((small.from_x, small.from_y), (1920.0, -1.0));
        assert_eq!((small.to_x, small.to_y), (1279.0, -1.0));
        assert!(!small.full_screen);
        let wide_text = game_options_panel(1920.0, 1080.0, false, 40.0, 0.0, 0.0);
        assert_eq!(wide_text.width, 960.0);
        assert_eq!(wide_text.to_x, 959.0);
        let full = game_options_panel(1920.0, 1080.0, true, 10.0, 600.0, 700.0);
        assert_eq!((full.width, full.height), (1920.0, 1080.0));
        assert_eq!(full.max_height, 918.0);
        assert_eq!((full.to_x, full.to_y), (660.0, 190.0));
        assert!(full.full_screen);
    }
}
