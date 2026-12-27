//! The view of the systems.

use crate::text::{Text, Texts};
use es_utils::system_stage::{Change, Seen, Selection, Stage, Update};
use es_utils::system_view::{self, Transition};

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

#[no_mangle]
pub extern "C" fn es_systems_new() -> Box<Stage> {
    Box::default()
}

#[no_mangle]
pub extern "C" fn es_systems_free(stage: Option<Box<Stage>>) {
    drop(stage);
}

/// It stays at the same place as long as the stage.
#[no_mangle]
pub extern "C" fn es_systems_seen(stage: &Stage) -> &Seen {
    &stage.seen
}

#[no_mangle]
pub extern "C" fn es_systems_forget(stage: &mut Stage) {
    stage.forget();
}

#[no_mangle]
pub extern "C" fn es_systems_is_forgotten(stage: &Stage) -> bool {
    stage.is_forgotten()
}

#[no_mangle]
pub extern "C" fn es_systems_select(stage: &mut Stage, selection: &Selection) -> Change {
    stage.select(selection)
}

#[no_mangle]
pub extern "C" fn es_systems_update(stage: &mut Stage, time: i32) -> Update {
    stage.update(time)
}

#[no_mangle]
pub extern "C" fn es_systems_finish(stage: &mut Stage) -> Update {
    stage.finish()
}

/// Gives the systems whose extras can be seen, and returns their number.
#[no_mangle]
pub extern "C" fn es_systems_visible(
    stage: &Stage,
    cursor: i32,
    count: i32,
    out: &mut [i32; 4],
) -> usize {
    let systems = system_view::visible(stage.seen.extras, cursor, stage.seen.fading, count);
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
