//! What ES changes in the lists of games.

use crate::list::List;
use crate::metadata::Host;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::gamelist::{self, Files, Game};
use es_utils::metadata::{self, Metadata};
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

/// `EsGamelistGame` of `es_rust.h`.
#[repr(C)]
pub struct GameData {
    fields: *const Metadata,
    path: Text,
    canonical: Text,
    name: Text,
    is_folder: bool,
}

impl GameData {
    /// # Safety
    /// The fields and the texts are valid during `'a`.
    unsafe fn get<'a>(&self) -> Game<'a> {
        // SAFETY: guaranteed by the caller
        unsafe {
            Game {
                fields: &*self.fields,
                path: self.path.get(),
                canonical: self.canonical.get(),
                name: self.name.get(),
                is_folder: self.is_folder,
            }
        }
    }
}

/// `EsGamelistHost` of `es_rust.h`.
#[repr(C)]
pub struct GamelistHost {
    fields: Host,
    canonical: unsafe extern "C" fn(path: Text, folder: Text, out: *mut c_void, append: Append),
    log: unsafe extern "C" fn(line: Text),
}

impl metadata::Host for GamelistHost {
    fn home(&self) -> &[u8] {
        self.fields.home()
    }

    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
        self.fields.resolve(path, folder)
    }

    fn exists(&self, path: &[u8]) -> bool {
        self.fields.exists(path)
    }

    fn time(&self, text: &[u8]) -> i64 {
        self.fields.time(text)
    }

    fn date(&self, time: i64) -> Vec<u8> {
        self.fields.date(time)
    }
}

impl Files for GamelistHost {
    fn canonical(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        let to = (&raw mut out).cast();
        // SAFETY: the function accepts any text, and only uses it before it returns
        unsafe { (self.canonical)(path.into(), folder.into(), to, append_to_vec) };
        out
    }

    fn log(&self, line: &[u8]) {
        // SAFETY: as above
        unsafe { (self.log)(line.into()) }
    }
}

/// Adds a game at the end of a list. False if there is only its usual name to write.
///
/// # Safety
/// The game and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_add(
    tree: &mut Tree,
    list: u32,
    game: &GameData,
    folder: Text,
    whole_from: Option<&Text>,
    host: &Host,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (game, folder, whole) = unsafe {
        let whole = whole_from.map(|folder| folder.get());
        (game.get(), folder.get(), whole)
    };
    gamelist::add(tree, list, &game, folder, whole, host)
}

/// Writes the games again in a list, and returns how many of them changed it.
///
/// # Safety
/// The games and the text are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_update(
    tree: &mut Tree,
    list: u32,
    games: List<GameData>,
    folder: Text,
    host: &GamelistHost,
) -> usize {
    // SAFETY: guaranteed by the caller
    let (games, folder) = unsafe { (all(&games), folder.get()) };
    gamelist::update(tree, list, &games, folder, host)
}

/// Removes from a list what has no file any more. True if it changed.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_pack(
    tree: &mut Tree,
    list: u32,
    files: Texts,
    folder: Text,
    host: &GamelistHost,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (files, folder) = unsafe { (files.get(), folder.get()) };
    let files = files.into_iter().map(<[u8]>::to_vec).collect();
    gamelist::pack(tree, list, &files, folder, host)
}

/// Removes from a list the games that are gone, adds the new ones, and looks for the medias that are gone.
/// `keep` receives the path of each game and of each media in use. True if the list changed.
///
/// # Safety
/// The games and the text are valid, and `keep` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_clean(
    tree: &mut Tree,
    list: u32,
    games: List<GameData>,
    folder: Text,
    host: &GamelistHost,
    out: *mut c_void,
    keep: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (games, folder, keep) = unsafe { (all(&games), folder.get(), sink(out, keep)) };
    gamelist::clean(tree, list, &games, folder, host, keep)
}

/// Whether a file of the folder of a system is where the scrapers put their medias.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_is_media(path: Text, folder: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { gamelist::is_media(path.get(), folder.get()) }
}

/// Whether the current path points into the cache of the server.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_media_is_cached(current: Text, cache_root: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (current, cache_root) = unsafe { (current.get(), cache_root.get()) };
    es_utils::gamelist::media_is_cached(current, cache_root)
}

/// The value of a remote media: the saved one if the current points to another file of the cache.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_restore_media(
    current: Text,
    saved: Text,
    cache_root: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (current, saved, cache_root) = unsafe { (current.get(), saved.get(), cache_root.get()) };
    let restored = gamelist::restored_media(current, saved, cache_root);
    if let Some(value) = &restored {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(value) }
    }
    restored.is_some()
}

/// The folder of the recovery files of a system.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_recovery_folder(
    data_path: Text,
    system_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let (data_path, system_name) = unsafe { (data_path.get(), system_name.get()) };
    let path = gamelist::recovery_folder(data_path, system_name);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// The recovery file of a game, relative to the recovery folder of its system.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_recovery_relative(
    path: Text,
    root: Text,
    home: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (path, root, home) = unsafe { (path.get(), root.get(), home.get()) };
    let relative = gamelist::recovery_relative(path, root, home);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&relative) }
}

/// The name of the copy that keeps a damaged gamelist.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_damaged_path(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let damaged = gamelist::damaged_path(unsafe { path.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&damaged) }
}

/// # Safety
/// The games are valid during `'a`.
unsafe fn all<'a>(games: &List<GameData>) -> Vec<Game<'a>> {
    // SAFETY: guaranteed by the caller
    let games = unsafe { games.get() };
    let mut all = Vec::with_capacity(games.len());
    for game in games {
        // SAFETY: guaranteed by the caller
        all.push(unsafe { game.get() });
    }
    all
}
