//! Reads the games of a `gamelist.xml` for ES, that keeps them.

use crate::text::{append_to_vec, Append, Text};
use es_utils::gamelist_load::{self, Games, Source};
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

/// The address of a `FileData`. Zero: there is none.
type Value = usize;

#[repr(C)]
pub struct Known {
    value: Value,
    is_folder: bool,
}

/// `EsGameFiles`: the functions accept the context and any text, that they only use before they return.
#[repr(C)]
pub struct GameFiles {
    context: *mut c_void,
    root: Value,
    folder: Text,
    find: unsafe extern "C" fn(*mut c_void, path: Text) -> Known,
    add: unsafe extern "C" fn(
        *mut c_void,
        folder: Value,
        path: Text,
        key: Text,
        is_folder: bool,
    ) -> Value,
    has_extension: unsafe extern "C" fn(*mut c_void, extension: Text) -> bool,
    exists: unsafe extern "C" fn(*mut c_void, path: Text) -> bool,
    resolve: unsafe extern "C" fn(*mut c_void, path: Text, out: *mut c_void, append: Append),
    load: unsafe extern "C" fn(*mut c_void, item: Value, node: u32, path: Text, is_folder: bool),
    log: unsafe extern "C" fn(*mut c_void, is_error: bool, line: Text),
}

impl Games for &GameFiles {
    type Item = Value;

    fn find(&self, path: &[u8]) -> Option<(Value, bool)> {
        // SAFETY: the functions accept these values
        let known = unsafe { (self.find)(self.context, path.into()) };
        (known.value != 0).then_some((known.value, known.is_folder))
    }

    fn add(&mut self, folder: Value, path: &[u8], key: &[u8], is_folder: bool) -> Option<Value> {
        // SAFETY: as above
        let item = unsafe { (self.add)(self.context, folder, path.into(), key.into(), is_folder) };
        (item != 0).then_some(item)
    }

    fn has_extension(&self, extension: &[u8]) -> bool {
        // SAFETY: as above
        unsafe { (self.has_extension)(self.context, extension.into()) }
    }

    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: as above
        unsafe { (self.exists)(self.context, path.into()) }
    }

    fn resolve(&self, path: &[u8]) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        let to = (&raw mut out).cast();
        // SAFETY: as above
        unsafe { (self.resolve)(self.context, path.into(), to, append_to_vec) };
        out
    }

    fn load(&mut self, item: Value, node: u32, path: &[u8], is_folder: bool) {
        // SAFETY: as above
        unsafe { (self.load)(self.context, item, node, path.into(), is_folder) }
    }

    fn log(&self, is_error: bool, line: &[u8]) {
        // SAFETY: as above
        unsafe { (self.log)(self.context, is_error, line.into()) }
    }
}

/// Finds a game, or adds it with the folders that lead to it. Zero if it has no place in the system.
///
/// # Safety
/// The texts are valid, and the functions follow what `GameFiles` says.
#[no_mangle]
pub unsafe extern "C" fn es_game_place(mut files: &GameFiles, path: Text) -> Value {
    // SAFETY: guaranteed by the caller
    let (folder, path) = unsafe { (files.folder.get(), path.get()) };
    let root = (files.root, folder);
    gamelist_load::place(&mut files, root, path, false).unwrap_or_default()
}

/// `EsGamelistSource`
#[allow(dead_code)] // C++ gives them
#[repr(u8)]
#[derive(Clone, Copy)]
pub enum From {
    List,
    Disk,
    Request,
}

/// Reads the games of a list. `max_depth`: how far the disk was read, or zero if there is no limit
///
/// # Safety
/// As [`es_game_place`]. `load` can read the list, but does not change it.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_load(
    tree: &Tree,
    list: u32,
    from: From,
    max_depth: usize,
    mut files: &GameFiles,
) {
    // SAFETY: guaranteed by the caller
    let root = (files.root, unsafe { files.folder.get() });
    let source = match from {
        From::List => Source::List,
        From::Disk => Source::Disk(max_depth),
        From::Request => Source::Request,
    };
    gamelist_load::load(tree, list, root, source, &mut files);
}
