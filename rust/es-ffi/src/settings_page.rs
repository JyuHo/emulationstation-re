//! The rows of the pages of the settings.

use crate::text::{ByValue, Text};
use es_utils::emulator_features::flag;
use es_utils::settings_page::{
    self as page, Action, After, Choice, Kind, Need, Part, Store, Unknown,
};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

#[repr(C)]
pub struct Label {
    text: Text,
    is_translated: bool,
}

impl Label {
    pub fn empty() -> Self {
        Self {
            text: b"".as_slice().into(),
            is_translated: false,
        }
    }
}

impl From<Shown<'_>> for Label {
    fn from(shown: Shown) -> Self {
        Self {
            text: shown.text.into(),
            is_translated: shown.is_translated,
        }
    }
}

impl From<page::Label> for Label {
    fn from(label: page::Label) -> Self {
        Self {
            text: label.text.as_bytes().into(),
            is_translated: label.is_translated,
        }
    }
}

#[repr(C)]
pub struct RowChoice {
    label: Label,
    description: Label,
    value: Text,
}

impl From<&Choice> for RowChoice {
    fn from(choice: &Choice) -> Self {
        Self {
            label: choice.label.into(),
            description: choice.description.into(),
            value: choice.value.as_bytes().into(),
        }
    }
}

/// What a row needs. The key is the one of a value that must be true, or false.
#[repr(C)]
pub struct RowNeed {
    kind: NeedKind,
    /// The one of `EmulatorFeatures::Features`, or the media of the scraper.
    feature: u32,
    key: Text,
}

#[repr(u8)]
enum NeedKind {
    Battery,
    BiosScript,
    GameSettingsScript,
    Computer,
    Mixer,
    DecorationsScript,
    SuspendScript,
    NoSuspendScript,
    On,
    Off,
    ResolutionScript,
    ThemesScript,
    NoGameSettingsScript,
    FullInterface,
    Manufacturers,
    NoManufacturers,
    NotGlobal,
    Feature,
    NotOption,
    Systems,
    Media,
    Site,
    Paired,
}

impl From<Need> for RowNeed {
    fn from(need: Need) -> Self {
        let (kind, key) = match need {
            Need::Battery => (NeedKind::Battery, ""),
            Need::BiosScript => (NeedKind::BiosScript, ""),
            Need::GameSettingsScript => (NeedKind::GameSettingsScript, ""),
            Need::Computer => (NeedKind::Computer, ""),
            Need::Mixer => (NeedKind::Mixer, ""),
            Need::DecorationsScript => (NeedKind::DecorationsScript, ""),
            Need::SuspendScript => (NeedKind::SuspendScript, ""),
            Need::NoSuspendScript => (NeedKind::NoSuspendScript, ""),
            Need::On(key) => (NeedKind::On, key),
            Need::Off(key) => (NeedKind::Off, key),
            Need::ResolutionScript => (NeedKind::ResolutionScript, ""),
            Need::ThemesScript => (NeedKind::ThemesScript, ""),
            Need::NoGameSettingsScript => (NeedKind::NoGameSettingsScript, ""),
            Need::FullInterface => (NeedKind::FullInterface, ""),
            Need::Manufacturers => (NeedKind::Manufacturers, ""),
            Need::NoManufacturers => (NeedKind::NoManufacturers, ""),
            Need::NotGlobal(name) => (NeedKind::NotGlobal, name),
            Need::Feature(name) => (NeedKind::Feature, name),
            Need::NotOption(name) => (NeedKind::NotOption, name),
            Need::Systems(names) => (NeedKind::Systems, names),
            Need::Media(_) => (NeedKind::Media, ""),
            Need::Site(name) => (NeedKind::Site, name),
            Need::Paired => (NeedKind::Paired, ""),
        };
        Self {
            kind,
            feature: match need {
                Need::Feature(name) => flag(name.as_bytes()),
                Need::Media(media) => media as u32,
                _ => 0,
            },
            key: key.as_bytes().into(),
        }
    }
}

#[repr(u8)]
enum RowKind {
    Group,
    Entry,
    Own,
    Switch,
    TextSwitch,
    List,
    Slider,
    Typed,
    Folder,
}

#[repr(C)]
pub struct Row {
    kind: RowKind,
    store: Store,
    after: After,
    marks: u8,
    action: Action,
    unknown: Unknown,
    is_live: bool,
    reopens: bool,
    label: Label,
    description: Label,
    title: Label,
    key: Text,
    on: Text,
    off: Text,
    unit: Text,
    range: [f32; 3],
    scale: i32,
    choices: *const RowChoice,
    count: usize,
}

impl Row {
    /// `choices`: the ones of the row, that must outlive what is returned.
    fn new(row: &page::Row, choices: &[RowChoice]) -> Self {
        let text = |text: &'static str| Text::from(text.as_bytes());
        let mut result = Self {
            kind: RowKind::Group,
            store: row.store,
            after: row.after,
            marks: row.marks,
            action: Action::Nothing,
            unknown: Unknown::First,
            is_live: row.is_live,
            reopens: row.reopens,
            label: row.label.into(),
            description: row.description.into(),
            title: row.title.into(),
            key: text(row.key),
            on: text(""),
            off: text(""),
            unit: text(""),
            range: [0.0; 3],
            scale: row.scale,
            choices: choices.as_ptr(),
            count: choices.len(),
        };
        result.kind = match row.kind {
            Kind::Group => RowKind::Group,
            Kind::Entry(action) => {
                result.action = action;
                RowKind::Entry
            }
            Kind::Own(action) => {
                result.action = action;
                RowKind::Own
            }
            Kind::Switch => RowKind::Switch,
            Kind::Typed => RowKind::Typed,
            Kind::Folder => RowKind::Folder,
            Kind::TextSwitch(on, off) => {
                result.on = text(on);
                result.off = text(off);
                RowKind::TextSwitch
            }
            Kind::List(_, unknown) => {
                result.unknown = unknown;
                RowKind::List
            }
            Kind::Slider(range, unit) => {
                result.range = range;
                result.unit = text(unit);
                RowKind::Slider
            }
        };
        result
    }
}

/// Gives the rows of a part of a page. `has`: whether what a row needs is there. `prefix`: of the keys of `Store::Page`.
///
/// # Safety
/// `prefix` is valid, and the functions accept `context`. A row is valid during its call.
#[no_mangle]
pub unsafe extern "C" fn es_settings_rows(
    ByValue(part): ByValue<Part>,
    prefix: Text,
    context: *mut c_void,
    has: unsafe extern "C" fn(*mut c_void, RowNeed) -> bool,
    add: unsafe extern "C" fn(*mut c_void, &Row),
) {
    // SAFETY: guaranteed by the caller
    let prefix = unsafe { prefix.get() };
    // SAFETY: guaranteed by the caller
    for row in part.rows(|need| unsafe { has(context, need.into()) }) {
        let choices: Vec<RowChoice> = match row.kind {
            Kind::List(choices, _) => choices.iter().map(RowChoice::from).collect(),
            _ => Vec::new(),
        };
        let mut result = Row::new(row, &choices);
        let key = [prefix, b".", row.key.as_bytes()].concat();
        if row.store == Store::Page {
            result.store = Store::System;
            result.key = key.as_slice().into();
        }
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &result) };
    }
}
