//! A field where a text is typed.

use crate::component_tree::Node;
use crate::text::Text;
use es_utils::component::Pair;
use es_utils::text_field::{Press, Reply, TextField};

fn get(node: &mut Node) -> &mut TextField {
    node.widget::<TextField>().0
}

#[repr(C)]
pub struct FieldText {
    text: Text,
    cursor: usize,
}

/// Makes a field of a component. `line`: the height of a line. `color`: the one of the text.
#[no_mangle]
pub extern "C" fn es_field_init(node: &mut Node, line: f32, color: u32) {
    node.widget = Some(Box::new(TextField::new(line, color)));
}

/// Its text, until it changes, and its cursor.
#[no_mangle]
pub extern "C" fn es_field_text(node: &mut Node) -> FieldText {
    let field = get(node);
    FieldText {
        text: field.text[..].into(),
        cursor: field.cursor,
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_field_set_text(node: &mut Node, text: Text) {
    // SAFETY: guaranteed by the caller
    get(node).set_text(unsafe { text.get() });
}

#[no_mangle]
pub extern "C" fn es_field_set_cursor(node: &mut Node, cursor: usize) {
    get(node).set_cursor(cursor);
}

/// Types at the cursor, if the text is edited.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_field_type(node: &mut Node, typed: Text) {
    // SAFETY: guaranteed by the caller
    get(node).write(unsafe { typed.get() });
}

#[no_mangle]
pub extern "C" fn es_field_press(node: &mut Node, press: Press) -> Reply {
    let (field, state) = node.widget::<TextField>();
    field.press(press, state.place.size)
}

#[no_mangle]
pub extern "C" fn es_field_focus(node: &mut Node, is_focused: bool) {
    get(node).is_focused = is_focused;
}

/// `is_waiting`: the system will be told once no key is held.
#[no_mangle]
pub extern "C" fn es_field_edit(node: &mut Node, is_editing: bool, is_waiting: bool) {
    let field = get(node);
    field.is_editing = is_editing;
    field.is_waiting = is_waiting;
}

#[no_mangle]
pub extern "C" fn es_field_is_editing(node: &mut Node) -> bool {
    get(node).is_editing
}

#[no_mangle]
pub extern "C" fn es_field_is_waiting(node: &mut Node) -> bool {
    get(node).is_waiting
}

/// Moves the cursor once if a key is held for long enough. To call until it does not.
#[no_mangle]
pub extern "C" fn es_field_repeat(node: &mut Node) -> bool {
    get(node).repeat()
}

/// The width of the text if it can have several lines, or else 0.
#[no_mangle]
pub extern "C" fn es_field_wrap(node: &mut Node) -> f32 {
    let (field, state) = node.widget::<TextField>();
    let size = state.place.size;
    if field.is_multi_line(size) {
        TextField::room(size)[0]
    } else {
        0.0
    }
}

/// Where the cursor is in the text, in pixels. If it is followed, the text moves to show it.
#[no_mangle]
pub extern "C" fn es_field_set_place(node: &mut Node, place: &Pair, is_followed: bool) {
    let (field, state) = node.widget::<TextField>();
    field.set_place(*place, state.place.size, is_followed);
}
