//! The page that gives keys of the keyboard to the buttons of a pad: its rows, and what changes in the mappings of a player.

use crate::case;
use crate::keyboard::Mapping;
use crate::settings_page::{tr, Label};
use crate::text::{split_any, trim, until_zero};
use std::collections::BTreeSet;

/// A button of a pad, as the page shows it.
#[derive(Debug, PartialEq, Eq)]
pub struct Button {
    pub name: &'static str,
    /// To translate with the context "joystick". Nothing for the buttons whose place depends on the settings of ES, that
    /// has their name and their picture.
    pub label: &'static str,
    pub picture: &'static str,
}

const fn button(name: &'static str, label: &'static str, picture: &'static str) -> Button {
    Button {
        name,
        label,
        picture,
    }
}

const HOTKEY: &Button = &BUTTONS[BUTTONS.len() - 1];

/// In the order of the page. The hotkey is only there with another button.
pub const BUTTONS: [Button; 25] = [
    button("up", "D-PAD UP", ":/help/dpad_up.svg"),
    button("down", "D-PAD DOWN", ":/help/dpad_down.svg"),
    button("left", "D-PAD LEFT", ":/help/dpad_left.svg"),
    button("right", "D-PAD RIGHT", ":/help/dpad_right.svg"),
    button("start", "START", ":/help/button_start.svg"),
    button("select", "SELECT", ":/help/button_select.svg"),
    button("a", "", ""),
    button("b", "", ""),
    button("x", "NORTH", ":/help/buttons_north.svg"),
    button("y", "WEST", ":/help/buttons_west.svg"),
    button("joystick1up", "LEFT ANALOG UP", ":/help/analog_up.svg"),
    button(
        "joystick1down",
        "LEFT ANALOG DOWN",
        ":/help/analog_down.svg",
    ),
    button(
        "joystick1left",
        "LEFT ANALOG LEFT",
        ":/help/analog_left.svg",
    ),
    button(
        "joystick1right",
        "LEFT ANALOG RIGHT",
        ":/help/analog_right.svg",
    ),
    button("joystick2up", "RIGHT ANALOG UP", ":/help/analog_up.svg"),
    button(
        "joystick2down",
        "RIGHT ANALOG DOWN",
        ":/help/analog_down.svg",
    ),
    button(
        "joystick2left",
        "RIGHT ANALOG LEFT",
        ":/help/analog_left.svg",
    ),
    button(
        "joystick2right",
        "RIGHT ANALOG RIGHT",
        ":/help/analog_right.svg",
    ),
    button("pageup", "LEFT SHOULDER", ":/help/button_l.svg"),
    button("pagedown", "RIGHT SHOULDER", ":/help/button_r.svg"),
    button("l2", "LEFT TRIGGER", ":/help/button_lt.svg"),
    button("r2", "RIGHT TRIGGER", ":/help/button_rt.svg"),
    button("l3", "LEFT STICK PRESS", ":/help/analog_thumb.svg"),
    button("r3", "RIGHT STICK PRESS", ":/help/analog_thumb.svg"),
    button("hotkey", "HOTKEY", ":/help/button_hotkey.svg"),
];

/// The buttons that the page always shows with the hotkey.
const WITH_HOTKEY: [&str; 5] = ["start", "a", "b", "x", "y"];

fn find(name: &[u8]) -> Option<&'static Button> {
    BUTTONS.iter().find(|button| button.name.as_bytes() == name)
}

/// The buttons of a name of the page: `hotkey + start`.
fn triggers(name: &[u8]) -> BTreeSet<Vec<u8>> {
    let mut found = BTreeSet::new();
    split_any(name, b" +", true, |part| {
        let part = trim(part);
        if !part.is_empty() {
            found.insert(part.to_vec());
        }
    });
    found
}

#[derive(Debug, PartialEq, Eq)]
pub struct Row {
    /// What `change` waits for.
    pub name: Vec<u8>,
    /// Several for a combination: the hotkey first.
    pub buttons: Vec<&'static Button>,
    /// The place of its mapping, if it has one.
    pub mapping: Option<usize>,
}

