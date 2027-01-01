//! The page that customizes a theme, or the list of the games of one system.

use crate::settings_page::{tr, Label};

/// How the value for all the systems is kept, and shown under the one of the system.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Common {
    /// `ShowTags`, `ShowFlags`: the number of the choice, or the first one.
    Choice,
    Switch,
    Number,
    /// The text of the value, in capitals.
    Text,
}

/// What a system can have in its own way. The setting is `<system>.<key>`.
#[derive(Clone, Copy, Debug)]
pub struct ListOption {
    /// The title of the rows from here.
    pub group: Option<Label>,
    pub label: Label,
    pub key: &'static str,
    pub common: Common,
    choices: &'static [(Label, &'static str)],
    /// Up to this number after the choices, or 0.
    numbers: u32,
    /// The games are looked for again, or else only their list is made again.
    pub reloads_games: bool,
    /// The names of the games were kept.
    pub resets_names: bool,
}

const AUTO: (Label, &str) = (tr("AUTO"), "");
const AUTO_CHOICE: (Label, &str) = (tr("AUTO"), "auto");
const YES_NO: &[(Label, &str)] = &[AUTO, (tr("YES"), "1"), (tr("NO"), "0")];
const FOLDERS: &[(Label, &str)] = &[
    AUTO,
    (tr("always"), "always"),
    (tr("never"), "never"),
    (tr("having multiple games"), "having multiple games"),
];
const TAGS: &[(Label, &str)] = &[
    AUTO_CHOICE,
    (tr("BEFORE NAME"), "0"),
    (tr("AFTER NAME"), "1"),
    (tr("NO"), "2"),
];
const FLAGS: &[(Label, &str)] = &[
    AUTO_CHOICE,
    (tr("NO"), "0"),
    (tr("BEFORE NAME"), "1"),
    (tr("AFTER NAME"), "2"),
];

const fn list(
    label: Label,
    key: &'static str,
    common: Common,
    choices: &'static [(Label, &'static str)],
) -> ListOption {
    ListOption {
        group: None,
        label,
        key,
        common,
        choices,
        numbers: 0,
        reloads_games: false,
        resets_names: false,
    }
}

const fn switch(label: Label, key: &'static str) -> ListOption {
    list(label, key, Common::Switch, YES_NO)
}

impl ListOption {
    const fn under(mut self, group: Label) -> Self {
        self.group = Some(group);
        self
    }
}

pub const LIST_OPTIONS: &[ListOption] = &[
    switch(tr("SHOW FAVORITES ON TOP"), "FavoritesFirst").under(tr("GAMELIST OPTIONS")),
    switch(tr("SHOW HIDDEN FILES"), "ShowHiddenFiles"),
    ListOption {
        numbers: 10,
        reloads_games: true,
        ..list(
            tr("DIRECTORY DEPTH TO INDEX"),
            "IndexDirectoryDepth",
            Common::Number,
            &[AUTO, (tr("UNLIMITED"), "0")],
        )
    },
    list(tr("SHOW FOLDERS"), "FolderViewMode", Common::Text, FOLDERS),
    switch(tr("SHOW '..' PARENT FOLDER"), "ShowParentFolder"),
    list(tr("SHOW TAGS ICONS"), "ShowTags", Common::Choice, TAGS).under(tr("ICONS")),
    list(tr("SHOW REGION FLAG"), "ShowFlags", Common::Choice, FLAGS),
    switch(tr("SHOW SAVESTATE ICON"), "ShowSaveStates"),
    switch(tr("SHOW MANUAL ICON"), "ShowManualIcon"),
    switch(tr("SHOW RETROACHIEVEMENTS ICON"), "ShowCheevosIcon"),
    switch(tr("SHOW GUN ICON"), "ShowGunIconOnGames"),
    switch(tr("SHOW WHEEL ICON"), "ShowWheelIconOnGames"),
    switch(tr("SHOW TRACKBALL ICON"), "ShowTrackballIconOnGames"),
    switch(tr("SHOW SPINNER ICON"), "ShowSpinnerIconOnGames"),
    ListOption {
        resets_names: true,
        ..switch(tr("SHOW FILENAMES INSTEAD"), "ShowFilenames")
    },
];

