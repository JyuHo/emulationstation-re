//! The main menu, the one to quit, and the menus of a game and of a list of games: which entries they have, and when. C++
//! says what is true, makes the entries, and does what they are for.

mod game;
mod list;
mod main;
mod quit;

pub use game::fact as game_fact;
pub use game::{
    achievements_row, collection_dialog_entries, collection_dialog_wanted, collection_entries,
    collection_entry_message, game_options_panel, CollectionEntry, CollectionEntryKind,
    CollectionInfo, GameOptionsPanel,
};
pub use list::fact as list_fact;
pub use list::{
    clears_subsets, close_effects, filter_removes_index, save_sort, sort_id, subset_prefix,
    view_mode, CloseEffects,
};
pub use main::fact as main_fact;
pub use quit::fact as quit_fact;

use crate::settings_page::{raw, Label};

/// What an entry does. For an entry of the kind `Own`: the rows that C++ makes.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Action {
    Nothing,
    Manual,
    Magazine,
    Map,
    Video,
    Medias,
    Achievements,
    SaveStates,
    Launch,
    Netplay,
    Similar,
    Download,
    Delete,
    WriteTag,
    Collections,
    DeleteCollection,
    Scrape,
    EditKeys,
    ViewKeys,
    ViewSystemKeys,
    Advanced,
    MetaData,
    ResetFilters,
    TextFilter,
    Filters,
    RandomGame,
    Letters,
    Sort,
    CollectionFilters,
    CreateCollection,
    ViewStyle,
    Customize,
    Kodi,
    OnlineAchievements,
    Online,
    GameSettings,
    Interface,
    Controllers,
    ConfigureInput,
    Sound,
    Network,
    Services,
    CollectionSettings,
    EmulatorSettings,
    Scraper,
    Updates,
    EmulatorCatalog,
    System,
    Information,
    Unlock,
    Quit,
    Song,
    Screensaver,
    UserManual,
    Restart,
    Exit,
    Reboot,
    Suspend,
    Shutdown,
    FastShutdown,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Group,
    Entry,
    /// It opens a page: an arrow says it.
    Page,
    /// C++ makes the row, or the rows.
    Own,
}

/// An entry, shown when all the facts of `all` are true, one of `any` if there are some, and none of `none`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Entry {
    pub kind: Kind,
    pub label: Label,
    pub action: Action,
    /// The name of its icon in the theme.
    pub icon: &'static str,
    /// What is written under it.
    pub about: Label,
    /// Asked before the action.
    pub question: Label,
    all: u32,
    any: u32,
    none: u32,
}

impl Entry {
    const fn new(kind: Kind, label: Label, action: Action) -> Self {
        Self {
            kind,
            label,
            action,
            icon: "",
            about: raw(""),
            question: raw(""),
            all: 0,
            any: 0,
            none: 0,
        }
    }

    const fn icon(mut self, name: &'static str) -> Self {
        self.icon = name;
        self
    }

    const fn about(mut self, text: Label) -> Self {
        self.about = text;
        self
    }

    const fn asks(mut self, question: Label) -> Self {
        self.question = question;
        self
    }

    const fn when(mut self, facts: u32) -> Self {
        self.all = facts;
        self
    }

    const fn when_any(mut self, facts: u32) -> Self {
        self.any = facts;
        self
    }

    const fn unless(mut self, facts: u32) -> Self {
        self.none = facts;
        self
    }

    const fn is_shown(&self, facts: u32) -> bool {
        facts & self.all == self.all
            && (self.any == 0 || facts & self.any != 0)
            && facts & self.none == 0
    }
}

/// What the page of the options of a game does with a press before its entries.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum OptionsInput {
    /// The menu handles it.
    None,
    Close,
    Advanced,
}

pub fn game_options_input(
    back_or_select: bool,
    is_down: bool,
    x: bool,
    has_advanced: bool,
) -> OptionsInput {
    if back_or_select && is_down {
        OptionsInput::Close
    } else if has_advanced && x && is_down {
        OptionsInput::Advanced
    } else {
        OptionsInput::None
    }
}

/// Whether the page of the options of a list closes on this press.
pub fn list_options_input(back_or_select: bool, is_down: bool) -> bool {
    back_or_select && is_down
}

const fn group(label: Label) -> Entry {
    Entry::new(Kind::Group, label, Action::Nothing)
}

const fn entry(label: Label, action: Action) -> Entry {
    Entry::new(Kind::Entry, label, action)
}

