//! The pages of the settings: their rows, where each one keeps its value, and what must follow a change. C++ makes the
//! components, translates the texts and reads and writes the values.

mod accounts;
mod collections;
mod computer;
pub mod controllers;
mod developer;
mod emulation;
mod games;
mod interface;
mod romm;
mod scraper;
mod screensaver;
mod sound;

use crate::scraper::Media;

/// A text of a page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Label {
    pub text: &'static str,
    pub is_translated: bool,
}

/// A text to translate: `i18n-update` looks for this name.
pub(crate) const fn tr(text: &'static str) -> Label {
    Label {
        text,
        is_translated: true,
    }
}

/// A text that is the same in all the languages.
pub(crate) const fn raw(text: &'static str) -> Label {
    Label {
        text,
        is_translated: false,
    }
}

const EMPTY: Label = raw("");

/// Where a value is, and its type.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Store {
    /// In `es_settings.cfg`.
    Bool,
    /// The opposite of what the row shows.
    NotBool,
    Int,
    Float,
    Text,
    /// In the configuration of the system.
    System,
    SystemBool,
    /// The same, but the key starts with the name of the page: "global", a system or a game.
    Page,
}

/// The value of a switch, with the store that keeps the opposite of what the row shows.
pub fn row_bool(stored: bool, reversed: bool) -> bool {
    stored != reversed
}

/// The number that a whole number of a slider shows.
pub fn row_number(stored: i32, scale: i32) -> f32 {
    (stored / scale) as f32
}

/// The whole number to keep for the number that a slider shows.
pub fn row_set_number(number: f32, scale: i32) -> i32 {
    ((number + 0.5) as i32) * scale
}