impl Row {
    fn new(names: &[&[u8]], mapping: Option<usize>) -> Self {
        Self {
            name: names.join(b" + ".as_slice()),
            buttons: names.iter().filter_map(|name| find(name)).collect(),
            mapping,
        }
    }

    pub fn is_combination(&self) -> bool {
        self.buttons.len() > 1
    }
}

/// The stick that moves the mouse: `joystick1`, `joystick2`, or nothing.
pub fn mouse(mappings: &[Mapping]) -> &[u8] {
    let mouse = mappings.iter().filter(|mapping| mapping.kind == b"mouse");
    let mut sticks = mouse.filter_map(|mapping| mapping.triggers.first());
    sticks.next().map_or(b"", Vec::as_slice)
}

/// The rows of the page: the buttons, then the combinations. Only those that have a key if nothing can be changed.
pub fn rows(mappings: &[Mapping], is_editable: bool) -> Vec<Row> {
    let mouse = mouse(mappings);
    let is_for = |mapping: &Mapping, names: &[&[u8]]| {
        let triggers = &mapping.triggers;
        triggers.len() == names.len() && names.iter().all(|name| triggers.contains(*name))
    };
    let place = |names: &[&[u8]]| mappings.iter().position(|mapping| is_for(mapping, names));
    let hotkey = HOTKEY.name.as_bytes();
    let single = BUTTONS.iter().map(|button| vec![button.name.as_bytes()]);
    let double = WITH_HOTKEY.iter().map(|name| vec![hotkey, name.as_bytes()]);
    let known: Vec<Vec<&[u8]>> = single
        .filter(|names| names[0] != hotkey)
        .filter(|names| mouse.is_empty() || !names[0].starts_with(mouse))
        .chain(double)
        .collect();

    let others = mappings.iter().enumerate().filter(|(_, mapping)| {
        mapping.triggers.len() > 1 && !known.iter().any(|names| is_for(mapping, names))
    });
    let others = others.map(|(at, mapping)| {
        let mut names: Vec<&[u8]> = mapping.triggers.iter().map(Vec::as_slice).collect();
        names.sort_by_key(|name| *name != hotkey);
        Row::new(&names, Some(at))
    });
    let known = known.iter().map(|names| Row::new(names, place(names)));
    known
        .chain(others)
        .filter(|row| !row.buttons.is_empty())
        .filter(|row| {
            is_editable
                || row
                    .mapping
                    .is_some_and(|at| !mappings[at].targets.is_empty())
        })
        .collect()
}

/// What the user does with a row.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Change {
    /// Without keys, the mapping goes.
    Keys(BTreeSet<Vec<u8>>),
    Description(Vec<u8>),
}

/// Changes the mapping of a row. False if nothing is different.
pub fn change(mappings: &mut Vec<Mapping>, name: &[u8], change: Change) -> bool {
    let triggers = triggers(name);
    if triggers.is_empty() {
        return false;
    }
    let place = mappings
        .iter()
        .position(|mapping| mapping.triggers == triggers);
    match (place, change) {
        (Some(place), Change::Keys(keys)) if keys.is_empty() => {
            mappings.remove(place);
            true
        }
        (Some(place), Change::Keys(keys)) => {
            let is_changed = mappings[place].targets != keys;
            mappings[place].targets = keys;
            is_changed
        }
        (Some(place), Change::Description(text)) => {
            let is_changed = mappings[place].description != text;
            mappings[place].description = text;
            is_changed
        }
        (None, Change::Keys(targets)) if !targets.is_empty() => {
            mappings.push(Mapping {
                triggers,
                kind: b"key".to_vec(),
                targets,
                ..Mapping::default()
            });
            true
        }
        (None, _) => false,
    }
}

