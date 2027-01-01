//! The bindable properties of systems (`SystemData::getProperty`).

use crate::system_properties;

/// The names of the property table, in the order of the old `std::map`.
pub const PROPERTY_NAMES: [&[u8]; 24] = [
    b"collection",
    b"command",
    b"filter",
    b"fullName",
    b"group",
    b"hardwareType",
    b"hasKeyboardMapping",
    b"hasfilter",
    b"isCheevosSupported",
    b"isNetplaySupported",
    b"manufacturer",
    b"name",
    b"releaseYear",
    b"showCheevos",
    b"showFavorites",
    b"showFlags",
    b"showGun",
    b"showManual",
    b"showParentFolder",
    b"showSaveStates",
    b"showSpinner",
    b"showTrackball",
    b"showWheel",
    b"theme",
];

/// The names of the property table, in the order of the old `std::map`.
pub fn property_names() -> &'static [&'static [u8]] {
    &PROPERTY_NAMES
}

/// Which boolean property the host gives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Flag {
    Collection = 0,
    ShowCheevosIcon = 1,
    ShowFavoritesIcon = 2,
    ShowParentFolder = 3,
    KeyboardMapping = 4,
    CheevosSupported = 5,
    NetplaySupported = 6,
}

/// Which number of `GameCountInfo` the host gives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum CountNumber {
    VisibleGames = 0,
    TotalGames = 1,
    PlayCount = 2,
    FavoriteCount = 3,
    HiddenCount = 4,
    GamesPlayed = 5,
}

/// Which text of `GameCountInfo` the host gives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum CountText {
    MostPlayed = 0,
    LastPlayedDate = 1,
}

/// What the theme of a system has for its logo.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum ThemeLogo {
    /// There is no theme.
    NoTheme,
    /// The theme has no logo image with a path.
    NoLogo,
    /// The path of the logo.
    Path(Vec<u8>),
}

/// What a property is worth, with the kinds of `BindableProperty`.
#[derive(Debug, PartialEq)]
pub enum Property<Bindable> {
    String(Vec<u8>),
    Path(Vec<u8>),
    Int(i32),
    /// A `float` of C++, kept as the `double` that `BindableProperty` stores.
    Float(f64),
    Bool(bool),
    /// The bindable that the binding follows; `None` is a null `IBindable*`.
    Bindable(Option<Bindable>),
    Null,
}

/// What the rules need of a `SystemData` and the rest of ES.
///
/// `Node` is a handle of the host: a `SystemData*` or whatever the host uses for one.
/// A missing count info (`None`) is the null `GameCountInfo*` that the old C++ returned when there
/// were no games to count; a null `Bindable` is still a `Bindable` property whose pointer is null.
pub trait Host {
    type Node: Copy + Eq;
    type Bindable: Copy + Eq;
    type Filter: Copy + Eq;
    type CountInfo: Copy + Eq;

    // Texts and values of a system
    fn name(&self, system: Self::Node) -> Vec<u8>;
    fn full_name(&self, system: Self::Node) -> Vec<u8>;
    fn manufacturer(&self, system: Self::Node) -> Vec<u8>;
    fn theme_folder(&self, system: Self::Node) -> Vec<u8>;
    fn release_year(&self, system: Self::Node) -> i32;
    fn hardware_type(&self, system: Self::Node) -> Vec<u8>;
    fn launch_command(&self, system: Self::Node) -> Vec<u8>;
    fn group(&self, system: Self::Node) -> Vec<u8>;
    fn flag(&self, system: Self::Node, flag: Flag) -> bool;
    fn bool_setting(&self, system: Self::Node, name: &[u8]) -> bool;
    fn show_flags(&self, system: Self::Node) -> i32;

    // Theme, filter index, collection bundle and groups
    fn theme_logo(&self, system: Self::Node) -> ThemeLogo;
    fn filter_index(&self, system: Self::Node) -> Option<Self::Filter>;
    fn filter_filtered(&self, index: Self::Filter) -> bool;
    fn filter_label(&self, index: Self::Filter) -> Vec<u8>;
    fn is_collections_bundle(&self, system: Self::Node) -> bool;
    fn root_child_count(&self, system: Self::Node) -> i32;
    fn group_child_count(&self, system: Self::Node) -> usize;

