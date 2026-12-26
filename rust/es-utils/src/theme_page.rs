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
const YES_NO: &[(Label, &str)] = &[AUTO, (tr("YES"), "1"), (tr("NO"), "0")];
const FOLDERS: &[(Label, &str)] = &[
    AUTO,
    (tr("always"), "always"),
    (tr("never"), "never"),
    (tr("having multiple games"), "having multiple games"),
];
const TAGS: &[(Label, &str)] = &[
    AUTO,
    (tr("BEFORE NAME"), "0"),
    (tr("AFTER NAME"), "1"),
    (tr("NO"), "2"),
];
const FLAGS: &[(Label, &str)] = &[
    AUTO,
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
            let found = self.choices.iter().find(|(_, v)| v.as_bytes() == value);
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

/// The settings that are emptied to go back to what the theme wants: its own ones, then the ones of each system.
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
const SYSTEM_SETTINGS: [&str; 6] = [
    "FavoritesFirst",
    "ShowHiddenFiles",
    "IndexDirectoryDepth",
    "FolderViewMode",
    "ShowFilenames",
    "ShowParentFolder",
];

/// Gives the settings to empty. `settings`: the names of all of them.
pub fn reset(settings: &[&[u8]], systems: &[&[u8]], mut empty: impl FnMut(&[u8])) {
    for name in THEME_SETTINGS {
        empty(name.as_bytes());
    }
    for name in settings.iter().filter(|name| name.starts_with(b"subset.")) {
        empty(name);
    }
    for system in systems {
        for name in SYSTEM_SETTINGS {
            empty(&[system, &b"."[..], name.as_bytes()].concat());
        }
    }
}

/// The views whose name ES translates. The name of the other ones comes from the theme.
pub fn is_own_view(view: &[u8]) -> bool {
    let own = ["basic", "detailed", "grid", "video", "gamecarousel"];
    own.iter().any(|name| name.as_bytes() == view)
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
            assert_eq!(values(option.key, "auto").1, [""]);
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
        assert_eq!(emptied.len(), 8 + 1 + 6);
        assert!(emptied.contains(&b"subset.a".to_vec()));
        assert!(emptied.contains(&b"snes.ShowFilenames".to_vec()));
        assert!(!emptied.contains(&b"Volume".to_vec()));
    }
}
