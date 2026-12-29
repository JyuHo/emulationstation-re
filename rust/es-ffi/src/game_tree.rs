//! The tree of the games. ES has one, that its threads share.

use crate::text::{sink, Append, Text};
use es_utils::game_tree::{Answer, Entry, Id, Tree};
use std::ffi::c_void;
use std::sync::{LazyLock, PoisonError, RwLock, RwLockReadGuard, RwLockWriteGuard};

/// The address of the `FileData` of an entry. Rust only gives it back.
type Value = usize;

static TREE: LazyLock<RwLock<Tree<Value>>> = LazyLock::new(RwLock::default);

fn read() -> RwLockReadGuard<'static, Tree<Value>> {
    TREE.read().unwrap_or_else(PoisonError::into_inner)
}

fn write() -> RwLockWriteGuard<'static, Tree<Value>> {
    TREE.write().unwrap_or_else(PoisonError::into_inner)
}

/// Receives entries, all at once. The list is only valid during the call.
type Give = unsafe extern "C" fn(out: *mut c_void, values: *const Value, count: usize);

/// # Safety
/// `give` accepts `out`.
unsafe fn give_all(values: &[Value], out: *mut c_void, give: Give) {
    // SAFETY: guaranteed by the caller
    unsafe { give(out, values.as_ptr(), values.len()) }
}

fn values(tree: &Tree<Value>, ids: impl IntoIterator<Item = Id>) -> Vec<Value> {
    ids.into_iter().filter_map(|id| tree.value(id)).collect()
}

#[repr(C)]
pub struct NewEntry<'a> {
    value: Value,
    path: Text,
    source: Option<&'a Id>,
    kind: u8,
    is_virtual: bool,
    is_whole: bool,
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_tree_add(entry: &NewEntry) -> Id {
    let entry = Entry {
        value: entry.value,
        kind: entry.kind,
        // SAFETY: guaranteed by the caller
        path: unsafe { entry.path.get() }.into(),
        source: entry.source.copied(),
        is_virtual: entry.is_virtual,
        is_whole: entry.is_whole,
    };
    write().add(entry)
}

#[no_mangle]
pub extern "C" fn es_tree_remove(id: Id) {
    write().remove(id);
}

/// # Safety
/// `append` accepts `out`. It does not use the tree.
#[no_mangle]
pub unsafe extern "C" fn es_tree_path(id: Id, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(read().path(id));
}

#[no_mangle]
pub extern "C" fn es_tree_is_remote(id: Id) -> bool {
    read().is_remote(id)
}

#[no_mangle]
pub extern "C" fn es_tree_set_remote(id: Id, is_remote: bool) {
    write().set_remote(id, is_remote);
}

/// Zero if it is not in a folder.
#[no_mangle]
pub extern "C" fn es_tree_parent(id: Id) -> Value {
    let tree = read();
    let parent = tree.parent(id).and_then(|parent| tree.value(parent));
    parent.unwrap_or_default()
}

#[no_mangle]
pub extern "C" fn es_tree_count(folder: Id) -> usize {
    read().children(folder).count()
}

/// # Safety
/// `give` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_tree_children(folder: Id, out: *mut c_void, give: Give) {
    let tree = read();
    let children = values(&tree, tree.children(folder));
    drop(tree);
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&children, out, give) }
}

#[no_mangle]
pub extern "C" fn es_tree_add_child(folder: Id, child: Id, is_home: bool) {
    write().add_child(folder, child, is_home);
}

#[no_mangle]
pub extern "C" fn es_tree_remove_child(folder: Id, child: Id) {
    write().remove_child(folder, child);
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
    let mut tree = write();
    let taken = if only_virtual {
        tree.take_virtual_folders(folder)
    } else {
        tree.take_children(folder)
    };
    let taken = values(&tree, taken);
    drop(tree);
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&taken, out, give) }
}

/// Takes a game out of the folders that show it.
#[no_mangle]
pub extern "C" fn es_tree_remove_shown(folder: Id, game: Id) {
    write().remove_shown(folder, game);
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
    write().set_order(folder, order);
}

/// Zero if there is none.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_tree_find(folder: Id, path: Text) -> Value {
    let tree = read();
    // SAFETY: guaranteed by the caller
    let found = tree.find(folder, unsafe { path.get() });
    found.and_then(|id| tree.value(id)).unwrap_or_default()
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
    let walk = read().walk(folder, kinds, with_virtual);
    let found = walk.choose(|value| match asked.ask {
        // SAFETY: guaranteed by the caller
        Some(ask) => unsafe { ask(asked.context, value) },
        None => Answer::Give,
    });
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&found, out, give) }
}