    // Counts of the games of a system, dates and local time formatting
    fn game_count_info(&self, system: Self::Node) -> Option<Self::CountInfo>;
    fn count_info_number(&self, info: Self::CountInfo, field: CountNumber) -> i32;
    fn count_info_play_time(&self, info: Self::CountInfo) -> i64;
    fn count_info_text(&self, info: Self::CountInfo, field: CountText) -> Vec<u8>;
    /// `Utils::Time::DateTime(text).getTime()`
    fn to_time(&self, text: &[u8]) -> i64;
    /// The local date of a timestamp, as `strftime("%x")` writes it.
    fn format_local_date(&self, time: i64) -> Vec<u8>;

    // Bindables
    fn system_bindable(&self, system: Self::Node) -> Option<Self::Bindable>;
    /// Lazily creates the `BindableRandom` of the system if it has none.
    fn random_bindable(&self, system: Self::Node) -> Option<Self::Bindable>;
}

/// What `SystemData::getProperty(name)` answers.
pub fn property<H: Host>(host: &H, system: H::Node, name: &[u8]) -> Property<H::Bindable> {
    if let Some(value) = table(host, system, name) {
        return value;
    }
    special(host, system, name)
}

fn table<H: Host>(host: &H, system: H::Node, name: &[u8]) -> Option<Property<H::Bindable>> {
    Some(match name {
        b"name" => Property::String(host.name(system)),
        b"fullName" => Property::String(host.full_name(system)),
        b"manufacturer" => Property::String(host.manufacturer(system)),
        b"theme" => Property::String(host.theme_folder(system)),
        b"releaseYear" => {
            let year = host.release_year(system);
            let text = if year <= 0 {
                Vec::new()
            } else {
                year.to_string().into_bytes()
            };
            Property::String(text)
        }
        b"hardwareType" => {
            let kind = host.hardware_type(system);
            let text = if kind.is_empty() {
                b"system".to_vec()
            } else {
                kind
            };
            Property::String(text)
        }
        b"command" => Property::String(host.launch_command(system)),
        b"group" => Property::String(host.group(system)),
        b"collection" => Property::Bool(host.flag(system, Flag::Collection)),
        b"showManual" => Property::Bool(host.bool_setting(system, b"ShowManualIcon")),
        b"showSaveStates" => Property::Bool(host.bool_setting(system, b"ShowSaveStates")),
        b"showCheevos" => Property::Bool(
            host.flag(system, Flag::ShowCheevosIcon)
                && host.bool_setting(system, b"ShowCheevosIcon"),
        ),
        b"showFlags" => Property::Int(host.show_flags(system)),
        b"showFavorites" => Property::Bool(host.flag(system, Flag::ShowFavoritesIcon)),
        b"showGun" => Property::Bool(host.bool_setting(system, b"ShowGunIconOnGames")),
        b"showWheel" => Property::Bool(host.bool_setting(system, b"ShowWheelIconOnGames")),
        b"showTrackball" => Property::Bool(host.bool_setting(system, b"ShowTrackballIconOnGames")),
        b"showSpinner" => Property::Bool(host.bool_setting(system, b"ShowSpinnerIconOnGames")),
        b"showParentFolder" => Property::Bool(host.flag(system, Flag::ShowParentFolder)),
        b"hasKeyboardMapping" => Property::Bool(host.flag(system, Flag::KeyboardMapping)),
        b"isCheevosSupported" => Property::Bool(host.flag(system, Flag::CheevosSupported)),
        b"isNetplaySupported" => Property::Bool(host.flag(system, Flag::NetplaySupported)),
        b"hasfilter" => has_filter(host, system),
        b"filter" => filter(host, system),
        _ => return None,
    })
}

fn has_filter<H: Host>(host: &H, system: H::Node) -> Property<H::Bindable> {
    let Some(index) = host.filter_index(system) else {
        return Property::Bool(false);
    };
    Property::Bool(host.filter_filtered(index))
}

fn filter<H: Host>(host: &H, system: H::Node) -> Property<H::Bindable> {
    let Some(index) = host.filter_index(system) else {
        return Property::String(Vec::new());
    };
    if host.filter_filtered(index) {
        Property::String(host.filter_label(index))
    } else {
        Property::String(Vec::new())
    }
}