/// A text that may be the one of a value.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Shown<'a> {
    pub text: &'a [u8],
    pub is_translated: bool,
}

impl From<Label> for Shown<'static> {
    fn from(label: Label) -> Self {
        Self {
            text: label.text.as_bytes(),
            is_translated: label.is_translated,
        }
    }
}

const fn as_it_is(text: &[u8]) -> Shown<'_> {
    Shown {
        text,
        is_translated: false,
    }
}

impl ListOption {
    /// Gives the text and the value of each choice, and whether it is the one of the system. A number that is not in the
    /// list was written by hand: it is added. For the others, the first choice is taken.
    pub fn choices(&self, current: &[u8], mut add: impl FnMut(Shown, &[u8], bool)) {
        let current = if current == b"auto" { b"" } else { current };
        let numbers: Vec<String> = (1..=self.numbers).map(|n| n.to_string()).collect();
        let is_known = self.choices.iter().any(|(_, v)| v.as_bytes() == current)
            || numbers.iter().any(|n| n.as_bytes() == current);
        let is_added = !is_known && self.numbers > 0;
        for (at, (label, value)) in self.choices.iter().enumerate() {
            let is_first = at == 0 && !is_known && !is_added;
            let is_chosen = value.as_bytes() == current || is_first;
            add((*label).into(), value.as_bytes(), is_chosen);
        }
        for number in &numbers {
            let number = number.as_bytes();
            add(as_it_is(number), number, number == current);
        }
        if is_added {
            add(as_it_is(current), current, true);
        }
    }

    /// What the system has when it does not choose: `common` is the value for all of them, with "1" for a switch.
    pub fn default<'a>(&self, common: &'a [u8]) -> Shown<'a> {
        let find = |value: &[u8]| {
            // The first choice is AUTO: the default for all the systems is the second one when nothing or AUTO is chosen.
            let found = self
                .choices
                .iter()
                .skip(1)
                .find(|(_, v)| v.as_bytes() == value);
            found.map(|(label, _)| Shown::from(*label))
        };
        match self.common {
            Common::Switch => Shown::from(if common == b"1" { tr("YES") } else { tr("NO") }),
            Common::Choice => Some(common)
                .filter(|value| !value.is_empty())
                .and_then(find)
                .unwrap_or_else(|| self.choices[1].0.into()),
            Common::Number if common.starts_with(b"-") => self.choices[1].0.into(),
            Common::Number => find(common).unwrap_or(as_it_is(common)),
            Common::Text => Shown {
                text: common,
                is_translated: !common.is_empty(),
            },
        }
    }
}

/// The value to keep for a choice of the theme: nothing when it is the usual one, so that another version of the theme can
/// change it. `common`: what is chosen for all the systems, when the page is the one of a system.
pub fn kept_choice<'a>(chosen: &'a [u8], common: Option<&[u8]>, theme: &[u8]) -> &'a [u8] {
    let usual = common.filter(|value| !value.is_empty()).unwrap_or(theme);
    if chosen == usual {
        b""
    } else {
        chosen
    }
}

/// The setting for a size of the grid: "5x3" is kept as "5 3", and "automatic" as nothing.
pub fn grid_setting(size: &[u8]) -> Vec<u8> {
    let Some(at) = size.iter().position(|byte| *byte == b'x') else {
        return Vec::new();
    };
    [&size[..at], b" ", &size[at + 1..]].concat()
}

/// The settings that are emptied to go back to what the theme wants: its own ones. The ones of its subsets follow.
const THEME_SETTINGS: [&str; 8] = [
    "GamelistViewStyle",
    "DefaultGridSize",
    "ThemeRegionName",
    "ThemeColorSet",
    "ThemeIconSet",
    "ThemeMenu",
    "ThemeSystemView",
    "ThemeGamelistView",
];

