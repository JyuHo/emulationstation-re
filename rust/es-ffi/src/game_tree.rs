//! The tree of the games. ES has one, that its threads share.

use crate::library::library;
use crate::text::{sink, Append, Text};
use es_utils::game_fields::Fields;
use es_utils::game_tree::{Answer, Entry, Id, Tree};
use es_utils::library::{Shelf, SystemId, Value};
use std::ffi::c_void;
use std::sync::{Arc, RwLockReadGuard, RwLockWriteGuard};

fn read() -> RwLockReadGuard<'static, Shelf> {
    library().read()
}

fn write() -> RwLockWriteGuard<'static, Shelf> {
    library().write()
}

/// Receives entries, all at once. The list is only valid during the call.
pub(crate) type Give = unsafe extern "C" fn(out: *mut c_void, values: *const Value, count: usize);

/// # Safety
/// `give` accepts `out`.
pub(crate) unsafe fn give_all(values: &[Value], out: *mut c_void, give: Give) {
    // SAFETY: guaranteed by the caller
    unsafe { give(out, values.as_ptr(), values.len()) }
}

pub(crate) fn values(tree: &Tree<Value>, ids: impl IntoIterator<Item = Id>) -> Vec<Value> {
    ids.into_iter().filter_map(|id| tree.value(id)).collect()
}

#[repr(C)]
pub struct NewEntry<'a> {
    value: Value,
    path: Text,
    source: Option<&'a Id>,
    /// Null for the entry of a collection
    fields: *const Fields,
    /// The system that shows it
    system: SystemId,
    kind: u8,
    is_virtual: bool,
    is_whole: bool,
}

/// # Safety
/// The path is valid, and the fields come from `es_metadata_new` if there are some.
#[no_mangle]
pub unsafe extern "C" fn es_tree_add(entry: &NewEntry) -> Id {
    let fields = (!entry.fields.is_null()).then(|| {
        // SAFETY: guaranteed by the caller. C++ keeps its own count.
        unsafe {
            Arc::increment_strong_count(entry.fields);
            Arc::from_raw(entry.fields)
        }
    });
    let entry = Entry {
        value: entry.value,
        kind: entry.kind,
        // SAFETY: guaranteed by the caller
        path: unsafe { entry.path.get() }.into(),
        source: entry.source.copied(),
        system: (entry.system != SystemId::default()).then_some(entry.system),
        fields,
        is_virtual: entry.is_virtual,
        is_whole: entry.is_whole,
    };
    write().tree.add(entry)
}

#[no_mangle]
pub extern "C" fn es_tree_remove(id: Id) {
    write().tree.remove(id);
    library().forget_versions();
}

/// # Safety
/// `append` accepts `out`. It does not use the tree.
#[no_mangle]
pub unsafe extern "C" fn es_tree_path(id: Id, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(read().tree.path(id));
}

#[no_mangle]
pub extern "C" fn es_tree_is_remote(id: Id) -> bool {
    read().tree.is_remote(id)
}

#[no_mangle]
pub extern "C" fn es_tree_set_remote(id: Id, is_remote: bool) {
    write().tree.set_remote(id, is_remote);
}

/// Zero if it is not in a folder.
#[no_mangle]
pub extern "C" fn es_tree_parent(id: Id) -> Value {
    let shelf = read();
    let parent = shelf
        .tree
        .parent(id)
        .and_then(|parent| shelf.tree.value(parent));
    parent.unwrap_or_default()
}

#[no_mangle]
pub extern "C" fn es_tree_count(folder: Id) -> usize {
    read().tree.children(folder).count()
}

/// # Safety
/// `give` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_tree_children(folder: Id, out: *mut c_void, give: Give) {
    let shelf = read();
    let children = values(&shelf.tree, shelf.tree.children(folder));
    drop(shelf);
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&children, out, give) }
}

#[no_mangle]
pub extern "C" fn es_tree_add_child(folder: Id, child: Id, is_home: bool) {
    write().tree.add_child(folder, child, is_home);
    library().forget_versions();
}

#[no_mangle]
pub extern "C" fn es_tree_remove_child(folder: Id, child: Id) {
    write().tree.remove_child(folder, child);
    library().forget_versions();
}

/// Empties a folder, and gives what was in it, or only takes the virtual folders.
///
/// # Safety
/// `give` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_tree_take(
    folder: Id,
    only_virtual: bool,
    out: *mut c_void,
    give: Give,
) {
    let mut shelf = write();
    let taken = if only_virtual {
        shelf.tree.take_virtual_folders(folder)
    } else {
        shelf.tree.take_children(folder)
    };
    let taken = values(&shelf.tree, taken);
    drop(shelf);
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&taken, out, give) }
}

/// Takes a game out of the folders that show it.
#[no_mangle]
pub extern "C" fn es_tree_remove_shown(folder: Id, game: Id) {
    write().tree.remove_shown(folder, game);
    library().forget_versions();
}

/// # Safety
/// `order` points to `count` entries.
#[no_mangle]
pub unsafe extern "C" fn es_tree_set_order(folder: Id, order: *const Id, count: usize) {
    if count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let order = unsafe { std::slice::from_raw_parts(order, count) };
    write().tree.set_order(folder, order);
}

/// Zero if there is none.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_tree_find(folder: Id, path: Text) -> Value {
    let shelf = read();
    // SAFETY: guaranteed by the caller
    let found = shelf.tree.find(folder, unsafe { path.get() });
    found
        .and_then(|id| shelf.tree.value(id))
        .unwrap_or_default()
}

/// What a walk gives, and the questions that it asks
#[repr(C)]
pub struct Asked {
    context: *mut c_void,
    /// Nothing: all the entries are given
    ask: Option<unsafe extern "C" fn(context: *mut c_void, value: Value) -> Answer>,
}

/// Gives what is in a folder and in those that are in it.
///
/// # Safety
/// `ask` accepts its context, and `give` accepts `out`. They can use the tree.
#[no_mangle]
pub unsafe extern "C" fn es_tree_walk(
    folder: Id,
    kinds: u8,
    with_virtual: bool,
    asked: Asked,
    out: *mut c_void,
    give: Give,
) {
    let walk = read().tree.walk(folder, kinds, with_virtual);
    let found = walk.choose(|value| match asked.ask {
        // SAFETY: guaranteed by the caller
        Some(ask) => unsafe { ask(asked.context, value) },
        None => Answer::Give,
    });
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&found, out, give) }
}