fn special<H: Host>(host: &H, system: H::Node, name: &[u8]) -> Property<H::Bindable> {
    if name == b"ascollection" || name == b"asCollection" {
        return if host.flag(system, Flag::Collection) {
            Property::Bindable(host.system_bindable(system))
        } else {
            Property::Null
        };
    }

    if name == b"random" {
        return Property::Bindable(host.random_bindable(system));
    }

    if name == b"image" || name == b"logo" {
        match host.theme_logo(system) {
            ThemeLogo::NoTheme => {}
            ThemeLogo::NoLogo => return Property::Path(Vec::new()),
            ThemeLogo::Path(path) => return Property::Path(path),
        }
    }

    if name == b"subSystems" {
        if host.is_collections_bundle(system) {
            return Property::Int(host.root_child_count(system));
        }
        let count = host.group_child_count(system) as i32;
        return Property::Int(count.max(1));
    }

    statistics(host, system, name)
}

fn statistics<H: Host>(host: &H, system: H::Node, name: &[u8]) -> Property<H::Bindable> {
    let Some(info) = host.game_count_info(system) else {
        return Property::Null;
    };

    match name {
        b"total" => total(host, info),
        b"played" => Property::Int(host.count_info_number(info, CountNumber::PlayCount)),
        b"favorites" => Property::Int(host.count_info_number(info, CountNumber::FavoriteCount)),
        b"hidden" => Property::Int(host.count_info_number(info, CountNumber::HiddenCount)),
        b"gamesPlayed" => Property::Int(host.count_info_number(info, CountNumber::GamesPlayed)),
        b"mostPlayed" => Property::String(host.count_info_text(info, CountText::MostPlayed)),
        b"gameTime" => game_time(host, info),
        b"lastPlayedDate" => last_played_date(host, info),
        b"lastPlayedDateTime" => last_played_date_time(host, info),
        _ => Property::Null,
    }
}

fn total<H: Host>(host: &H, info: H::CountInfo) -> Property<H::Bindable> {
    let total = host.count_info_number(info, CountNumber::TotalGames);
    let visible = host.count_info_number(info, CountNumber::VisibleGames);
    match system_properties::total_text(total, visible) {
        Some(text) => Property::String(text),
        None => Property::Int(total),
    }
}

fn game_time<H: Host>(host: &H, info: H::CountInfo) -> Property<H::Bindable> {
    let seconds = host.count_info_play_time(info);
    if seconds == 0 {
        Property::Null
    } else {
        Property::String(system_properties::game_time_text(seconds))
    }
}

fn last_played_date<H: Host>(host: &H, info: H::CountInfo) -> Property<H::Bindable> {
    let date = host.count_info_text(info, CountText::LastPlayedDate);
    let time = host.to_time(&date);
    if time != 0 {
        Property::String(host.format_local_date(time))
    } else {
        Property::String(Vec::new())
    }
}