/// The settings of each system that the page of the view customization changes: every option of the list, and the
/// file extensions that it hides.
fn system_settings() -> impl Iterator<Item = &'static [u8]> {
    LIST_OPTIONS
        .iter()
        .map(|option| option.key.as_bytes())
        .chain(std::iter::once(&b"HiddenExt"[..]))
}

/// Gives the settings of the theme itself to empty, with those of its subsets. `settings`: the names of all of them.
pub fn reset_theme(settings: &[&[u8]], mut empty: impl FnMut(&[u8])) {
    for name in THEME_SETTINGS {
        empty(name.as_bytes());
    }
    for name in settings.iter().filter(|name| name.starts_with(b"subset.")) {
        empty(name);
    }
}

/// Gives the settings to empty. `settings`: the names of all of them.
pub fn reset(settings: &[&[u8]], systems: &[&[u8]], mut empty: impl FnMut(&[u8])) {
    reset_theme(settings, &mut empty);
    for system in systems {
        for name in system_settings() {
            empty(&[system, &b"."[..], name].concat());
        }
    }
}

/// The views whose name ES translates. The name of the other ones comes from the theme.
pub fn is_own_view(view: &[u8]) -> bool {
    let own = ["basic", "detailed", "grid", "video", "gamecarousel"];
    own.iter().any(|name| name.as_bytes() == view)
}

/// Whether the page of the interface shows the theme configuration instead of the simple styles. A theme with subsets, or
/// with a grid view, can be customized.
pub fn shows_configuration(has_subsets: bool, has_grid_view: bool) -> bool {
    has_subsets || has_grid_view
}

/// A view declared by the theme, with the name that the theme gives it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct View<'a> {
    pub name: &'a [u8],
    pub display_name: &'a [u8],
}

/// A choice of the style of the lists.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct StyleChoice<'a> {
    pub label: Shown<'a>,
    pub value: &'a [u8],
    pub is_chosen: bool,
}

/// The styles of the list of the simple interface page: automatic, then the views of the theme when there is a system, or
/// the four styles of ES otherwise. The chosen one falls back to automatic when the theme does not have it.
pub fn simple_styles<'a>(
    views: &[View<'a>],
    has_system: bool,
    preference: &[u8],
    preference_exists: bool,
) -> Vec<StyleChoice<'a>> {
    let selected: &[u8] = if preference_exists {
        preference
    } else {
        b"automatic"
    };
    let mut styles = vec![StyleChoice {
        label: Shown::from(tr("automatic")),
        value: b"automatic",
        is_chosen: selected == b"automatic",
    }];
    if has_system {
        for view in views {
            styles.push(StyleChoice {
                label: Shown {
                    text: view.display_name,
                    is_translated: false,
                },
                value: view.name,
                is_chosen: view.name == selected,
            });
        }
    } else {
        for (label, value) in [
            (tr("basic"), b"basic".as_slice()),
            (tr("detailed"), b"detailed"),
            (tr("video"), b"video"),
            (tr("grid"), b"grid"),
        ] {
            styles.push(StyleChoice {
                label: Shown::from(label),
                value,
                is_chosen: value == selected,
            });
        }
    }
    styles
}

