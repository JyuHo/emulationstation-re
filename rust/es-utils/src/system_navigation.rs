//! The navigation of the view of the systems: what a button does, the navigation bar and the information about a
//! system.

use crate::case;
use crate::settings_page::tr;
use crate::ui_texts::{self, Plural, Texts, Value};

/// The actions that a theme gives to the view of the systems.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Action {
    None,
    Netplay,
    NavigationBar,
    Search,
    Launch,
    Random,
    Previous,
    Next,
    Achievements,
}

pub fn named(name: &[u8]) -> Action {
    match name {
        b"netplay" => Action::Netplay,
        b"navigationbar" | b"back" => Action::NavigationBar,
        b"search" => Action::Search,
        b"launch" | b"open" => Action::Launch,
        b"random" => Action::Random,
        b"prev" => Action::Previous,
        b"next" => Action::Next,
        b"cheevos" => Action::Achievements,
        _ => Action::None,
    }
}

/// What the carousel of the systems is.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ListKind {
    None,
    TextList,
    Carousel,
}

/// The keys that move the carousel. `page_up` and `page_down` are those that are mapped like a direction, and
/// `mapped_page_up` and `mapped_page_down` those that are mapped to the page keys themselves.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Keys {
    pub left: bool,
    pub right: bool,
    pub up: bool,
    pub down: bool,
    pub page_up: bool,
    pub page_down: bool,
    pub mapped_page_up: bool,
    pub mapped_page_down: bool,
    pub l2: bool,
    pub r2: bool,
}

/// What the keys ask the carousel to do.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum MoveKind {
    None,
    By,
    FastForward,
    FastBackward,
    /// A direction key was released: the list stops where it is.
    Recenter,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Move {
    pub kind: MoveKind,
    pub by: i32,
}

/// The move of the carousel for these keys. `is_zero`: the value of the input is zero (a release). `horizontal`:
/// the carousel scrolls from left to right. `quick`: the QuickSystemSelect setting.
pub fn move_action(
    kind: ListKind,
    horizontal: bool,
    is_zero: bool,
    quick: bool,
    keys: &Keys,
) -> Move {
    let none = Move {
        kind: MoveKind::None,
        by: 0,
    };
    let by = |by| Move {
        kind: MoveKind::By,
        by,
    };
    if kind == ListKind::None {
        return none;
    }
    if is_zero {
        let any = keys.left
            || keys.right
            || keys.up
            || keys.down
            || keys.page_down
            || keys.page_up
            || keys.l2
            || keys.r2;
        return Move {
            kind: if any {
                MoveKind::Recenter
            } else {
                MoveKind::None
            },
            by: 0,
        };
    }
    if horizontal {
        if keys.left || keys.l2 {
            by(-1)
        } else if keys.right || keys.r2 {
            by(1)
        } else if (quick && keys.down) || keys.mapped_page_down {
            Move {
                kind: MoveKind::FastForward,
                by: 0,
            }
        } else if (quick && keys.up) || keys.mapped_page_up {
            Move {
                kind: MoveKind::FastBackward,
                by: 0,
            }
        } else {
            none
        }
    } else if keys.up || keys.l2 {
        by(-1)
    } else if keys.down || keys.r2 {
        by(1)
    } else if (quick && keys.right) || keys.mapped_page_down {
        Move {
            kind: MoveKind::FastForward,
            by: 0,
        }
    } else if (quick && keys.left) || keys.mapped_page_up {
        Move {
            kind: MoveKind::FastBackward,
            by: 0,
        }
    } else {
        none
    }
}

/// How a fast move of the systems finds its destination.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum FastGroup {
    /// Ten systems away.
    TenFurther,
    Manufacturer,
    Hardware,
}

pub fn fast_group(sort: &[u8], manufacturer_supported: bool, cursor: i32, count: i32) -> FastGroup {
    let known = matches!(sort, b"manufacturer" | b"hardware" | b"hardware-year");
    if !manufacturer_supported || cursor < 0 || cursor >= count || !known {
        FastGroup::TenFurther
    } else if sort == b"manufacturer" {
        FastGroup::Manufacturer
    } else {
        FastGroup::Hardware
    }
}

/// The selector that the navigation bar shows.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum BarKind {
    None,
    Letter,
    Manufacturer,
    Hardware,
    Decade,
}

pub fn bar_kind(sort: &[u8], manufacturer_supported: bool, has_grid_groups: bool) -> BarKind {
    if !manufacturer_supported || has_grid_groups {
        return BarKind::None;
    }
    match sort {
        b"alpha" => BarKind::Letter,
        b"manufacturer" | b"subgroup" => BarKind::Manufacturer,
        b"hardware" | b"hardware-year" => BarKind::Hardware,
        b"releaseDate" => BarKind::Decade,
        _ => BarKind::None,
    }
}

