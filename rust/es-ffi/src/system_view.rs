//! The view of the systems.

use crate::text::{Text, Texts};
use es_utils::system_view::{self, Move, Place, Transition};

/// The transition of the settings, or the one of the theme.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_systems_transition(chosen: Text, by_theme: Text) -> Transition {
    // SAFETY: guaranteed by the caller
    let (chosen, by_theme) = unsafe { (chosen.get(), by_theme.get()) };
    Transition::new(chosen, by_theme)
}

/// Where the view is at a time of a move, that goes from 0 to 1.
#[no_mangle]
pub extern "C" fn es_systems_place(systems: &Move, time: f32) -> Place {
    systems.place(time)
}

#[no_mangle]
pub extern "C" fn es_systems_duration(systems: &Move, asked: f32) -> f32 {
    systems.duration(asked)
}

/// Where the new extras are, for a view of one.
#[no_mangle]
pub extern "C" fn es_systems_shift(old: i32, new: i32, count: i32, shift: f32) -> f32 {
    system_view::shift(old, new, count, shift)
}

/// Gives the systems whose extras can be seen, and returns their number.
#[no_mangle]
pub extern "C" fn es_systems_visible(
    extras: f32,
    cursor: i32,
    fading: i32,
    count: i32,
    out: &mut [i32; 4],
) -> usize {
    let systems = system_view::visible(extras, cursor, fading, count);
    out[..systems.len()].copy_from_slice(&systems);
    systems.len()
}

/// Gives the systems around this one, the closest ones last, and whether they are next to it.
#[no_mangle]
pub extern "C" fn es_systems_neighbours(
    cursor: i32,
    count: i32,
    out: &mut [i32; 5],
    is_next: &mut [bool; 5],
) {
    let systems = system_view::neighbours(cursor, count);
    *out = systems.map(|(system, _)| system);
    *is_next = systems.map(|(_, is_next)| is_next);
}

/// The first system of the next group, or of the one before.
///
/// # Safety
/// The groups are valid, and `cursor` is one of them.
#[no_mangle]
pub unsafe extern "C" fn es_systems_to_group(
    groups: Texts,
    cursor: usize,
    is_forward: bool,
) -> usize {
    // SAFETY: guaranteed by the caller
    system_view::to_group(&unsafe { groups.get() }, cursor, is_forward)
}