/// Moves the mouse with a stick, or not any more without a name. The stick then gives no key. False if nothing is
/// different.
pub fn set_mouse(mappings: &mut Vec<Mapping>, stick: &[u8]) -> bool {
    if mouse(mappings) == stick {
        return false;
    }
    mappings.retain(|mapping| {
        let is_from_stick = |name: &Vec<u8>| !stick.is_empty() && name.starts_with(stick);
        let is_replaced = mapping.kind == b"key" && mapping.triggers.iter().any(is_from_stick);
        mapping.kind != b"mouse" && !is_replaced
    });
    if !stick.is_empty() {
        mappings.push(Mapping {
            triggers: [stick.to_vec()].into(),
            kind: b"mouse".to_vec(),
            ..Mapping::default()
        });
    }
    true
}

/// A tab of the page: a player, which the row names by its number.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Tab {
    pub label: Label,
    pub id: &'static str,
}

const PLAYERS: [Tab; 4] = [
    Tab {
        label: tr("PLAYER 1"),
        id: "0",
    },
    Tab {
        label: tr("PLAYER 2"),
        id: "1",
    },
    Tab {
        label: tr("PLAYER 3"),
        id: "2",
    },
    Tab {
        label: tr("PLAYER 4"),
        id: "3",
    },
];

/// The tabs: player one always, then the other players who have keys, or all of them when the page can be changed.
pub fn tabs(is_editable: bool, has_mappings: [bool; 3]) -> Vec<Tab> {
    let mut list = vec![PLAYERS[0]];
    for (place, has) in has_mappings.into_iter().enumerate() {
        if is_editable || has {
            list.push(PLAYERS[place + 1]);
        }
    }
    list
}

/// The columns of one row of the page, from the height of its text and the width shared by the page.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct EntryLayout {
    pub has_combinations: bool,
    pub icon_max_width: f32,
    pub icon_max_height: f32,
    pub icon_percent: f32,
    pub spacer_percent: f32,
    pub title_column: i32,
    pub title_percent: f32,
    pub targets_percent: f32,
    pub row_height: f32,
}

/// The columns are fractions of the window width, so that the targets and descriptions line up on every row. A
/// combination inserts a narrow column for its second icon and shifts the labels one column to the right.
pub fn entry_layout(text_height: f32, has_combinations: bool, window_width: f32) -> EntryLayout {
    let h = text_height;
    let icon = h * 1.15 / window_width;
    let mut width = icon;
    let title_column = if has_combinations {
        width += icon;
        width += 0.015_f32;
        3
    } else {
        width += 0.015_f32;
        2
    };
    let title_percent = (window_width * (0.42_f32 - width)) / window_width;
    EntryLayout {
        has_combinations,
        icon_max_width: h,
        icon_max_height: h * 0.80,
        icon_percent: icon,
        spacer_percent: 0.015,
        title_column,
        title_percent,
        targets_percent: 0.32,
        row_height: h,
    }
}

/// The size and the place of the page. Full-screen menus keep the screen width; the others use the width shared with
/// the rows and 87.5 % of the height.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Page {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
    pub window_width: f32,
}

pub fn window_width(screen_width: f32, screen_height: f32) -> f32 {
    let across = (screen_width * 0.73) as i32;
    (screen_height as i32).max(across) as f32
}

pub fn page(screen_width: f32, screen_height: f32, full_screen: bool) -> Page {
    let shared = window_width(screen_width, screen_height);
    let (width, height) = if full_screen {
        (screen_width, screen_height)
    } else {
        (shared, screen_height * 0.875)
    };
    Page {
        width,
        height,
        x: (screen_width - width) / 2.0,
        y: (screen_height - height) / 2.0,
        window_width: shared,
    }
}

/// The heights of the rows of the page and of its header.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Rows {
    pub title: f32,
    pub subtitle: f32,
    pub spacing: f32,
    pub first: f32,
    pub tabs: f32,
    pub buttons: f32,
}