/// The styles of the theme configuration page, and whether its list is shown at all: only when the theme has more than one
/// view. The own names of ES are translated, those of the theme are shown as they are. A preference that is not among the
/// listed choices falls back to automatic.
pub fn config_styles<'a>(
    views: &[View<'a>],
    has_system: bool,
    preference: &[u8],
    preference_exists: bool,
) -> (Vec<StyleChoice<'a>>, bool) {
    let show_style = !has_system || views.len() > 1;
    let mut styles = vec![StyleChoice {
        label: Shown::from(tr("automatic")),
        value: b"automatic",
        is_chosen: false,
    }];
    if has_system {
        for view in views {
            let label = if is_own_view(view.name) {
                Shown {
                    text: view.name,
                    is_translated: true,
                }
            } else {
                Shown {
                    text: view.display_name,
                    is_translated: false,
                }
            };
            styles.push(StyleChoice {
                label,
                value: view.name,
                is_chosen: false,
            });
        }
    } else {
        for (label, value) in [
            (tr("basic"), b"basic".as_slice()),
            (tr("detailed"), b"detailed"),
        ] {
            styles.push(StyleChoice {
                label: Shown::from(label),
                value,
                is_chosen: false,
            });
        }
    }
    let wanted: &[u8] = if preference_exists {
        preference
    } else {
        b"automatic"
    };
    let selected: &[u8] = if styles.iter().any(|style| style.value == wanted) {
        wanted
    } else {
        b"automatic"
    };
    for style in &mut styles {
        style.is_chosen = style.value == selected;
    }
    (styles, show_style)
}

/// The styles of the list of the view options of a system: automatic, then every view of its theme. The names
/// of the basic views are translated, the others keep the name of the theme. A view mode that is not listed leaves
/// no choice selected, for the caller to select the first item.
pub fn list_styles<'a>(views: &[View<'a>], view_mode: &[u8]) -> (Vec<StyleChoice<'a>>, bool) {
    let selected =
        |name: &[u8]| (view_mode.is_empty() && name == b"automatic") || view_mode == name;
    let mut styles = vec![StyleChoice {
        label: Shown::from(tr("automatic")),
        value: b"automatic",
        is_chosen: selected(b"automatic"),
    }];
    for view in views {
        let is_own = matches!(view.name, b"basic" | b"detailed" | b"grid");
        let label = if is_own {
            Shown {
                text: view.name,
                is_translated: true,
            }
        } else {
            Shown {
                text: view.display_name,
                is_translated: false,
            }
        };
        styles.push(StyleChoice {
            label,
            value: view.name,
            is_chosen: selected(view.name),
        });
    }
    let found = styles.iter().any(|style| style.is_chosen);
    (styles, found)
}

/// The sizes that the options offer for the grid of the games.
pub const GRID_SIZES: [&str; 50] = [
    "automatic",
    "1x1",
    "1x2",
    "1x3",
    "1x4",
    "1x5",
    "1x6",
    "1x7",
    "2x1",
    "2x2",
    "2x3",
    "2x4",
    "2x5",
    "2x6",
    "2x7",
    "3x1",
    "3x2",
    "3x3",
    "3x4",
    "3x5",
    "3x6",
    "3x7",
    "4x1",
    "4x2",
    "4x3",
    "4x4",
    "4x5",
    "4x6",
    "4x7",
    "5x1",
    "5x2",
    "5x3",
    "5x4",
    "5x5",
    "5x6",
    "5x7",
    "6x1",
    "6x2",
    "6x3",
    "6x4",
    "6x5",
    "6x6",
    "6x7",
    "7x1",
    "7x2",
    "7x3",
    "7x4",
    "7x5",
    "7x6",
    "7x7",
];

