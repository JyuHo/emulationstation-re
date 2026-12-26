//! The rows of the pages of the settings.

use crate::text::Text;
use es_utils::settings_page::{
    self as page, Action, After, Choice, Kind, Need, Part, Store, Unknown,
};
use std::ffi::c_void;

#[repr(C)]
pub struct Label {
    text: Text,
    is_translated: bool,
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

#[repr(u8)]
enum RowKind {
    Group,
    Entry,
    Switch,
    TextSwitch,
    List,
    Slider,
}

#[repr(C)]
pub struct Row {
    kind: RowKind,
    store: Store,
    after: After,
    marks: u8,
    action: Action,
    unknown: Unknown,
    label: Label,
    description: Label,
    title: Label,
    key: Text,
    on: Text,
    off: Text,
    unit: Text,
    range: [f32; 3],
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
            label: row.label.into(),
            description: row.description.into(),
            title: row.title.into(),
            key: text(row.key),
            on: text(""),
            off: text(""),
            unit: text(""),
            range: [0.0; 3],
            choices: choices.as_ptr(),
            count: choices.len(),
        };
        result.kind = match row.kind {
            Kind::Group => RowKind::Group,
            Kind::Entry(action) => {
                result.action = action;
                RowKind::Entry
            }
            Kind::Switch => RowKind::Switch,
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

/// Gives the rows of a part of a page. `has`: whether what a row needs is there.
///
/// # Safety
/// The functions accept `context`. A row is valid during its call.
#[no_mangle]
pub unsafe extern "C" fn es_settings_rows(
    part: Part,
    context: *mut c_void,
    has: unsafe extern "C" fn(*mut c_void, Need) -> bool,
    add: unsafe extern "C" fn(*mut c_void, &Row),
) {
    // SAFETY: guaranteed by the caller
    for row in part.rows(|need| unsafe { has(context, need) }) {
        let choices: Vec<RowChoice> = match row.kind {
            Kind::List(choices, _) => choices.iter().map(RowChoice::from).collect(),
            _ => Vec::new(),
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &Row::new(row, &choices)) };
    }
}