/// What the navigation bar of a system shows.
#[derive(Clone, Copy, Debug)]
pub struct BarSystem<'a> {
    pub visible: bool,
    pub is_collection: bool,
    pub full_name: &'a [u8],
    pub manufacturer: &'a [u8],
    pub hardware_type: &'a [u8],
    pub release_year: i32,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BarEntry {
    pub label: Vec<u8>,
    /// The full names of the visible systems of this group, separated by `, `.
    pub description: Vec<u8>,
    /// The place of the first visible system of the group among the visible systems.
    pub index: i32,
    pub selected: bool,
}

/// The label of a system in the navigation bar. `collections` and `unknown` are translated by the caller.
pub fn bar_label(kind: BarKind, system: &BarSystem, collections: &[u8], unknown: &[u8]) -> Vec<u8> {
    match kind {
        BarKind::None => Vec::new(),
        BarKind::Letter if system.is_collection => collections.to_vec(),
        BarKind::Letter => {
            let first = &system.full_name[..system.full_name.len().min(1)];
            case::upper(first)
        }
        BarKind::Manufacturer => system.manufacturer.to_vec(),
        BarKind::Hardware => system.hardware_type.to_vec(),
        BarKind::Decade => {
            if system.release_year == 0 {
                unknown.to_vec()
            } else {
                format!("{}'s", (system.release_year / 10) * 10).into_bytes()
            }
        }
    }
}

/// The same joining as `Utils::String::join`: no separator before an item while nothing was written yet.
fn join(items: impl Iterator<Item = Vec<u8>>, separator: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    for item in items {
        if !out.is_empty() {
            out.extend_from_slice(separator);
        }
        out.extend_from_slice(&item);
    }
    out
}

/// The entries of the navigation bar, in the order of the systems, one for each change of label.
pub fn bar_entries(
    kind: BarKind,
    systems: &[BarSystem],
    selected: Option<usize>,
    collections: &[u8],
    unknown: &[u8],
) -> Vec<BarEntry> {
    if kind == BarKind::None {
        return Vec::new();
    }
    let label_of = |system: &BarSystem| bar_label(kind, system, collections, unknown);
    let selected_label = selected
        .filter(|index| *index < systems.len())
        .map(|index| label_of(&systems[index]));
    let mut entries = Vec::new();
    let mut previous: Vec<u8> = b"*-*".to_vec();
    let mut index = 0;
    for system in systems {
        if !system.visible {
            continue;
        }
        let label = label_of(system);
        if previous != label {
            let names = systems
                .iter()
                .filter(|other| other.visible && label_of(other) == label)
                .map(|other| other.full_name.to_vec());
            entries.push(BarEntry {
                description: join(names, b", "),
                selected: selected_label.as_ref() == Some(&label),
                label: label.clone(),
                index,
            });
            previous = label;
        }
        index += 1;
    }
    entries
}

/// What the information of a system says.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum InfoKind {
    Configuration,
    Count,
    Collections,
    Items,
    Games,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Info {
    pub kind: InfoKind,
    pub count: i32,
}

/// The text shown for [`information`], with the plural chosen by gettext and cut at 255 bytes as the old buffer did.
pub fn information_text(info: Info, texts: &mut impl Texts) -> Vec<u8> {
    match info.kind {
        InfoKind::Configuration => texts.label(tr("CONFIGURATION")),
        InfoKind::Count => info.count.to_string().into_bytes(),
        InfoKind::Collections => count_text(Plural::Collections, info.count, texts),
        InfoKind::Items => count_text(Plural::Items, info.count, texts),
        InfoKind::Games => count_text(Plural::Games, info.count, texts),
    }
}

fn count_text(plural: Plural, count: i32, texts: &mut impl Texts) -> Vec<u8> {
    let template = texts.plural(plural, count);
    ui_texts::format_limited(&template, &[Value::Int(count)], 256)
}

/// What the view knows of the selected system, asked only when it is needed.
pub trait InformationProbe {
    fn is_game_system(&self) -> bool;
    fn is_group_system(&self) -> bool;
    fn game_count(&self) -> i32;
    /// The system is the bundle of the custom collections.
    fn is_bundle(&self) -> bool;
    fn collection_count(&self) -> i32;
    fn is_platform_ignore(&self) -> bool;
    fn is_collection(&self) -> bool;
}