pub fn page_rows(
    screen_height: f32,
    size_height: f32,
    title_height: f32,
    subtitle_height: f32,
    has_tabs: bool,
    buttons_height: f32,
) -> Rows {
    let spacing = size_height * 0.03;
    Rows {
        title: title_height,
        subtitle: subtitle_height,
        spacing,
        first: title_height + spacing + subtitle_height + screen_height * 0.0637,
        tabs: if has_tabs {
            title_height + spacing
        } else {
            0.00001
        },
        buttons: buttons_height,
    }
}

/// What the row of the mouse can be: a choice when the page can be changed, the chosen stick as a text when it is
/// known, or nothing.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum MouseRow {
    Hidden,
    Choice,
    Text,
}

pub fn mouse_row(is_editable: bool, stick: &[u8]) -> MouseRow {
    if is_editable {
        MouseRow::Choice
    } else if stick.is_empty() {
        MouseRow::Hidden
    } else {
        MouseRow::Text
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MouseChoice {
    pub label: Label,
    pub value: &'static str,
}

pub fn mouse_choices(stick: &[u8]) -> Vec<(MouseChoice, bool)> {
    [
        (MouseChoice {
            label: tr("NO"),
            value: "",
        }),
        (MouseChoice {
            label: tr("LEFT ANALOG STICK"),
            value: "joystick1",
        }),
        (MouseChoice {
            label: tr("RIGHT ANALOG STICK"),
            value: "joystick2",
        }),
    ]
    .into_iter()
    .map(|choice| {
        let selected = choice.value.as_bytes() == stick;
        (choice, selected)
    })
    .collect()
}

/// The name of the stick that moves the mouse, as the page reads it without choices: only the left one is named.
pub fn mouse_text(stick: &[u8]) -> Label {
    if stick == b"joystick1" {
        tr("LEFT ANALOG STICK")
    } else {
        tr("RIGHT ANALOG STICK")
    }
}

/// A prompt of the help bar of the page: its button and its translated label.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HelpPromptInfo {
    pub button: &'static str,
    pub label: Label,
}

/// The prompts of the help bar, in their order.
pub fn help_prompts(has_selection: bool) -> Vec<HelpPromptInfo> {
    help_actions(has_selection)
        .into_iter()
        .map(|action| match action {
            HelpAction::Back => HelpPromptInfo {
                button: "back",
                label: tr("BACK"),
            },
            HelpAction::Save => HelpPromptInfo {
                button: "start",
                label: tr("SAVE"),
            },
            HelpAction::Delete => HelpPromptInfo {
                button: "x",
                label: tr("DELETE MAPPING"),
            },
            HelpAction::EditDescription => HelpPromptInfo {
                button: "y",
                label: tr("EDIT DESCRIPTION"),
            },
        })
        .collect()
}

/// An action of the help bar of the page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum HelpAction {
    Back,
    Save,
    Delete,
    EditDescription,
}

pub fn help_actions(has_selection: bool) -> Vec<HelpAction> {
    let mut actions = vec![HelpAction::Back, HelpAction::Save];
    if has_selection {
        actions.push(HelpAction::Delete);
        actions.push(HelpAction::EditDescription);
    }
    actions
}

/// True when a row starts the group of the combinations.
pub fn starts_combinations(buttons: usize, is_editable: bool, has_combinations: bool) -> bool {
    buttons > 1 && is_editable && !has_combinations
}

/// A button of a row of the keyboard mappings, as `EsKeyButton`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SignButton<'a> {
    pub name: &'a [u8],
    /// Empty for the buttons whose name and picture depend on the settings of ES.
    pub label: &'a [u8],
    pub picture: &'a [u8],
}

/// The pictures and the label of the buttons of a row.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Signs {
    pub label: Vec<u8>,
    pub pictures: Vec<Vec<u8>>,
}