const fn page(label: Label, action: Action) -> Entry {
    Entry::new(Kind::Page, label, action)
}

const fn own(action: Action) -> Entry {
    Entry::new(Kind::Own, raw(""), action)
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Menu {
    Game,
    List,
    Main,
    Quit,
}

impl Menu {
    /// The entries to show, in their order.
    pub fn entries(self, facts: u32) -> impl Iterator<Item = &'static Entry> {
        let all = match self {
            Self::Game => game::ENTRIES,
            Self::List => list::ENTRIES,
            Self::Main => main::ENTRIES,
            Self::Quit => quit::ENTRIES,
        };
        all.iter().filter(move |entry| entry.is_shown(facts))
    }
}

#[cfg(test)]
mod tests {
    use super::{
        game_fact as g, list_fact as l, main_fact as m, quit_fact as q, Action, Kind, Menu,
    };

    fn actions(menu: Menu, facts: u32) -> Vec<Action> {
        menu.entries(facts)
            .filter(|entry| entry.kind != Kind::Group)
            .map(|entry| entry.action)
            .collect()
    }

    fn groups(menu: Menu, facts: u32) -> Vec<&'static str> {
        menu.entries(facts)
            .filter(|entry| entry.kind == Kind::Group)
            .map(|entry| entry.label.text)
            .collect()
    }

    #[test]
    fn a_game_can_be_launched_or_shows_its_savestates() {
        assert_eq!(actions(Menu::Game, g::GAME), [Action::Launch]);
        assert_eq!(
            actions(Menu::Game, g::GAME | g::SAVES | g::ALL_GAMES),
            [Action::SaveStates, Action::Similar]
        );
        assert_eq!(
            actions(Menu::Game, g::GAME | g::IMAGES | g::ALL_GAMES),
            [Action::Launch]
        );
        assert!(actions(Menu::Game, 0).is_empty());
    }

    #[test]
    fn a_remote_game_is_downloaded_not_deleted() {
        let facts = g::GAME | g::FULL | g::PLACEHOLDER;
        assert_eq!(actions(Menu::Game, facts), [Action::Launch, Action::Delete]);
        assert_eq!(
            actions(Menu::Game, facts | g::REMOTE),
            [Action::Launch, Action::Download]
        );
    }

    #[test]
    fn a_locked_interface_only_shows_the_keys() {
        assert_eq!(
            actions(Menu::Game, g::GAME | g::KEYS),
            [Action::Launch, Action::ViewKeys]
        );
        let full = actions(Menu::Game, g::GAME | g::KEYS | g::CAN_MAP | g::FULL);
        assert!(!full.contains(&Action::ViewKeys));
        assert_eq!(full.iter().filter(|a| **a == Action::EditKeys).count(), 1);
        // A picture is not edited
        assert_eq!(
            actions(Menu::Game, g::GAME | g::KEYS | g::IMAGES | g::FULL),
            [Action::Launch, Action::Delete, Action::ViewKeys]
        );
    }

    #[test]
    fn a_folder_has_its_own_entries() {
        assert_eq!(
            actions(Menu::Game, g::FOLDER | g::FULL | g::ADVANCED),
            [Action::Scrape, Action::MetaData]
        );
        assert_eq!(
            actions(
                Menu::Game,
                g::FOLDER | g::FULL | g::PLACEHOLDER | g::COLLECTION
            ),
            [Action::DeleteCollection]
        );
    }

    #[test]
    fn a_group_comes_with_one_of_its_entries() {
        assert_eq!(groups(Menu::Game, g::MAP), ["GAME MEDIA"]);
        assert_eq!(groups(Menu::Game, g::NFC), ["NFC"]);
        assert_eq!(groups(Menu::Game, g::NFC | g::ZAPAROO), ["ZAPAROO"]);
        assert!(groups(Menu::Game, g::CAN_COLLECT).is_empty());
        assert_eq!(
            groups(Menu::Game, g::CAN_COLLECT | g::FULL | g::PLACEHOLDER),
            ["COLLECTIONS"]
        );
    }

    #[test]
    fn a_search_only_has_the_options_of_the_system() {
        let facts = l::SEARCH | l::FULL | l::STYLES | l::CUSTOM | l::SYSTEM_OPTIONS;
        assert_eq!(groups(Menu::List, facts), ["OPTIONS"]);
        assert_eq!(actions(Menu::List, facts), [Action::Advanced]);
    }

    #[test]
    fn a_list_has_the_entries_of_its_kind_of_collection() {
        let custom = groups(Menu::List, l::CUSTOM);
        assert_eq!(custom, ["NAVIGATION", "CUSTOM COLLECTION"]);
        let dynamic = groups(Menu::List, l::CUSTOM | l::DYNAMIC);
        assert_eq!(dynamic, ["NAVIGATION", "DYNAMIC COLLECTION"]);
        let system = groups(Menu::List, l::CAN_COLLECT | l::FULL);
        assert_eq!(system, ["NAVIGATION", "COLLECTION", "VIEW OPTIONS"]);
    }

    #[test]
    fn the_filters_can_be_switched_off() {
        let facts = l::FILTERED | l::SIMPLE_VIEW;
        assert_eq!(
            actions(Menu::List, facts | l::NO_FILTERS),
            [Action::RandomGame, Action::Letters, Action::Sort]
        );
        assert_eq!(actions(Menu::List, facts)[0], Action::ResetFilters);
    }

    #[test]
    fn the_keys_of_the_game_come_before_the_ones_of_the_system() {
        let facts = l::SEARCH | l::FULL | l::SYSTEM_OPTIONS | l::SYSTEM_KEYS;
        assert_eq!(
            actions(Menu::List, facts),
            [Action::ViewSystemKeys, Action::Advanced]
        );
        assert_eq!(
            actions(Menu::List, facts | l::KEYS),
            [Action::ViewKeys, Action::Advanced]
        );
    }

    #[test]
    fn a_locked_interface_has_a_short_main_menu() {
        assert_eq!(
            actions(Menu::Main, m::CAN_UNLOCK | m::GAME_SETTINGS | m::THEMES),
            [Action::Information, Action::Unlock, Action::Quit]
        );
        assert_eq!(
            actions(Menu::Main, m::ONLINE),
            [Action::Online, Action::Information, Action::Quit]
        );
    }

    #[test]
    fn the_emulators_have_their_page_or_the_one_of_the_games() {
        let with_script = actions(Menu::Main, m::FULL | m::GAME_SETTINGS | m::EMULATORS);
        assert!(with_script.contains(&Action::GameSettings));
        assert!(with_script.contains(&Action::Controllers));
        assert!(!with_script.contains(&Action::EmulatorSettings));
        let without = actions(Menu::Main, m::FULL | m::EMULATORS);
        assert!(!without.contains(&Action::GameSettings));
        assert!(without.contains(&Action::ConfigureInput));
        assert!(without.contains(&Action::EmulatorSettings));
        assert!(!actions(Menu::Main, m::FULL).contains(&Action::EmulatorSettings));
    }

    #[test]
    fn the_quick_menu_ends_with_the_one_to_quit() {
        let facts = q::CAN_EXIT | q::CAN_SUSPEND;
        let quit = actions(Menu::Quit, facts);
        assert_eq!(quit.len(), 6);
        assert!(groups(Menu::Quit, facts).is_empty());
        let quick = actions(Menu::Quit, facts | q::QUICK | q::SONG);
        assert_eq!(quick[..2], [Action::Song, Action::Screensaver]);
        assert_eq!(quick[2..], quit);
        // The session of ES is the one of the machine
        assert_eq!(actions(Menu::Quit, 0)[0], Action::Reboot);
    }

    #[test]
    fn nothing_is_stopped_without_a_question() {
        for entry in Menu::Quit.entries(q::CAN_EXIT | q::CAN_SUSPEND) {
            assert!(!entry.question.text.is_empty(), "{:?}", entry.action);
        }
    }
}

#[cfg(test)]
mod input_tests {
    use super::*;

    #[test]
    fn the_options_pages_close_and_open_the_advanced_page() {
        assert_eq!(
            game_options_input(true, true, false, false),
            OptionsInput::Close
        );
        assert_eq!(
            game_options_input(true, true, true, true),
            OptionsInput::Close
        );
        assert_eq!(
            game_options_input(false, true, true, true),
            OptionsInput::Advanced
        );
        assert_eq!(
            game_options_input(false, true, true, false),
            OptionsInput::None
        );
        assert_eq!(
            game_options_input(true, false, true, true),
            OptionsInput::None
        );
        assert_eq!(
            game_options_input(false, false, false, false),
            OptionsInput::None
        );
        assert!(list_options_input(true, true));
        assert!(!list_options_input(true, false));
        assert!(!list_options_input(false, true));
    }
}