/// The sizes of the grid with the one of the override chosen. Without one, automatic is the choice; a size that is not in
/// the list takes the first one, automatic.
pub fn grid_size_choices(override_x: f32, override_y: f32) -> Vec<(&'static str, bool)> {
    let x = override_x as i32;
    let y = override_y as i32;
    let wanted = format!("{x}x{y}");
    let is_automatic = x == 0 && y == 0;
    let mut sizes: Vec<(&'static str, bool)> = GRID_SIZES
        .iter()
        .map(|size| {
            (
                *size,
                (is_automatic && *size == "automatic") || *size == wanted,
            )
        })
        .collect();
    if !sizes.iter().any(|(_, is_chosen)| *is_chosen) {
        if let Some(first) = sizes.first_mut() {
            first.1 = true;
        }
    }
    sizes
}

/// The subsets in the order of the page: the ones that apply to some views come last, each group keeping its order.
pub fn subset_order(has_applies_to: &[bool]) -> Vec<usize> {
    let plain = (0..has_applies_to.len()).filter(|place| !has_applies_to[*place]);
    let applied = (0..has_applies_to.len()).filter(|place| has_applies_to[*place]);
    plain.chain(applied).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn option(key: &str) -> &'static ListOption {
        LIST_OPTIONS.iter().find(|o| o.key == key).expect(key)
    }

    fn values(key: &str, current: &str) -> (Vec<String>, Vec<String>) {
        let (mut all, mut chosen) = (Vec::new(), Vec::new());
        option(key).choices(current.as_bytes(), |_, value, is_chosen| {
            let value = String::from_utf8_lossy(value).into_owned();
            if is_chosen {
                chosen.push(value.clone());
            }
            all.push(value);
        });
        (all, chosen)
    }

    #[test]
    fn one_choice_is_always_taken() {
        for option in LIST_OPTIONS {
            for current in ["", "auto", "0", "1", "2", "never", "true"] {
                assert_eq!(values(option.key, current).1.len(), 1, "{}", option.key);
            }
            let auto: &str = if option.key == "ShowTags" || option.key == "ShowFlags" {
                "auto"
            } else {
                ""
            };
            assert_eq!(values(option.key, "auto").1, [auto]);
        }
        assert_eq!(values("ShowTags", "2").1, ["2"]);
        assert_eq!(values("ShowSaveStates", "true").1, [""]);
    }

    #[test]
    fn a_depth_that_was_written_by_hand_is_kept() {
        assert_eq!(values("IndexDirectoryDepth", "3").0.len(), 12);
        let (all, chosen) = values("IndexDirectoryDepth", "15");
        assert_eq!((all.len(), chosen), (13, vec!["15".to_owned()]));
    }

    #[test]
    fn the_value_of_all_the_systems_is_shown() {
        let default = |key: &str, common: &'static str| {
            let shown = option(key).default(common.as_bytes());
            (std::str::from_utf8(shown.text), shown.is_translated)
        };
        assert_eq!(default("FavoritesFirst", "1"), (Ok("YES"), true));
        assert_eq!(default("FavoritesFirst", "0"), (Ok("NO"), true));
        assert_eq!(default("ShowTags", ""), (Ok("BEFORE NAME"), true));
        assert_eq!(default("ShowTags", "2"), (Ok("NO"), true));
        assert_eq!(default("ShowFlags", ""), (Ok("NO"), true));
        assert_eq!(default("ShowFlags", "9"), (Ok("NO"), true));
        assert_eq!(default("IndexDirectoryDepth", "0"), (Ok("UNLIMITED"), true));
        assert_eq!(
            default("IndexDirectoryDepth", "-1"),
            (Ok("UNLIMITED"), true)
        );
        assert_eq!(default("IndexDirectoryDepth", "4"), (Ok("4"), false));
        assert_eq!(default("FolderViewMode", "never"), (Ok("never"), true));
        assert_eq!(default("FolderViewMode", ""), (Ok(""), false));
    }

    #[test]
    fn the_usual_choice_of_the_theme_is_not_kept() {
        assert_eq!(kept_choice(b"dark", None, b"dark"), b"");
        assert_eq!(kept_choice(b"light", None, b"dark"), b"light");
        // The one of a system follows the one of all the systems
        assert_eq!(kept_choice(b"dark", Some(b"light"), b"dark"), b"dark");
        assert_eq!(kept_choice(b"light", Some(b"light"), b"dark"), b"");
        assert_eq!(kept_choice(b"dark", Some(b""), b"dark"), b"");
    }

    #[test]
    fn a_size_of_the_grid_is_two_numbers() {
        assert_eq!(grid_setting(b"5x3"), b"5 3");
        assert_eq!(grid_setting(b"automatic"), b"");
    }

    #[test]
    fn a_reset_only_touches_what_the_page_changes() {
        let mut emptied = Vec::new();
        reset(&[b"subset.a", b"Volume", b"snes.b"], &[b"snes"], |name| {
            emptied.push(name.to_vec());
        });
        assert_eq!(emptied.len(), 8 + 1 + LIST_OPTIONS.len() + 1);
        assert!(emptied.contains(&b"subset.a".to_vec()));
        assert!(emptied.contains(&b"snes.ShowFilenames".to_vec()));
        assert!(emptied.contains(&b"snes.ShowTags".to_vec()));
        assert!(emptied.contains(&b"snes.HiddenExt".to_vec()));
        assert!(!emptied.contains(&b"Volume".to_vec()));

        emptied.clear();
        reset_theme(&[b"subset.a", b"Volume", b"snes.ShowTags"], |name| {
            emptied.push(name.to_vec());
        });
        assert_eq!(emptied.len(), 8 + 1);
        assert!(emptied.contains(&b"subset.a".to_vec()));
        assert!(!emptied.contains(&b"snes.ShowTags".to_vec()));
    }
}