/// What a row or a page needs to be shown.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Need {
    Battery,
    BiosScript,
    GameSettingsScript,
    /// An x86-64 processor.
    Computer,
    /// The volume can be changed.
    Mixer,
    DecorationsScript,
    SuspendScript,
    NoSuspendScript,
    /// A value of `es_settings.cfg`, that is true.
    On(&'static str),
    Off(&'static str),
    ResolutionScript,
    ThemesScript,
    NoGameSettingsScript,
    /// The interface is not locked.
    FullInterface,
    /// The theme knows who made the systems.
    Manufacturers,
    NoManufacturers,
    /// An option of the file of the features does not take the place of this one.
    NotGlobal(&'static str),
    /// The page answers for the next ones. Something that the emulator can do: its name in the file of the features.
    Feature(&'static str),
    /// No option of the emulator has this name.
    NotOption(&'static str),
    /// One of these systems, when there is no file of the features.
    Systems(&'static str),
    /// The site of the scraper has this media.
    Media(Media),
    /// The scraper asks this site.
    Site(&'static str),
    /// The server of `RomM` accepted this device.
    Paired,
}

/// What C++ does once a value has changed, before the marks of the row.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum After {
    Nothing,
    VerticalSync,
    EcoMode,
    Buttons,
    /// The names of the games are read again.
    Names,
    FileCache,
    Music,
    /// The songs of the system, or all of them.
    Playlist,
    /// The sounds do not go with the fastest power saver.
    PowerSaver,
    /// The delays of the screensaver.
    Delays,
    /// The guns are connected again.
    Wiimotes,
    SteamDeckGuns,
    /// The medias of `RomM` are looked for again.
    RommMedias,
    RommPlayTime,
    RommSaves,
}

/// What the page does when it closes, if a value has changed.
pub mod mark {
    pub const RELOAD_ALL: u8 = 1;
    pub const RELOAD_COLLECTIONS: u8 = 2;
    pub const RELOAD_GAMES: u8 = 4;
    pub const REBOOT: u8 = 8;
    pub const RELOAD_SYSTEMS: u8 = 16;
}

/// The page or the action that an entry opens.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Action {
    Nothing,
    Screensaver,
    MissingBios,
    FavoriteSongs,
    /// The rows that C++ makes.
    SystemVolume,
    OnlyFavorites,
    Emulator,
    VideoMode,
    Shaders,
    VideoFilters,
    Decorations,
    Latency,
    Translation,
    TranslationAddress,
    Features,
    PadToKeyboard,
    BootGame,
    AccountState,
    AccountName,
    AccountPassword,
    AccountKey,
    UnlockSound,
    IndexGames,
    NetplayPort,
    RelayServer,
    StartSystem,
    UpdateChannel,
    Themes,
    Bezels,
    NetworkState,
    HostName,
    Wifi,
    Information,
    Folders,
    Language,
    Keyboard,
    TimeZone,
    PowerSaver,
    InterfaceMode,
    Brightness,
    AudioOutput,
    Developer,
    ImageSource,
    BoxSource,
    LogoSource,
    IncludedScrapers,
    RommAddress,
    RommAccount,
    RommTest,
    RommPair,
    RommCode,
    RommUnpair,
    RommLibraryState,
    RommSync,
    RommApply,
    RommSystems,
    RommCollections,
    RommBios,
    RommMedias,
    RommSavesState,
    RommSyncSaves,
    RommLibraryMedias,
    RommDownloadMedias,
}

/// What a list shows when the value is none of its choices.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Unknown {
    /// The first one.
    First,
    /// "auto" when there is no value yet, or else the first one.
    Auto,
    /// None is chosen.
    Nothing,
    /// The value itself, that is added. The first one for a negative number.
    Added,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Choice {
    pub label: Label,
    pub description: Label,
    pub value: &'static str,
}

const fn choice(label: Label, value: &'static str) -> Choice {
    Choice {
        label,
        description: EMPTY,
        value,
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Kind {
    Group,
    Entry(Action),
    /// A row that C++ makes itself.
    Own(Action),
    Switch,
    /// A switch whose value is a text: on, then off.
    TextSwitch(&'static str, &'static str),
    List(&'static [Choice], Unknown),
    /// Its ends, its step and its unit.
    Slider([f32; 3], &'static str),
    /// A text to type.
    Typed,
    Folder,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Row {
    pub kind: Kind,
    pub label: Label,
    pub description: Label,
    /// Of the list of the choices, if it is not the label.
    pub title: Label,
    pub store: Store,
    pub key: &'static str,
    /// All of them.
    pub needs: &'static [Need],
    pub after: After,
    pub marks: u8,
    /// What the number of a slider is multiplied by, to be kept.
    pub scale: i32,
    /// The value is written each time it moves, not only when the page closes.
    pub is_live: bool,
    /// The page is made again when the value changes: other rows depend on it.
    pub reopens: bool,
}

impl Row {
    const fn new(kind: Kind, label: Label, store: Store, key: &'static str) -> Self {
        Self {
            kind,
            label,
            description: EMPTY,
            title: label,
            store,
            key,
            needs: &[],
            after: After::Nothing,
            marks: 0,
            scale: 1,
            is_live: false,
            reopens: false,
        }
    }

    const fn about(mut self, description: Label) -> Self {
        self.description = description;
        self
    }

    const fn titled(mut self, title: Label) -> Self {
        self.title = title;
        self
    }

    const fn needs(mut self, needs: &'static [Need]) -> Self {
        self.needs = needs;
        self
    }

    const fn then(mut self, after: After) -> Self {
        self.after = after;
        self
    }

    const fn marks(mut self, marks: u8) -> Self {
        self.marks = marks;
        self
    }

    const fn times(mut self, scale: i32) -> Self {
        self.scale = scale;
        self
    }

    const fn live(mut self) -> Self {
        self.is_live = true;
        self
    }

    const fn reopening(mut self) -> Self {
        self.reopens = true;
        self
    }
}

const fn group(label: Label) -> Row {
    Row::new(Kind::Group, label, Store::Bool, "")
}

const fn entry(label: Label, action: Action) -> Row {
    Row::new(Kind::Entry(action), label, Store::Bool, "")
}

/// A row that C++ makes itself.
const fn own(action: Action) -> Row {
    Row::new(Kind::Own(action), EMPTY, Store::Bool, "")
}

const fn switch(label: Label, key: &'static str) -> Row {
    Row::new(Kind::Switch, label, Store::Bool, key)
}

const fn list(label: Label, key: &'static str, choices: &'static [Choice]) -> Row {
    Row::new(Kind::List(choices, Unknown::First), label, Store::Text, key)
}

const fn numbers(
    label: Label,
    key: &'static str,
    choices: &'static [Choice],
    unknown: Unknown,
) -> Row {
    Row::new(Kind::List(choices, unknown), label, Store::Int, key)
}

const fn slider(label: Label, key: &'static str, range: [f32; 3], unit: &'static str) -> Row {
    Row::new(Kind::Slider(range, unit), label, Store::Int, key)
}

/// A part of a page: C++ can add its own rows between two of them.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Part {
    /// How ES shows the games.
    Interface,
    Bios,
    Savestates,
    DeveloperVideo,
    DeveloperDisplay,
    DeveloperInput,
    DeveloperSpeed,
    Sound,
    Screensaver,
    ScreensaverVideo,
    ScreensaverSlideshow,
    /// What the emulators do, for all the systems.
    Defaults,
    /// The same for a system or a game.
    Configuration,
    Latency,
    Translation,
    Achievements,
    Netplay,
    Collections,
    ControllersDisplay,
    SindenGun,
    WiimoteGun,
    SteamDeckGun,
    Updates,
    Network,
    System,
    /// What the scraper asks the chosen site for.
    Scraper,
    /// The server of the games.
    Romm,
    RommMedia,
}

impl Part {
    pub const ALL: [Self; 28] = [
        Self::Interface,
        Self::Bios,
        Self::Savestates,
        Self::DeveloperVideo,
        Self::DeveloperDisplay,
        Self::DeveloperInput,
        Self::DeveloperSpeed,
        Self::Sound,
        Self::Screensaver,
        Self::ScreensaverVideo,
        Self::ScreensaverSlideshow,
        Self::Defaults,
        Self::Configuration,
        Self::Latency,
        Self::Translation,
        Self::Achievements,
        Self::Netplay,
        Self::Collections,
        Self::ControllersDisplay,
        Self::SindenGun,
        Self::WiimoteGun,
        Self::SteamDeckGun,
        Self::Updates,
        Self::Network,
        Self::System,
        Self::Scraper,
        Self::Romm,
        Self::RommMedia,
    ];

    /// `has`: whether what a row needs is there.
    pub fn rows(self, has: impl Fn(Need) -> bool) -> impl Iterator<Item = &'static Row> {
        let rows = match self {
            Self::Interface => interface::ROWS,
            Self::Bios => games::BIOS,
            Self::Savestates => games::SAVESTATES,
            Self::DeveloperVideo => developer::VIDEO,
            Self::DeveloperDisplay => developer::DISPLAY,
            Self::DeveloperInput => developer::INPUT,
            Self::DeveloperSpeed => developer::SPEED,
            Self::Sound => sound::ROWS,
            Self::Screensaver => screensaver::ROWS,
            Self::ScreensaverVideo => screensaver::VIDEO,
            Self::ScreensaverSlideshow => screensaver::SLIDESHOW,
            Self::Defaults => emulation::DEFAULTS,
            Self::Configuration => emulation::CONFIGURATION,
            Self::Latency => emulation::LATENCY,
            Self::Translation => emulation::TRANSLATION,
            Self::Achievements => accounts::ACHIEVEMENTS,
            Self::Netplay => accounts::NETPLAY,
            Self::Collections => collections::ROWS,
            Self::ControllersDisplay => controllers::DISPLAY,
            Self::SindenGun => controllers::SINDEN_GUN,
            Self::WiimoteGun => controllers::WIIMOTE_GUN,
            Self::SteamDeckGun => controllers::STEAM_DECK_GUN,
            Self::Updates => computer::UPDATES,
            Self::Network => computer::NETWORK,
            Self::System => computer::SYSTEM,
            Self::Scraper => scraper::ROWS,
            Self::Romm => romm::ROWS,
            Self::RommMedia => romm::MEDIA,
        };
        rows.iter()
            .filter(move |row| row.needs.iter().all(|need| has(*need)))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::emulator_features::flag;
    use std::collections::HashSet;

    fn rows() -> impl Iterator<Item = &'static Row> {
        Part::ALL.into_iter().flat_map(|part| part.rows(|_| true))
    }

    #[test]
    fn a_page_shows_a_value_once() {
        let missing = [
            Need::NoSuspendScript,
            Need::NoManufacturers,
            Need::Off("SlideshowScreenSaverCustomVideoSource"),
        ];
        for part in Part::ALL {
            let mut keys = HashSet::new();
            for row in part.rows(|need| !missing.contains(&need)) {
                let has_value = !matches!(row.kind, Kind::Group | Kind::Entry(_) | Kind::Own(_));
                assert_eq!(has_value, !row.key.is_empty(), "{}", row.label.text);
                assert!(!has_value || keys.insert(row.key), "{}", row.key);
                let is_own = matches!(row.kind, Kind::Own(_));
                assert_eq!(is_own, row.label.text.is_empty());
            }
        }
    }

    #[test]
    fn the_values_have_the_type_of_the_row() {
        for row in rows() {
            let is_right = match row.kind {
                Kind::Group | Kind::Entry(_) | Kind::Own(_) => true,
                Kind::Typed | Kind::Folder => row.store == Store::Text,
                Kind::Switch => {
                    matches!(row.store, Store::Bool | Store::NotBool | Store::SystemBool)
                }
                Kind::TextSwitch(on, off) => {
                    matches!(row.store, Store::System | Store::Page) && on != off
                }
                Kind::Slider([start, end, step], _) => {
                    matches!(row.store, Store::Int | Store::Float) && start < end && step > 0.0
                }
                Kind::List(choices, _) => {
                    let values: HashSet<_> = choices.iter().map(|choice| choice.value).collect();
                    let are_numbers = choices.iter().all(|c| c.value.parse::<i32>().is_ok());
                    values.len() == choices.len()
                        && match row.store {
                            Store::Int => are_numbers,
                            store => matches!(store, Store::Text | Store::System | Store::Page),
                        }
                }
            };
            assert!(is_right, "{}", row.key);
        }
    }

    #[test]
    fn auto_is_shown_when_there_is_no_value() {
        for row in rows() {
            if let Kind::List(choices, unknown) = row.kind {
                let auto = choices.iter().position(|choice| choice.value == "auto");
                assert_eq!(auto > Some(0), unknown == Unknown::Auto, "{}", row.key);
            }
        }
    }

    #[test]
    fn the_features_are_known() {
        for need in rows().flat_map(|row| row.needs) {
            if let Need::Feature(name) = need {
                assert_ne!(flag(name.as_bytes()), 0, "{name}");
            }
        }
    }

    #[test]
    fn a_row_is_left_out_if_its_need_is_missing() {
        assert_eq!(Part::Bios.rows(|_| false).count(), 0);
        assert_eq!(Part::Bios.rows(|need| need == Need::BiosScript).count(), 3);
        let shown = |has: bool| Part::Interface.rows(move |_| has).count();
        assert_eq!(shown(true), shown(false) + 1);
    }

    #[test]
    fn the_values_of_a_row_follow_the_store() {
        assert!(row_bool(true, false));
        assert!(!row_bool(false, false));
        assert!(!row_bool(true, true));
        assert!(row_bool(false, true));

        assert_eq!(row_number(150, 100), 1.0);
        assert_eq!(row_number(-199, 100), -1.0);
        assert_eq!(row_number(5, 1), 5.0);
        assert_eq!(row_set_number(1.4, 100), 100);
        assert_eq!(row_set_number(1.5, 100), 200);
        assert_eq!(row_set_number(-1.4, 100), 0);
        assert_eq!(row_set_number(-1.5, 100), -100);
        assert_eq!(row_set_number(-1.6, 100), -100);
        assert_eq!(row_set_number(3.0, 1), 3);
    }
}
