//! The keyboard on the screen to type a text.

use crate::component_tree::Node;
use crate::text::{ByValue, Text};
use es_utils::component::Pair;
use es_utils::text_keyboard::{Action, Kind, Place, TextKeyboard};

fn get(node: &mut Node) -> &mut TextKeyboard {
    node.widget::<TextKeyboard>().0
}

/// `EsTypingAction` of `es_rust_typing.h`.
#[repr(u8)]
pub enum ActionKind {
    Nothing,
    Write,
    Accept,
    Reset,
    Cancel,
}

#[repr(C)]
pub struct Pressed {
    action: ActionKind,
    text: Text,
}

#[repr(C)]
pub struct KeyView {
    kind: Kind,
    place: Place,
    label: Text,
}

/// Makes a keyboard of a component. Returns how many keys it has.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_typing_init(
    node: &mut Node,
    language: Text,
    is_multi_line: bool,
) -> usize {
    // SAFETY: guaranteed by the caller
    let keyboard = TextKeyboard::new(unsafe { language.get() }, is_multi_line);
    let count = keyboard.keys.len();
    node.widget = Some(Box::new(keyboard));
    count
}

/// `index`: less than the number of keys.
#[no_mangle]
pub extern "C" fn es_typing_key(node: &mut Node, index: usize) -> KeyView {
    let keyboard = get(node);
    let key = &keyboard.keys[index];
    KeyView {
        kind: key.kind,
        place: key.place,
        label: keyboard.label(key).as_bytes().into(),
    }
}

/// What the key asks. The labels may have changed.
#[no_mangle]
pub extern "C" fn es_typing_press(node: &mut Node, index: usize) -> Pressed {
    let (action, text) = match get(node).press(index) {
        Action::Nothing => (ActionKind::Nothing, ""),
        Action::Write(text) => (ActionKind::Write, text),
        Action::Accept => (ActionKind::Accept, ""),
        Action::Reset => (ActionKind::Reset, ""),
        Action::Cancel => (ActionKind::Cancel, ""),
    };
    Pressed {
        action,
        text: text.as_bytes().into(),
    }
}

/// The labels change.
#[no_mangle]
pub extern "C" fn es_typing_shift(node: &mut Node) {
    get(node).shift();
}

/// Whether the key is one that stays pressed, and is now.
#[no_mangle]
pub extern "C" fn es_typing_is_held(node: &mut Node, ByValue(kind): ByValue<Kind>) -> bool {
    let keyboard = get(node);
    (kind == Kind::Shift && keyboard.is_shifted) || (kind == Kind::Alt && keyboard.is_alt)
}

/// Writes the size of the window, and returns the height of the text. `line`: the height of a line.
#[no_mangle]
pub extern "C" fn es_typing_size(
    node: &mut Node,
    screen: &[i32; 2],
    line: f32,
    is_full_screen: bool,
    size: &mut Pair,
) -> f32 {
    let keyboard = get(node);
    *size = keyboard.size(screen.map(|side| side as f32), line, is_full_screen);
    keyboard.text(line)
}