/// The label of a row in capitals with ` + ` between its buttons, and the picture of each one.
/// `display_name` and `picture` give the name and picture of the buttons placed by the settings;
/// `joystick` is `pgettext("joystick", ...)`.
pub fn signs(
    buttons: &[SignButton],
    mut display_name: impl FnMut(&[u8]) -> Vec<u8>,
    mut picture: impl FnMut(&[u8]) -> Vec<u8>,
    mut joystick: impl FnMut(&[u8]) -> Vec<u8>,
) -> Signs {
    let mut label = Vec::new();
    let mut pictures = Vec::with_capacity(buttons.len());
    for (index, button) in buttons.iter().enumerate() {
        let is_moving = button.label.is_empty();
        let words = if is_moving {
            display_name(button.name)
        } else {
            button.label.to_vec()
        };
        if index > 0 {
            label.extend_from_slice(b" + ");
        }
        label.extend_from_slice(&case::upper(&joystick(until_zero(&words))));
        pictures.push(if is_moving {
            picture(button.name)
        } else {
            button.picture.to_vec()
        });
    }
    Signs { label, pictures }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn set(names: &[&str]) -> BTreeSet<Vec<u8>> {
        names.iter().map(|name| name.as_bytes().to_vec()).collect()
    }

    fn key(triggers: &[&str], target: &str) -> Mapping {
        Mapping {
            triggers: set(triggers),
            kind: b"key".to_vec(),
            targets: set(&[target]),
            ..Mapping::default()
        }
    }

    fn names(rows: &[Row]) -> Vec<String> {
        let name = |row: &Row| String::from_utf8(row.name.clone()).unwrap();
        rows.iter().map(name).collect()
    }

    #[test]
    fn all_the_buttons_can_be_changed() {
        let rows = rows(&[], true);
        assert_eq!(rows.len(), 24 + 5);
        assert_eq!(rows[0].name, b"up");
        assert_eq!(rows[24].name, b"hotkey + start");
        assert!(rows[24].is_combination() && !rows[23].is_combination());
        assert_eq!(rows[24].buttons[0], HOTKEY);
    }

    #[test]
    fn only_the_keys_are_seen_without_changes() {
        let mappings = [
            key(&["b"], "KEY_ENTER"),
            key(&["l2", "hotkey"], "KEY_F4"),
            key(&["hotkey", "start"], "KEY_ESC"),
            key(&["what", "ever"], "KEY_A"),
        ];
        let rows = rows(&mappings, false);
        assert_eq!(names(&rows), ["b", "hotkey + start", "hotkey + l2"]);
        assert_eq!(rows[2].mapping, Some(1));
        assert_eq!(rows[2].buttons.len(), 2);
    }

    #[test]
    fn a_stick_that_moves_the_mouse_is_not_shown() {
        let mut mappings = vec![
            key(&["joystick1up"], "KEY_UP"),
            key(&["joystick1up", "l2"], "KEY_A"),
            key(&["joystick2up"], "KEY_B"),
        ];
        assert!(set_mouse(&mut mappings, b"joystick1"));
        assert!(!set_mouse(&mut mappings, b"joystick1"));
        assert_eq!(mouse(&mappings), b"joystick1");
        assert_eq!(mappings.len(), 2);
        assert_eq!(rows(&mappings, true).len(), 20 + 5);
        assert!(set_mouse(&mut mappings, b""));
        assert_eq!(mappings, [key(&["joystick2up"], "KEY_B")]);
        assert!(!set_mouse(&mut mappings, b""));
    }

    #[test]
    fn a_mapping_is_made_changed_and_removed() {
        let mut mappings = Vec::new();
        let keys = |name| Change::Keys(set(&[name]));
        assert!(!change(
            &mut mappings,
            b"b",
            Change::Description(b"x".into())
        ));
        assert!(change(&mut mappings, b"hotkey + b", keys("KEY_A")));
        assert_eq!(mappings, [key(&["b", "hotkey"], "KEY_A")]);
        assert!(!change(&mut mappings, b"b+hotkey", keys("KEY_A")));
        assert!(change(&mut mappings, b"hotkey + b", keys("KEY_B")));
        let quit = Change::Description(b"Quit".to_vec());
        assert!(change(&mut mappings, b"hotkey + b", quit.clone()));
        assert!(!change(&mut mappings, b"hotkey + b", quit));
        let nothing = Change::Keys(BTreeSet::new());
        assert!(!change(&mut mappings, b"b", nothing.clone()));
        assert!(!change(&mut mappings, b" + ", keys("KEY_B")));
        assert!(change(&mut mappings, b"hotkey + b", nothing));
        assert!(mappings.is_empty());
    }
    #[test]
    fn the_tabs_show_the_players_with_keys_or_all_of_them() {
        let labels = |tabs: Vec<Tab>| -> Vec<&'static str> {
            tabs.into_iter().map(|tab| tab.label.text).collect()
        };
        assert_eq!(labels(tabs(false, [false; 3])), ["PLAYER 1"]);
        assert_eq!(
            labels(tabs(false, [true, false, true])),
            ["PLAYER 1", "PLAYER 2", "PLAYER 4"]
        );
        assert_eq!(
            labels(tabs(true, [false; 3])),
            ["PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"]
        );
        assert!(tabs(false, [false; 3])[0].label.is_translated);
        assert_eq!(tabs(false, [true, true, true])[3].id, "3");
    }

    #[test]
    fn the_columns_shift_for_a_combination() {
        let single = entry_layout(20.0, false, 1000.0);
        assert_eq!(single.icon_max_width, 20.0);
        assert_eq!(single.icon_max_height, 16.0);
        let icon = 20.0_f32 * 1.15 / 1000.0;
        assert!((single.icon_percent - icon).abs() < 1e-9);
        assert_eq!(single.spacer_percent, 0.015);
        assert_eq!(single.title_column, 2);
        let title = (1000.0_f32 * (0.42 - (icon + 0.015))) / 1000.0;
        assert!((single.title_percent - title).abs() < 1e-6);
        assert_eq!(single.targets_percent, 0.32);
        assert_eq!(single.row_height, 20.0);

        let combi = entry_layout(20.0, true, 1000.0);
        assert_eq!(combi.title_column, 3);
        let title = (1000.0_f32 * (0.42 - (icon + icon + 0.015))) / 1000.0;
        assert!((combi.title_percent - title).abs() < 1e-6);
        assert!(combi.title_percent < single.title_percent);
    }

    #[test]
    fn the_page_keeps_the_shared_width() {
        assert_eq!(window_width(1920.0, 1080.0), 1401.0);
        assert_eq!(window_width(1000.0, 1080.0), 1080.0);
        assert_eq!(window_width(100.0, 400.0), 400.0);
        let full = page(1920.0, 1080.0, true);
        assert_eq!(
            (full.width, full.height, full.x, full.y),
            (1920.0, 1080.0, 0.0, 0.0)
        );
        let window = page(1920.0, 1080.0, false);
        assert_eq!(window.width, 1401.0);
        assert_eq!(window.height, 945.0);
        assert_eq!(window.x, 259.5);
        assert_eq!(window.y, 67.5);
        assert_eq!(window.window_width, 1401.0);
    }

    #[test]
    fn the_rows_of_the_page() {
        let rows = page_rows(1080.0, 945.0, 30.0, 20.0, true, 50.0);
        let spacing = 945.0_f32 * 0.03;
        assert_eq!(rows.spacing, spacing);
        assert!((rows.first - (30.0 + spacing + 20.0 + 1080.0 * 0.0637)).abs() < 1e-3);
        assert_eq!(rows.tabs, 30.0 + spacing);
        assert_eq!(rows.buttons, 50.0);
        let no_tabs = page_rows(1080.0, 945.0, 30.0, 20.0, false, 50.0);
        assert_eq!(no_tabs.tabs, 0.00001);
    }

    #[test]
    fn the_mouse_row_follows_the_edition_and_the_stick() {
        assert_eq!(mouse_row(true, b""), MouseRow::Choice);
        assert_eq!(mouse_row(true, b"joystick2"), MouseRow::Choice);
        assert_eq!(mouse_row(false, b""), MouseRow::Hidden);
        assert_eq!(mouse_row(false, b"joystick1"), MouseRow::Text);
        let choices = mouse_choices(b"joystick1");
        assert_eq!(choices.len(), 3);
        assert_eq!(choices[0].0.value, "");
        assert_eq!(choices[1].0.value, "joystick1");
        assert_eq!(choices[2].0.value, "joystick2");
        assert_eq!(
            choices
                .iter()
                .map(|(_, chosen)| *chosen)
                .collect::<Vec<_>>(),
            [false, true, false]
        );
        assert!(mouse_choices(b"other").iter().all(|(_, chosen)| !chosen));
        assert_eq!(mouse_text(b"joystick1").text, "LEFT ANALOG STICK");
        assert_eq!(mouse_text(b"joystick2").text, "RIGHT ANALOG STICK");
        assert_eq!(mouse_text(b"other").text, "RIGHT ANALOG STICK");
    }

    #[test]
    fn the_help_actions_and_the_combinations_group() {
        assert_eq!(help_actions(false), [HelpAction::Back, HelpAction::Save]);
        assert_eq!(
            help_actions(true),
            [
                HelpAction::Back,
                HelpAction::Save,
                HelpAction::Delete,
                HelpAction::EditDescription
            ]
        );
        let prompts = help_prompts(true);
        assert_eq!(prompts.len(), 4);
        assert_eq!(prompts[0].button, "back");
        assert_eq!(prompts[0].label, tr("BACK"));
        assert_eq!(prompts[2].button, "x");
        assert_eq!(prompts[2].label, tr("DELETE MAPPING"));
        assert_eq!(help_prompts(false).len(), 2);
        assert!(starts_combinations(2, true, false));
        assert!(!starts_combinations(2, true, true));
        assert!(!starts_combinations(2, false, false));
        assert!(!starts_combinations(1, true, false));
    }

    #[test]
    fn the_signs_of_a_row_join_the_buttons() {
        let buttons = [
            SignButton {
                name: b"a",
                label: b"",
                picture: b"",
            },
            SignButton {
                name: b"start",
                label: b"start",
                picture: b":/help/button_start.svg",
            },
            SignButton {
                name: b"l2",
                label: b"left trigger",
                picture: b":/help/button_lt.svg",
            },
        ];
        let found = signs(
            &buttons,
            |name| {
                if name == b"a" {
                    b"south".to_vec()
                } else {
                    name.to_vec()
                }
            },
            |name| [b":/help/".as_slice(), name, b".svg"].concat(),
            |text| {
                let mut out = b"joy:".to_vec();
                out.extend_from_slice(text);
                out
            },
        );
        assert_eq!(
            found.label,
            "JOY:SOUTH + JOY:START + JOY:LEFT TRIGGER".as_bytes()
        );
        assert_eq!(
            found.pictures,
            [
                b":/help/a.svg".to_vec(),
                b":/help/button_start.svg".to_vec(),
                b":/help/button_lt.svg".to_vec()
            ]
        );
        assert_eq!(
            signs(&[], |_| vec![], |_| vec![], |_| vec![]),
            Signs {
                label: Vec::new(),
                pictures: Vec::new()
            }
        );
        // The joystick context only sees the text before a zero byte, as pgettext does.
        let found = signs(
            &[SignButton {
                name: b"up",
                label: b"up\0down",
                picture: b"p",
            }],
            |_| unreachable!(),
            |_| unreachable!(),
            |text| text.to_vec(),
        );
        assert_eq!(found.label, b"UP");
        assert_eq!(found.pictures, [b"p".to_vec()]);
        // A missing label leaves an empty translated button, still joined.
        let found = signs(
            &[
                SignButton {
                    name: b"a",
                    label: b"",
                    picture: b"",
                },
                SignButton {
                    name: b"b",
                    label: b"",
                    picture: b"",
                },
            ],
            |_| b"".to_vec(),
            |name| name.to_vec(),
            case::upper,
        );
        assert_eq!(found.label, b" + ");
        assert_eq!(found.pictures, [b"a".to_vec(), b"b".to_vec()]);
    }
}