/// The kind and the number of the information about a system. The texts and their plurals stay in C++.
pub fn information(probe: &impl InformationProbe, count_only: bool) -> Info {
    if !probe.is_game_system() && !probe.is_group_system() {
        return Info {
            kind: InfoKind::Configuration,
            count: 0,
        };
    }
    let game_count = probe.game_count();
    if count_only {
        return Info {
            kind: InfoKind::Count,
            count: game_count,
        };
    }
    if probe.is_bundle() {
        return Info {
            kind: InfoKind::Collections,
            count: probe.collection_count(),
        };
    }
    if probe.is_platform_ignore() && !probe.is_collection() {
        return Info {
            kind: InfoKind::Items,
            count: game_count,
        };
    }
    Info {
        kind: InfoKind::Games,
        count: game_count,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn theme_actions() {
        assert_eq!(named(b"netplay"), Action::Netplay);
        assert_eq!(named(b"back"), Action::NavigationBar);
        assert_eq!(named(b"navigationbar"), Action::NavigationBar);
        assert_eq!(named(b"open"), Action::Launch);
        assert_eq!(named(b"prev"), Action::Previous);
        assert_eq!(named(b"next"), Action::Next);
        assert_eq!(named(b"cheevos"), Action::Achievements);
        assert_eq!(named(b"unknown"), Action::None);
        assert_eq!(named(b""), Action::None);
    }

    #[test]
    fn moves_follow_the_shape_of_the_carousel() {
        let keys = |change: &dyn Fn(&mut Keys)| {
            let mut keys = Keys::default();
            change(&mut keys);
            keys
        };
        let move_of = |kind, horizontal, zero, quick, keys| {
            let action = move_action(kind, horizontal, zero, quick, &keys);
            (action.kind, action.by)
        };
        assert_eq!(
            move_of(ListKind::None, true, false, true, keys(&|k| k.left = true)),
            (MoveKind::None, 0)
        );
        let horizontal = |keys| move_of(ListKind::Carousel, true, false, true, keys);
        assert_eq!(horizontal(keys(&|k| k.l2 = true)), (MoveKind::By, -1));
        assert_eq!(horizontal(keys(&|k| k.r2 = true)), (MoveKind::By, 1));
        assert_eq!(
            horizontal(keys(&|k| k.down = true)),
            (MoveKind::FastForward, 0)
        );
        assert_eq!(
            horizontal(keys(&|k| k.up = true)),
            (MoveKind::FastBackward, 0)
        );
        assert_eq!(
            horizontal(keys(&|k| k.mapped_page_down = true)),
            (MoveKind::FastForward, 0)
        );
        assert_eq!(
            move_of(
                ListKind::Carousel,
                true,
                false,
                false,
                keys(&|k| k.down = true)
            ),
            (MoveKind::None, 0)
        );
        let vertical = |keys| move_of(ListKind::TextList, false, false, true, keys);
        assert_eq!(vertical(keys(&|k| k.up = true)), (MoveKind::By, -1));
        assert_eq!(vertical(keys(&|k| k.down = true)), (MoveKind::By, 1));
        assert_eq!(
            vertical(keys(&|k| k.right = true)),
            (MoveKind::FastForward, 0)
        );
        assert_eq!(
            vertical(keys(&|k| k.left = true)),
            (MoveKind::FastBackward, 0)
        );
        assert_eq!(
            move_of(
                ListKind::Carousel,
                true,
                true,
                true,
                keys(&|k| k.page_down = true)
            ),
            (MoveKind::Recenter, 0)
        );
        assert_eq!(
            move_of(
                ListKind::Carousel,
                true,
                true,
                true,
                keys(&|k| k.mapped_page_down = true)
            ),
            (MoveKind::None, 0)
        );
        assert_eq!(
            move_of(ListKind::TextList, false, true, true, keys(&|_| {})),
            (MoveKind::None, 0)
        );
    }

    #[test]
    fn fast_moves() {
        assert_eq!(
            (
                fast_group(b"manufacturer", true, 1, 4),
                fast_group(b"hardware", true, 1, 4),
                fast_group(b"hardware-year", true, 1, 4)
            ),
            (
                FastGroup::Manufacturer,
                FastGroup::Hardware,
                FastGroup::Hardware
            )
        );
        assert_eq!(fast_group(b"alpha", true, 1, 4), FastGroup::TenFurther);
        assert_eq!(
            fast_group(b"manufacturer", false, 1, 4),
            FastGroup::TenFurther
        );
        assert_eq!(
            fast_group(b"manufacturer", true, -1, 4),
            FastGroup::TenFurther
        );
        assert_eq!(
            fast_group(b"manufacturer", true, 4, 4),
            FastGroup::TenFurther
        );
    }

    fn system(name: &[u8], visible: bool) -> BarSystem<'_> {
        BarSystem {
            visible,
            is_collection: false,
            full_name: name,
            manufacturer: b"Sega",
            hardware_type: b"Console",
            release_year: 1990,
        }
    }

    #[test]
    fn navigation_bar() {
        assert_eq!(bar_kind(b"alpha", true, false), BarKind::Letter);
        assert_eq!(bar_kind(b"subgroup", true, false), BarKind::Manufacturer);
        assert_eq!(bar_kind(b"hardware-year", true, false), BarKind::Hardware);
        assert_eq!(bar_kind(b"releaseDate", true, false), BarKind::Decade);
        assert_eq!(bar_kind(b"alpha", false, false), BarKind::None);
        assert_eq!(bar_kind(b"alpha", true, true), BarKind::None);
        assert_eq!(bar_kind(b"other", true, false), BarKind::None);

        let collection = BarSystem {
            is_collection: true,
            ..system(b"favorites", true)
        };
        assert_eq!(
            bar_label(BarKind::Letter, &collection, b"COLLECTIONS", b"Unknown"),
            b"COLLECTIONS"
        );
        assert_eq!(
            bar_label(
                BarKind::Letter,
                &system(b"nes", true),
                b"COLLECTIONS",
                b"Unknown"
            ),
            b"N"
        );
        assert_eq!(
            bar_label(
                BarKind::Letter,
                &system("éa".as_bytes(), true),
                b"COLLECTIONS",
                b"Unknown"
            ),
            &b"\xc3"[..]
        );
        assert_eq!(
            bar_label(BarKind::Decade, &system(b"nes", true), b"c", b"Unknown"),
            b"1990's"
        );
        assert_eq!(
            bar_label(
                BarKind::Decade,
                &BarSystem {
                    release_year: 0,
                    ..system(b"nes", true)
                },
                b"c",
                b"Unknown"
            ),
            b"Unknown"
        );
        assert_eq!(
            bar_label(
                BarKind::Decade,
                &BarSystem {
                    release_year: -5,
                    ..system(b"nes", true)
                },
                b"c",
                b"Unknown"
            ),
            b"0's"
        );

        let systems = [
            system(b"nes", true),
            system(b"famicom", false),
            system(b"genesis", true),
            system(b"master system", true),
        ];
        let entries = bar_entries(
            BarKind::Letter,
            &systems,
            Some(2),
            b"COLLECTIONS",
            b"Unknown",
        );
        assert_eq!(
            entries,
            vec![
                BarEntry {
                    label: b"N".to_vec(),
                    description: b"nes".to_vec(),
                    index: 0,
                    selected: false,
                },
                BarEntry {
                    label: b"G".to_vec(),
                    description: b"genesis".to_vec(),
                    index: 1,
                    selected: true,
                },
                BarEntry {
                    label: b"M".to_vec(),
                    description: b"master system".to_vec(),
                    index: 2,
                    selected: false,
                },
            ]
        );
        assert!(bar_entries(BarKind::None, &systems, None, b"c", b"u").is_empty());

        let by_manufacturer = [
            BarSystem {
                manufacturer: b"Sega",
                ..system(b"one", true)
            },
            BarSystem {
                manufacturer: b"other",
                ..system(b"two", true)
            },
            BarSystem {
                manufacturer: b"Sega",
                ..system(b"three", true)
            },
            BarSystem {
                visible: false,
                full_name: b"gone",
                ..system(b"gone", false)
            },
        ];
        let entries = bar_entries(BarKind::Manufacturer, &by_manufacturer, None, b"c", b"u");
        assert_eq!(
            entries
                .iter()
                .map(|entry| (
                    entry.label.as_slice(),
                    entry.description.as_slice(),
                    entry.index
                ))
                .collect::<Vec<_>>(),
            vec![
                (&b"Sega"[..], &b"one, three"[..], 0),
                (&b"other"[..], &b"two"[..], 1),
                (&b"Sega"[..], &b"one, three"[..], 2)
            ]
        );
        // The first label is compared with the sentinel "*-*", as before.
        let sentinel = [BarSystem {
            manufacturer: b"*-*",
            ..system(b"one", true)
        }];
        assert!(bar_entries(BarKind::Manufacturer, &sentinel, None, b"c", b"u").is_empty());
    }

    struct Probe {
        game: bool,
        group: bool,
        count_only: bool,
        bundle: bool,
        collection_count: i32,
        ignore: bool,
        collection: bool,
        count: i32,
        calls: std::cell::RefCell<Vec<&'static str>>,
    }

    impl InformationProbe for Probe {
        fn is_game_system(&self) -> bool {
            self.calls.borrow_mut().push("game");
            self.game
        }
        fn is_group_system(&self) -> bool {
            self.calls.borrow_mut().push("group");
            self.group
        }
        fn game_count(&self) -> i32 {
            self.calls.borrow_mut().push("count");
            self.count
        }
        fn is_bundle(&self) -> bool {
            self.calls.borrow_mut().push("bundle");
            self.bundle
        }
        fn collection_count(&self) -> i32 {
            self.calls.borrow_mut().push("collections");
            self.collection_count
        }
        fn is_platform_ignore(&self) -> bool {
            self.calls.borrow_mut().push("ignore");
            self.ignore
        }
        fn is_collection(&self) -> bool {
            self.calls.borrow_mut().push("collection");
            self.collection
        }
    }

    #[test]
    fn information_texts() {
        let probe = |changes: &dyn Fn(&mut Probe)| {
            let mut probe = Probe {
                game: true,
                group: false,
                count_only: false,
                bundle: false,
                collection_count: 3,
                ignore: false,
                collection: false,
                count: 7,
                calls: std::cell::RefCell::new(Vec::new()),
            };
            changes(&mut probe);
            let info = information(&probe, probe.count_only);
            let calls = probe.calls.into_inner();
            (info.kind, info.count, calls)
        };
        assert_eq!(
            probe(&|p| {
                p.game = false;
                p.count_only = true;
            }),
            (InfoKind::Configuration, 0, vec!["game", "group"])
        );
        assert_eq!(
            probe(&|p| p.count_only = true),
            (InfoKind::Count, 7, vec!["game", "count"])
        );
        assert_eq!(
            probe(&|p| p.bundle = true),
            (
                InfoKind::Collections,
                3,
                vec!["game", "count", "bundle", "collections"]
            )
        );
        assert_eq!(
            probe(&|p| p.ignore = true),
            (
                InfoKind::Items,
                7,
                vec!["game", "count", "bundle", "ignore", "collection"]
            )
        );
        assert_eq!(
            probe(&|p| {
                p.ignore = true;
                p.collection = true;
            }),
            (
                InfoKind::Games,
                7,
                vec!["game", "count", "bundle", "ignore", "collection"]
            )
        );
        assert_eq!(
            probe(&|p| {
                p.game = false;
                p.group = true;
                p.count = -2;
            })
            .0,
            InfoKind::Games
        );
    }

    struct InfoTexts {
        plural: Vec<(Plural, i32)>,
        long: bool,
    }

    impl Texts for InfoTexts {
        fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
            if is_translated {
                b"CONFIG".to_vec()
            } else {
                text.to_vec()
            }
        }

        fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8> {
            self.plural.push((plural, count));
            if self.long {
                return b"long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i long %i".to_vec();
            }
            match plural {
                Plural::Collections => b"%i COLLECTION(S)".to_vec(),
                Plural::Items => b"%i ITEM(S)".to_vec(),
                Plural::Games => b"%i GAME(S)".to_vec(),
                _ => b"%i".to_vec(),
            }
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            text.to_vec()
        }
    }

    #[test]
    fn the_information_texts() {
        let mut texts = InfoTexts {
            plural: Vec::new(),
            long: false,
        };
        let info = |kind, count| Info { kind, count };
        assert_eq!(
            information_text(info(InfoKind::Configuration, 7), &mut texts),
            b"CONFIG"
        );
        assert_eq!(information_text(info(InfoKind::Count, 7), &mut texts), b"7");
        assert_eq!(
            information_text(info(InfoKind::Count, -12), &mut texts),
            b"-12"
        );
        assert_eq!(texts.plural, []);
        assert_eq!(
            information_text(info(InfoKind::Collections, 3), &mut texts),
            b"3 COLLECTION(S)"
        );
        assert_eq!(
            information_text(info(InfoKind::Items, 0), &mut texts),
            b"0 ITEM(S)"
        );
        assert_eq!(
            information_text(info(InfoKind::Games, 12), &mut texts),
            b"12 GAME(S)"
        );
        assert_eq!(
            texts.plural,
            [
                (Plural::Collections, 3),
                (Plural::Items, 0),
                (Plural::Games, 12)
            ]
        );
        let mut long = InfoTexts {
            plural: Vec::new(),
            long: true,
        };
        assert_eq!(
            information_text(info(InfoKind::Items, 4), &mut long).len(),
            255
        );
    }
}