fn last_played_date_time<H: Host>(host: &H, info: H::CountInfo) -> Property<H::Bindable> {
    let date = host.count_info_text(info, CountText::LastPlayedDate);
    let time = host.to_time(&date);
    if time != 0 {
        Property::String(date)
    } else {
        Property::String(Vec::new())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;

    #[derive(Default)]
    struct TestSystem {
        name: Vec<u8>,
        full_name: Vec<u8>,
        manufacturer: Vec<u8>,
        theme_folder: Vec<u8>,
        release_year: i32,
        hardware_type: Vec<u8>,
        launch_command: Vec<u8>,
        group: Vec<u8>,
        collection: bool,
        show_cheevos_icon: bool,
        show_favorites_icon: bool,
        show_parent_folder: bool,
        keyboard_mapping: bool,
        cheevos_supported: bool,
        netplay_supported: bool,
        show_flags: i32,
        settings: HashMap<Vec<u8>, bool>,
        theme_logo: Option<ThemeLogo>,
        filter: Option<usize>,
        bundle: bool,
        root_children: i32,
        group_children: usize,
        count_info: Option<usize>,
        bindable: Option<usize>,
        random: Option<usize>,
    }

    #[derive(Default, Clone)]
    struct TestCountInfo {
        numbers: [i32; 6],
        play_time: i64,
        most_played: Vec<u8>,
        last_played: Vec<u8>,
    }

    #[derive(Default, Clone)]
    struct TestFilter {
        filtered: bool,
        label: Vec<u8>,
    }

    struct TestHost {
        systems: HashMap<usize, TestSystem>,
        infos: HashMap<usize, TestCountInfo>,
        filters: HashMap<usize, TestFilter>,
        times: HashMap<Vec<u8>, i64>,
        calls: Vec<String>,
    }

    impl Default for TestHost {
        fn default() -> Self {
            let mut systems = HashMap::new();
            systems.insert(
                1,
                TestSystem {
                    theme_logo: Some(ThemeLogo::NoTheme),
                    ..TestSystem::default()
                },
            );
            Self {
                systems,
                infos: HashMap::new(),
                filters: HashMap::new(),
                times: HashMap::new(),
                calls: Vec::new(),
            }
        }
    }

    impl TestHost {
        fn sys(&mut self, id: usize) -> &mut TestSystem {
            self.systems.entry(id).or_insert_with(|| TestSystem {
                theme_logo: Some(ThemeLogo::NoTheme),
                ..TestSystem::default()
            })
        }

        fn value(&mut self, id: usize, name: &[u8]) -> Property<usize> {
            self.calls.clear();
            property(self, id, name)
        }

        fn setting(&mut self, id: usize, name: &str, value: bool) {
            self.sys(id)
                .settings
                .insert(name.as_bytes().to_vec(), value);
        }
    }

    fn bytes<T: AsRef<[u8]>>(value: T) -> Vec<u8> {
        value.as_ref().to_vec()
    }

    impl Host for TestHost {
        type Node = usize;
        type Bindable = usize;
        type Filter = usize;
        type CountInfo = usize;

        fn name(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].name.clone()
        }

        fn full_name(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].full_name.clone()
        }

        fn manufacturer(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].manufacturer.clone()
        }

        fn theme_folder(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].theme_folder.clone()
        }

        fn release_year(&self, system: Self::Node) -> i32 {
            self.systems[&system].release_year
        }

        fn hardware_type(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].hardware_type.clone()
        }

        fn launch_command(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].launch_command.clone()
        }

        fn group(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].group.clone()
        }

        fn flag(&self, system: Self::Node, flag: Flag) -> bool {
            let system = &self.systems[&system];
            match flag {
                Flag::Collection => system.collection,
                Flag::ShowCheevosIcon => system.show_cheevos_icon,
                Flag::ShowFavoritesIcon => system.show_favorites_icon,
                Flag::ShowParentFolder => system.show_parent_folder,
                Flag::KeyboardMapping => system.keyboard_mapping,
                Flag::CheevosSupported => system.cheevos_supported,
                Flag::NetplaySupported => system.netplay_supported,
            }
        }

        fn bool_setting(&self, system: Self::Node, name: &[u8]) -> bool {
            self.systems[&system]
                .settings
                .get(name)
                .copied()
                .unwrap_or(false)
        }

        fn show_flags(&self, system: Self::Node) -> i32 {
            self.systems[&system].show_flags
        }

        fn theme_logo(&self, system: Self::Node) -> ThemeLogo {
            self.systems[&system]
                .theme_logo
                .clone()
                .unwrap_or(ThemeLogo::NoTheme)
        }

        fn filter_index(&self, system: Self::Node) -> Option<Self::Filter> {
            self.systems[&system].filter
        }

        fn filter_filtered(&self, index: Self::Filter) -> bool {
            self.filters[&index].filtered
        }

        fn filter_label(&self, index: Self::Filter) -> Vec<u8> {
            self.filters[&index].label.clone()
        }

        fn is_collections_bundle(&self, system: Self::Node) -> bool {
            self.systems[&system].bundle
        }

        fn root_child_count(&self, system: Self::Node) -> i32 {
            self.systems[&system].root_children
        }

        fn group_child_count(&self, system: Self::Node) -> usize {
            self.systems[&system].group_children
        }

        fn game_count_info(&self, system: Self::Node) -> Option<Self::CountInfo> {
            self.systems[&system].count_info
        }

        fn count_info_number(&self, info: Self::CountInfo, field: CountNumber) -> i32 {
            self.infos[&info].numbers[field as usize]
        }

        fn count_info_play_time(&self, info: Self::CountInfo) -> i64 {
            self.infos[&info].play_time
        }

        fn count_info_text(&self, info: Self::CountInfo, field: CountText) -> Vec<u8> {
            match field {
                CountText::MostPlayed => self.infos[&info].most_played.clone(),
                CountText::LastPlayedDate => self.infos[&info].last_played.clone(),
            }
        }

        fn to_time(&self, text: &[u8]) -> i64 {
            self.times.get(text).copied().unwrap_or(0)
        }

        fn format_local_date(&self, time: i64) -> Vec<u8> {
            format!("date:{time}").into_bytes()
        }

        fn system_bindable(&self, system: Self::Node) -> Option<Self::Bindable> {
            self.systems[&system].bindable.or(Some(system))
        }

        fn random_bindable(&self, system: Self::Node) -> Option<Self::Bindable> {
            self.systems[&system].random
        }
    }

    #[test]
    fn property_names_are_the_table() {
        let names = property_names();
        assert_eq!(names.len(), 24);
        assert!(names.windows(2).all(|pair| pair[0] < pair[1]));
        assert!(names.contains(&b"name".as_slice()));
        assert!(names.contains(&b"hasfilter".as_slice()));
        assert!(names.contains(&b"filter".as_slice()));
        assert!(!names.contains(&b"random".as_slice()));
        assert!(!names.contains(&b"ascollection".as_slice()));
    }

    #[test]
    fn table_properties() {
        let mut host = TestHost::default();
        {
            let sys = host.sys(1);
            sys.name = bytes("snes");
            sys.full_name = bytes("Super Nintendo");
            sys.manufacturer = bytes("Nintendo");
            sys.theme_folder = bytes("snes-theme");
            sys.release_year = 1990;
            sys.hardware_type = bytes("console");
            sys.launch_command = bytes("retroarch %ROM%");
            sys.group = bytes("nintendo");
            sys.collection = true;
            sys.show_favorites_icon = true;
            sys.show_flags = 2;
            sys.show_parent_folder = true;
            sys.keyboard_mapping = true;
            sys.cheevos_supported = true;
            sys.netplay_supported = true;
            sys.show_cheevos_icon = true;
        }
        host.setting(1, "ShowManualIcon", true);
        host.setting(1, "ShowSaveStates", true);
        host.setting(1, "ShowCheevosIcon", true);
        host.setting(1, "ShowGunIconOnGames", true);
        host.setting(1, "ShowWheelIconOnGames", true);
        host.setting(1, "ShowTrackballIconOnGames", true);
        host.setting(1, "ShowSpinnerIconOnGames", true);

        assert_eq!(host.value(1, b"name"), Property::String(bytes("snes")));
        assert_eq!(
            host.value(1, b"fullName"),
            Property::String(bytes("Super Nintendo"))
        );
        assert_eq!(
            host.value(1, b"manufacturer"),
            Property::String(bytes("Nintendo"))
        );
        assert_eq!(
            host.value(1, b"theme"),
            Property::String(bytes("snes-theme"))
        );
        assert_eq!(
            host.value(1, b"releaseYear"),
            Property::String(bytes("1990"))
        );
        assert_eq!(
            host.value(1, b"hardwareType"),
            Property::String(bytes("console"))
        );
        assert_eq!(
            host.value(1, b"command"),
            Property::String(bytes("retroarch %ROM%"))
        );
        assert_eq!(host.value(1, b"group"), Property::String(bytes("nintendo")));
        assert_eq!(host.value(1, b"collection"), Property::Bool(true));
        assert_eq!(host.value(1, b"showManual"), Property::Bool(true));
        assert_eq!(host.value(1, b"showSaveStates"), Property::Bool(true));
        assert_eq!(host.value(1, b"showCheevos"), Property::Bool(true));
        assert_eq!(host.value(1, b"showFlags"), Property::Int(2));
        assert_eq!(host.value(1, b"showFavorites"), Property::Bool(true));
        assert_eq!(host.value(1, b"showGun"), Property::Bool(true));
        assert_eq!(host.value(1, b"showWheel"), Property::Bool(true));
        assert_eq!(host.value(1, b"showTrackball"), Property::Bool(true));
        assert_eq!(host.value(1, b"showSpinner"), Property::Bool(true));
        assert_eq!(host.value(1, b"showParentFolder"), Property::Bool(true));
        assert_eq!(host.value(1, b"hasKeyboardMapping"), Property::Bool(true));
        assert_eq!(host.value(1, b"isCheevosSupported"), Property::Bool(true));
        assert_eq!(host.value(1, b"isNetplaySupported"), Property::Bool(true));
        assert_eq!(host.value(1, b"Name"), Property::Null);
    }

    #[test]
    fn release_year_and_hardware_type_edges() {
        let mut host = TestHost::default();
        for (year, expected) in [
            (i32::MIN, Vec::new()),
            (-1, Vec::new()),
            (0, Vec::new()),
            (1, bytes("1")),
            (i32::MAX, bytes("2147483647")),
        ] {
            host.sys(1).release_year = year;
            assert_eq!(host.value(1, b"releaseYear"), Property::String(expected));
        }

        host.sys(1).hardware_type = Vec::new();
        assert_eq!(
            host.value(1, b"hardwareType"),
            Property::String(bytes("system"))
        );
        host.sys(1).hardware_type = bytes(b"a\xff\0b");
        assert_eq!(
            host.value(1, b"hardwareType"),
            Property::String(bytes(b"a\xff\0b"))
        );
    }

    #[test]
    fn show_cheevos_is_short_circuited() {
        let mut host = TestHost::default();
        host.setting(1, "ShowCheevosIcon", true);
        host.sys(1).show_cheevos_icon = false;
        assert_eq!(host.value(1, b"showCheevos"), Property::Bool(false));
        host.sys(1).show_cheevos_icon = true;
        assert_eq!(host.value(1, b"showCheevos"), Property::Bool(true));
        host.setting(1, "ShowCheevosIcon", false);
        assert_eq!(host.value(1, b"showCheevos"), Property::Bool(false));
    }

    #[test]
    fn filter_properties() {
        let mut host = TestHost::default();
        host.filters.insert(
            10,
            TestFilter {
                filtered: false,
                label: bytes("label"),
            },
        );
        host.filters.insert(
            11,
            TestFilter {
                filtered: true,
                label: bytes(b"year:1990\xff"),
            },
        );

        assert_eq!(host.value(1, b"hasfilter"), Property::Bool(false));
        assert_eq!(host.value(1, b"filter"), Property::String(Vec::new()));

        host.sys(1).filter = Some(10);
        assert_eq!(host.value(1, b"hasfilter"), Property::Bool(false));
        assert_eq!(host.value(1, b"filter"), Property::String(Vec::new()));

        host.sys(1).filter = Some(11);
        assert_eq!(host.value(1, b"hasfilter"), Property::Bool(true));
        assert_eq!(
            host.value(1, b"filter"),
            Property::String(bytes(b"year:1990\xff"))
        );
        assert_eq!(host.value(1, b"hasFilter"), Property::Null);
    }

    #[test]
    fn collection_and_random_bindables() {
        let mut host = TestHost::default();
        assert_eq!(host.value(1, b"ascollection"), Property::Null);
        assert_eq!(host.value(1, b"asCollection"), Property::Null);
        host.sys(1).collection = true;
        host.sys(1).bindable = Some(77);
        assert_eq!(host.value(1, b"ascollection"), Property::Bindable(Some(77)));
        assert_eq!(host.value(1, b"asCollection"), Property::Bindable(Some(77)));

        host.sys(1).random = Some(88);
        assert_eq!(host.value(1, b"random"), Property::Bindable(Some(88)));
        host.sys(1).random = None;
        assert_eq!(host.value(1, b"random"), Property::Bindable(None));
    }

    #[test]
    fn theme_logo_properties() {
        let mut host = TestHost::default();
        let mut info = TestCountInfo::default();
        info.numbers[1] = 3;
        info.numbers[0] = 2;
        host.infos.insert(5, info);

        assert_eq!(host.value(1, b"image"), Property::Null);
        assert_eq!(host.value(1, b"logo"), Property::Null);
        host.sys(1).count_info = Some(5);
        assert_eq!(host.value(1, b"image"), Property::Null);
        assert_eq!(host.value(1, b"Logo"), Property::Null);

        host.sys(1).theme_logo = Some(ThemeLogo::NoLogo);
        assert_eq!(host.value(1, b"image"), Property::Path(Vec::new()));
        assert_eq!(host.value(1, b"logo"), Property::Path(Vec::new()));

        host.sys(1).theme_logo = Some(ThemeLogo::Path(bytes(b"/logo\xff.png")));
        assert_eq!(
            host.value(1, b"image"),
            Property::Path(bytes(b"/logo\xff.png"))
        );
        assert_eq!(
            host.value(1, b"logo"),
            Property::Path(bytes(b"/logo\xff.png"))
        );
    }

    #[test]
    fn sub_systems() {
        let mut host = TestHost::default();
        host.sys(1).group_children = 0;
        assert_eq!(host.value(1, b"subSystems"), Property::Int(1));
        host.sys(1).group_children = 1;
        assert_eq!(host.value(1, b"subSystems"), Property::Int(1));
        host.sys(1).group_children = 4;
        assert_eq!(host.value(1, b"subSystems"), Property::Int(4));
        host.sys(1).group_children = 0;
        host.sys(1).bundle = true;
        host.sys(1).root_children = 0;
        assert_eq!(host.value(1, b"subSystems"), Property::Int(0));
        host.sys(1).root_children = 7;
        assert_eq!(host.value(1, b"subSystems"), Property::Int(7));
        assert_eq!(host.value(1, b"subsystems"), Property::Null);
    }

    #[test]
    fn statistics_properties() {
        let mut host = TestHost::default();
        let mut info = TestCountInfo {
            numbers: [7, 10, 42, 3, 2, 5],
            play_time: 90_061,
            most_played: bytes(b"Best\0Game\xff"),
            last_played: bytes("20240102T030405"),
        };
        host.infos.insert(5, info.clone());
        host.times.insert(bytes("20240102T030405"), 123);
        host.sys(1).count_info = Some(5);

        assert_eq!(host.value(1, b"total"), Property::String(bytes("7 / 10")));
        assert_eq!(host.value(1, b"played"), Property::Int(42));
        assert_eq!(host.value(1, b"favorites"), Property::Int(3));
        assert_eq!(host.value(1, b"hidden"), Property::Int(2));
        assert_eq!(host.value(1, b"gamesPlayed"), Property::Int(5));
        assert_eq!(
            host.value(1, b"mostPlayed"),
            Property::String(bytes(b"Best\0Game\xff"))
        );
        assert_eq!(
            host.value(1, b"gameTime"),
            Property::String(bytes("01:01:01:01"))
        );
        assert_eq!(
            host.value(1, b"lastPlayedDate"),
            Property::String(bytes("date:123"))
        );
        assert_eq!(
            host.value(1, b"lastPlayedDateTime"),
            Property::String(bytes("20240102T030405"))
        );
        assert_eq!(host.value(1, b"Total"), Property::Null);
        assert_eq!(host.value(1, b"unknown"), Property::Null);

        info.numbers[0] = 10;
        host.infos.insert(6, info.clone());
        host.sys(1).count_info = Some(6);
        assert_eq!(host.value(1, b"total"), Property::Int(10));

        info.numbers[0] = 0;
        info.numbers[1] = 3;
        host.infos.insert(7, info.clone());
        host.sys(1).count_info = Some(7);
        assert_eq!(host.value(1, b"total"), Property::String(bytes("0 / 3")));

        info.play_time = 0;
        info.last_played = bytes("bad");
        host.infos.insert(8, info.clone());
        host.sys(1).count_info = Some(8);
        assert_eq!(host.value(1, b"gameTime"), Property::Null);
        assert_eq!(
            host.value(1, b"lastPlayedDate"),
            Property::String(Vec::new())
        );
        assert_eq!(
            host.value(1, b"lastPlayedDateTime"),
            Property::String(Vec::new())
        );

        info.play_time = -1;
        info.last_played = bytes("");
        host.infos.insert(9, info.clone());
        host.sys(1).count_info = Some(9);
        assert_eq!(host.value(1, b"gameTime"), Property::String(bytes("00:-1")));
        assert_eq!(
            host.value(1, b"lastPlayedDate"),
            Property::String(Vec::new())
        );

        host.sys(1).count_info = None;
        for name in [
            &b"total"[..],
            b"played",
            b"favorites",
            b"hidden",
            b"gamesPlayed",
            b"mostPlayed",
            b"gameTime",
            b"lastPlayedDate",
            b"lastPlayedDateTime",
            b"unknown",
        ] {
            assert_eq!(host.value(1, name), Property::Null, "{name:?}");
        }
    }

    #[test]
    fn statistics_do_not_format_when_time_is_zero() {
        let mut host = TestHost::default();
        host.infos.insert(
            5,
            TestCountInfo {
                last_played: bytes("20240102T030405"),
                ..TestCountInfo::default()
            },
        );
        host.sys(1).count_info = Some(5);
        assert_eq!(
            host.value(1, b"lastPlayedDate"),
            Property::String(Vec::new())
        );
        assert_eq!(
            host.value(1, b"lastPlayedDateTime"),
            Property::String(Vec::new())
        );
    }
}
