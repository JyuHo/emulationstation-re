//! The components one after another, in a line or in a column.

use es_utils::component::Pair;
use es_utils::stack_panel::{Item, Room, Stack};

#[no_mangle]
pub extern "C" fn es_stack_start(
    size: &Pair,
    separator: f32,
    is_horizontal: bool,
    is_reversed: bool,
) -> Stack {
    Stack::new(*size, separator, is_horizontal, is_reversed)
}

/// What is left of a line for a component of this width.
#[no_mangle]
pub extern "C" fn es_stack_room(stack: &Stack, width: f32) -> Room {
    stack.room(width)
}

/// Gives the place of a component. `room` is null in a column.
#[no_mangle]
pub extern "C" fn es_stack_add(
    stack: &mut Stack,
    item: &Item,
    room: Option<&Room>,
    is_text: bool,
    out: &mut Pair,
) {
    *out = stack.add(item, room.copied(), is_text);
}
