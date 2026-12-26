//! The pages of the settings: their rows, where each one keeps its value, and what must follow a change. C++ makes the
//! components, translates the texts and reads and writes the values.

mod developer;
mod games;
mod interface;

/// A text of a page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Label {
    pub text: &'static str,
    pub is_translated: bool,
}

/// A text to translate: `i18n-update` looks for this name.
const fn tr(text: &'static str) -> Label {
    Label {
        text,
        is_translated: true,
    }
}

/// A text that is the same in all the languages.
const fn raw(text: &'static str) -> Label {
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
}

/// What a row or a page needs to be shown.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Need {
    Nothing,
    Battery,
    BiosScript,
    GameSettingsScript,
    /// An x86-64 processor.
    Computer,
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
}

/// What the page does when it closes, if a value has changed.
pub mod mark {
    pub const RELOAD_ALL: u8 = 1;
    pub const RELOAD_COLLECTIONS: u8 = 2;
    pub const RELOAD_GAMES: u8 = 4;
    pub const REBOOT: u8 = 8;
}

/// The page or the action that an entry opens.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Action {
    Nothing,
    Screensaver,
    MissingBios,
}

/// What a list shows when the value is none of its choices.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Unknown {
    /// The first one.
    First,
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
    Switch,
    /// A switch whose value is a text: on, then off.
    TextSwitch(&'static str, &'static str),
    List(&'static [Choice], Unknown),
    /// Its ends, its step and its unit.
    Slider([f32; 3], &'static str),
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
    pub needs: Need,
    pub after: After,
    pub marks: u8,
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
            needs: Need::Nothing,
            after: After::Nothing,
            marks: 0,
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

    const fn needs(mut self, need: Need) -> Self {
        self.needs = need;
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
}

const fn group(label: Label) -> Row {
    Row::new(Kind::Group, label, Store::Bool, "")
}

const fn entry(label: Label, action: Action) -> Row {
    Row::new(Kind::Entry(action), label, Store::Bool, "")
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
}

impl Part {
    pub const ALL: [Self; 7] = [
        Self::Interface,
        Self::Bios,
        Self::Savestates,
        Self::DeveloperVideo,
        Self::DeveloperDisplay,
        Self::DeveloperInput,
        Self::DeveloperSpeed,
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
        };
        rows.iter()
            .filter(move |row| row.needs == Need::Nothing || has(row.needs))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashSet;

    fn rows() -> impl Iterator<Item = &'static Row> {
        Part::ALL.into_iter().flat_map(|part| part.rows(|_| true))
    }

    #[test]
    fn each_value_has_one_row() {
        let mut keys = HashSet::new();
        for row in rows() {
            let has_value = !matches!(row.kind, Kind::Group | Kind::Entry(_));
            assert_eq!(has_value, !row.key.is_empty(), "{}", row.label.text);
            assert!(!has_value || keys.insert(row.key), "{}", row.key);
            assert!(!row.label.text.is_empty());
        }
    }

    #[test]
    fn the_values_have_the_type_of_the_row() {
        for row in rows() {
            let is_right = match row.kind {
                Kind::Group | Kind::Entry(_) => true,
                Kind::Switch => {
                    matches!(row.store, Store::Bool | Store::NotBool | Store::SystemBool)
                }
                Kind::TextSwitch(on, off) => row.store == Store::System && on != off,
                Kind::Slider([start, end, step], _) => {
                    matches!(row.store, Store::Int | Store::Float) && start < end && step > 0.0
                }
                Kind::List(choices, _) => {
                    let values: HashSet<_> = choices.iter().map(|choice| choice.value).collect();
                    let are_numbers = choices.iter().all(|c| c.value.parse::<i32>().is_ok());
                    values.len() == choices.len()
                        && match row.store {
                            Store::Int => are_numbers,
                            store => matches!(store, Store::Text | Store::System),
                        }
                }
            };
            assert!(is_right, "{}", row.key);
        }
    }

    #[test]
    fn a_row_is_left_out_if_its_need_is_missing() {
        assert_eq!(Part::Bios.rows(|_| false).count(), 0);
        assert_eq!(Part::Bios.rows(|need| need == Need::BiosScript).count(), 3);
        let shown = |has: bool| Part::Interface.rows(move |_| has).count();
        assert_eq!(shown(true), shown(false) + 1);
    }
}