#[cfg(test)]
mod style_tests {
    use super::*;

    fn rows(styles: &[StyleChoice]) -> Vec<(String, bool)> {
        styles
            .iter()
            .map(|style| {
                (
                    String::from_utf8_lossy(style.value).into_owned(),
                    style.is_chosen,
                )
            })
            .collect()
    }

    #[test]
    fn the_interface_page_offers_automatic_then_the_views() {
        assert!(shows_configuration(true, false));
        assert!(shows_configuration(false, true));
        assert!(!shows_configuration(false, false));

        let views = [
            View {
                name: b"custom",
                display_name: b"My View",
            },
            View {
                name: b"grid",
                display_name: b"grid",
            },
        ];
        let simple = simple_styles(&views, true, b"grid", true);
        assert_eq!(
            rows(&simple),
            [
                ("automatic".to_owned(), false),
                ("custom".to_owned(), false),
                ("grid".to_owned(), true),
            ]
        );
        assert!(!simple[1].label.is_translated);
        assert!(simple[0].label.is_translated);
        assert_eq!(simple[0].label.text, b"automatic");

        let unknown = simple_styles(&views, true, b"gone", false);
        assert_eq!(unknown[0].value, b"automatic");
        assert!(unknown[0].is_chosen);
        // A view that exists in the theme but is not listed leaves no choice, as before selectFirstItem
        let unlisted = simple_styles(&views, true, b"menu", true);
        assert!(unlisted.iter().all(|style| !style.is_chosen));

        let plain = simple_styles(&[], false, b"automatic", true);
        assert_eq!(
            rows(&plain),
            [
                ("automatic".to_owned(), true),
                ("basic".to_owned(), false),
                ("detailed".to_owned(), false),
                ("video".to_owned(), false),
                ("grid".to_owned(), false),
            ]
        );
        assert!(plain[2].label.is_translated);
        assert_eq!(plain[2].label.text, b"detailed");
    }

    #[test]
    fn the_configuration_page_translates_own_views_and_falls_back_to_automatic() {
        let views = [
            View {
                name: b"grid",
                display_name: b"Grid",
            },
            View {
                name: b"mine",
                display_name: b"My View",
            },
        ];
        let (styles, show_style) = config_styles(&views, true, b"mine", true);
        assert!(show_style);
        assert_eq!(
            rows(&styles),
            [
                ("automatic".to_owned(), false),
                ("grid".to_owned(), false),
                ("mine".to_owned(), true),
            ]
        );
        assert!(styles[1].label.is_translated);
        assert_eq!(styles[1].label.text, b"grid");
        assert!(!styles[2].label.is_translated);
        assert_eq!(styles[2].label.text, b"My View");

        // A preference that the theme has, but that the list does not show, takes automatic
        let (unlisted, _) = config_styles(&views, true, b"menu", true);
        assert_eq!(unlisted[0].value, b"automatic");
        assert!(unlisted[0].is_chosen);
        assert!(unlisted[1..].iter().all(|style| !style.is_chosen));

        let (_, single_show_style) = config_styles(&views[..1], true, b"automatic", true);
        assert!(!single_show_style);
        let (fallback, _) = config_styles(&views, false, b"custom", true);
        assert_eq!(
            rows(&fallback),
            [
                ("automatic".to_owned(), true),
                ("basic".to_owned(), false),
                ("detailed".to_owned(), false),
            ]
        );
    }

