//! The bars at the bottom of the screen.

use crate::list::List;
use es_utils::status_bars::{self as bars, Item, ItemPlace, Prompt, PromptColumns, Side};
use std::ffi::c_void;

/// Gives the prompts that are shown, from the left of the screen, and returns the width of the bar.
///
/// # Safety
/// The list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_help_place(
    prompts: List<Prompt>,
    screen: f32,
    clock: f32,
    is_rtl: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, prompt: &PromptColumns),
) -> f32 {
    // SAFETY: guaranteed by the caller
    let (width, shown) = bars::help(unsafe { prompts.get() }, screen, clock, is_rtl);
    for prompt in &shown {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, prompt) };
    }
    width
}

/// -1 if there is none.
#[no_mangle]
pub extern "C" fn es_help_prompt_at(place: usize, shown: usize, is_rtl: bool) -> isize {
    bars::prompt_at(place, shown, is_rtl).map_or(-1, |prompt| prompt as isize)
}

/// Gives the place of each item.
///
/// # Safety
/// The list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_status_place(
    items: List<Item>,
    size: &[f32; 2],
    spacing: f32,
    side: Side,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, place: &ItemPlace),
) {
    // SAFETY: guaranteed by the caller
    for place in bars::place(unsafe { items.get() }, *size, spacing, side) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &place) };
    }
}

/// Writes left, top, right and bottom. False if there is nothing to draw.
#[no_mangle]
pub extern "C" fn es_status_picture(
    x: f32,
    size: &[f32; 2],
    pixels: &[f32; 2],
    corners: &mut [f32; 4],
) -> bool {
    let place = bars::picture(x, *size, *pixels);
    *corners = place.unwrap_or_default();
    place.is_some()
}
