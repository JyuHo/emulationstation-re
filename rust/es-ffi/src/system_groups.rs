//! The groups of the systems, the one that comes after another, and what the games of a system add up to.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::system_groups::{
    folder_description_names, group_names, groups, neighbor, Member, Played, Totals,
};
use std::ffi::c_void;

#[repr(C)]
pub struct GroupMember {
    name: Text,
    group: Text,
    is_collection: bool,
    is_group: bool,
    is_ungrouped: bool,
}

/// # Safety
/// The texts are valid during `'a`.
unsafe fn members<'a>(systems: &List<GroupMember>) -> Vec<Member<'a>> {
    // SAFETY: guaranteed by the caller
    let systems = unsafe { systems.get() };
    let member = |system: &GroupMember| Member {
        // SAFETY: guaranteed by the caller
        name: unsafe { system.name.get() },
        // SAFETY: guaranteed by the caller
        group: unsafe { system.group.get() },
        is_collection: system.is_collection,
        is_group: system.is_group,
        is_ungrouped: system.is_ungrouped,
    };
    systems.iter().map(member).collect()
}

/// The places are those of the list of the systems.
#[repr(C)]
pub struct SystemGroup {
    name: Text,
    /// -1 if it is not one of the systems.
    place: isize,
    is_hidden: bool,
    systems: List<usize>,
}

#[repr(C)]
pub struct GroupsHost {
    context: *mut c_void,
    leave: unsafe extern "C" fn(context: *mut c_void, place: usize),
    leave_alone: unsafe extern "C" fn(context: *mut c_void, place: usize),
    make: unsafe extern "C" fn(context: *mut c_void, group: &SystemGroup),
}

/// Says which systems are not in a group after all, then the groups to make.
///
/// # Safety
/// The lists and their texts are valid, and the functions of the host accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_groups(
    systems: List<GroupMember>,
    hidden: Texts,
    hides_alone: bool,
    host: &GroupsHost,
) {
    // SAFETY: guaranteed by the caller
    let (systems, hidden) = unsafe { (members(&systems), hidden.get()) };
    let found = groups(&systems, &hidden, hides_alone);
    for place in found.parents {
        // SAFETY: guaranteed by the caller
        unsafe { (host.leave)(host.context, place) }
    }
    for place in found.alone {
        // SAFETY: guaranteed by the caller
        unsafe { (host.leave_alone)(host.context, place) }
    }
    for group in found.groups {
        let made = SystemGroup {
            name: group.name.into(),
            place: group.place.map_or(-1, |place| place as isize),
            is_hidden: group.is_hidden,
            systems: group.systems.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; `make` does not keep the group
        unsafe { (host.make)(host.context, &made) }
    }
}

/// The names of the groups that are not hidden.
///
/// # Safety
/// The lists and their texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_group_names(
    systems: List<GroupMember>,
    hidden: Texts,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (systems, hidden) = unsafe { (members(&systems), hidden.get()) };
    // SAFETY: guaranteed by the caller
    let add = unsafe { sink(out, add) };
    group_names(&systems, &hidden).into_iter().for_each(add);
}

/// The place of the next visible system, or of the one before. -1 if none is visible.
///
/// # Safety
/// `is_visible` accepts the context.
#[no_mangle]
pub unsafe extern "C" fn es_system_neighbor(
    count: usize,
    from: usize,
    is_after: bool,
    context: *mut c_void,
    is_visible: unsafe extern "C" fn(context: *mut c_void, place: usize) -> bool,
) -> isize {
    // SAFETY: guaranteed by the caller
    let is_visible = |place: &usize| unsafe { is_visible(context, *place) };
    neighbor(count, from, is_after, is_visible).map_or(-1, |place| place as isize)
}

#[repr(C)]
pub struct PlayedGame {
    is_favorite: bool,
    is_hidden: bool,
    times: Text,
    seconds: Text,
    last: Text,
}

#[repr(C)]
pub struct GameTotals {
    favorites: i32,
    hidden: i32,
    played: i32,
    times: i32,
    seconds: i64,
    /// -1 if no game was played.
    most_played: isize,
}

/// `read` gives a game: its texts are valid until the next one. `append` receives the last date.
///
/// # Safety
/// `read` accepts the context, and `append` accepts `last`.
#[no_mangle]
pub unsafe extern "C" fn es_system_totals(
    count: usize,
    context: *mut c_void,
    read: unsafe extern "C" fn(context: *mut c_void, place: usize) -> PlayedGame,
    last: *mut c_void,
    append: Append,
) -> GameTotals {
    let mut totals = Totals::default();
    for place in 0..count {
        // SAFETY: guaranteed by the caller
        let game = unsafe { read(context, place) };
        // SAFETY: guaranteed by the caller
        let (times, seconds, last) =
            unsafe { (game.times.get(), game.seconds.get(), game.last.get()) };
        totals.add(&Played {
            is_favorite: game.is_favorite,
            is_hidden: game.is_hidden,
            times,
            seconds,
            last,
        });
    }
    // SAFETY: guaranteed by the caller
    let mut give_last = unsafe { sink(last, append) };
    give_last(&totals.last);
    GameTotals {
        favorites: totals.favorites,
        hidden: totals.hidden,
        played: totals.played,
        times: totals.times,
        seconds: totals.seconds,
        most_played: totals.most_played().map_or(-1, |place| place as isize),
    }
}

/// Gives the names of the first two games of a system for the description of its folder in a group.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_folder_names(names: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let names = unsafe { names.get() };
    let text = folder_description_names(names);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}