    #[test]
    fn a_grid_size_not_in_the_list_takes_automatic() {
        assert_eq!(GRID_SIZES.len(), 50);
        let automatic = grid_size_choices(0.0, 0.0);
        assert_eq!(automatic.len(), 50);
        assert_eq!(automatic[0], ("automatic", true));
        assert_eq!(automatic.iter().filter(|(_, chosen)| *chosen).count(), 1);
        let chosen = grid_size_choices(5.0, 3.0);
        assert!(chosen
            .iter()
            .any(|(size, is_chosen)| *size == "5x3" && *is_chosen));
        assert!(!chosen[0].1);
        // The old value was a text of the setting, turned into an integer vector: 5.9 is 5
        let truncated = grid_size_choices(5.9, 3.9);
        assert!(truncated
            .iter()
            .any(|(size, is_chosen)| *size == "5x3" && *is_chosen));
        let unknown = grid_size_choices(9.0, 9.0);
        assert_eq!(unknown[0], ("automatic", true));
        assert_eq!(unknown.iter().filter(|(_, chosen)| *chosen).count(), 1);
    }

    #[test]
    fn the_subsets_that_apply_to_a_view_go_last_and_keep_their_order() {
        assert_eq!(subset_order(&[true, false, true, false]), [1, 3, 0, 2]);
        assert_eq!(subset_order(&[]), Vec::<usize>::new());
        assert_eq!(subset_order(&[true]), [0]);
    }
}

#[cfg(test)]
mod list_styles_tests {
    use super::*;

    #[test]
    fn the_list_options_show_automatic_and_the_views_of_the_theme() {
        let views = [
            View {
                name: b"basic",
                display_name: b"Basic",
            },
            View {
                name: b"detailed",
                display_name: b"Detailed",
            },
            View {
                name: b"grid",
                display_name: b"Grid",
            },
            View {
                name: b"video",
                display_name: b"Cinema",
            },
            View {
                name: b"mine",
                display_name: b"My View",
            },
        ];
        for (mode, chosen) in [
            (b"".as_slice(), Some(&b"automatic"[..])),
            (b"automatic", Some(&b"automatic"[..])),
            (b"grid", Some(&b"grid"[..])),
            (b"mine", Some(&b"mine"[..])),
            (b"video", Some(&b"video"[..])),
        ] {
            let (styles, found) = list_styles(&views, mode);
            assert!(found);
            assert_eq!(styles.len(), 6);
            assert_eq!(styles[0].value, b"automatic");
            assert_eq!(styles[0].label, Shown::from(tr("automatic")));
            assert!(styles[1].label.is_translated && styles[1].label.text == b"basic");
            assert!(styles[2].label.is_translated);
            assert!(styles[3].label.is_translated);
            // video is not one of the names translated by this page: it keeps the name of the theme
            assert!(!styles[4].label.is_translated);
            assert_eq!(styles[4].label.text, b"Cinema");
            assert_eq!(styles[5].label.text, b"My View");
            let selected: Vec<&[u8]> = styles
                .iter()
                .filter(|style| style.is_chosen)
                .map(|style| style.value)
                .collect();
            assert_eq!(selected, [chosen.unwrap()]);
        }
        let (styles, found) = list_styles(&views, b"gone");
        assert!(!found);
        assert!(styles.iter().all(|style| !style.is_chosen));
        let (styles, found) = list_styles(&[], b"basic");
        assert!(!found);
        assert_eq!(styles.len(), 1);
        assert!(!styles[0].is_chosen);
    }
}
