//! The sliders and the switches of the menus, and the components one after another.

use crate::text::{sink, Append, Text};
use es_utils::component::Pair;
use es_utils::slider::{Press, Slider, Switch};
use es_utils::stack_panel::{Item, Room, Stack};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_slider_is_auto(slider: &Slider) -> bool {
    slider.is_auto()
}

/// False if it is the same value.
#[no_mangle]
pub extern "C" fn es_slider_set(slider: &mut Slider, value: f32) -> bool {
    slider.set(value)
}

/// The value after a step. `is_repeated`: the button is kept.
#[no_mangle]
pub extern "C" fn es_slider_moved(slider: &Slider, is_right: bool, is_repeated: bool) -> f32 {
    if is_repeated {
        slider.repeated(is_right)
    } else {
        slider.moved(is_right)
    }
}

/// The value at a place of the line.
#[no_mangle]
pub extern "C" fn es_slider_at(slider: &Slider, place: i32, length: f32) -> f32 {
    slider.at(place, length)
}

/// The place of the value on the line.
#[no_mangle]
pub extern "C" fn es_slider_place(slider: &Slider, length: f32) -> f32 {
    slider.place(length)
}

/// Gives a value as it is shown.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_slider_text(
    slider: &Slider,
    value: f32,
    suffix: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (suffix, mut out) = unsafe { (suffix.get(), sink(out, append)) };
    out(&slider.text(value, suffix));
}

/// False if nothing changes.
#[no_mangle]
pub extern "C" fn es_switch_press(switch: &mut Switch, press: Press) -> bool {
    switch.press(press)
}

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
