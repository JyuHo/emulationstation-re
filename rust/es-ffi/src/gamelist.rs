//! Reads and writes the `gamelist.xml` of the systems for ES, that keeps the games.

use crate::disk::changer;
use crate::list::List;
use crate::metadata::Host;
use crate::text::{append_to_vec, Append, Text};
use es_utils::game_fields::{Fields, State};
use es_utils::gamelist::{self, Files, Game};
use es_utils::gamelist_files::{Lists, System};
use es_utils::gamelist_load::{self, Found, Games, Source};
use es_utils::host::Level;
use es_utils::metadata;
use es_utils::xml_tree::Tree;
use std::ffi::c_void;
use std::sync::Arc;

/// The address of a `FileData`. Zero: there is none.
type Value = usize;

#[repr(C)]
pub struct Known {
    value: Value,
    is_folder: bool,
}

/// `EsFoundGame`
#[repr(C)]
pub struct FoundGame<'a> {
    document: &'a Tree,
    node: u32,
    path: Text,
    is_folder: bool,
    is_recovered: bool,
}

/// `EsGameFiles`: the functions accept the context and any text, that they only use before they return.
#[repr(C)]
pub struct GameFiles {
    context: *mut c_void,
    root: Value,
    folder: Text,
    from: From,
    max_depth: usize,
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
    load: unsafe extern "C" fn(*mut c_void, item: Value, found: &FoundGame),
    log: unsafe extern "C" fn(*mut c_void, is_error: bool, line: Text),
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

impl GameFiles {
    fn source(&self) -> Source {
        match self.from {
            From::List => Source::List,
            From::Disk => Source::Disk(self.max_depth),
            From::Request => Source::Request,
        }
    }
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

    fn load(&mut self, item: Value, found: &Found) {
        let found = FoundGame {
            document: found.tree,
            node: found.node,
            path: found.path.into(),
            is_folder: found.is_folder,
            is_recovered: found.is_recovered,
        };
        // SAFETY: as above
        unsafe { (self.load)(self.context, item, &found) }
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

/// `EsGamelistGame`
#[repr(C)]
pub struct GameData {
    fields: *const Fields,
    path: Text,
    canonical: Text,
    name: Text,
    is_folder: bool,
}

impl GameData {
    /// # Safety
    /// The fields are valid.
    unsafe fn now(&self) -> Arc<State> {
        // SAFETY: guaranteed by the caller
        unsafe { &*self.fields }.now()
    }

    /// # Safety
    /// The texts are valid during `'a`.
    unsafe fn get<'a>(&self, fields: &'a State) -> Game<'a> {
        // SAFETY: guaranteed by the caller
        unsafe {
            Game {
                fields,
                path: self.path.get(),
                canonical: self.canonical.get(),
                name: self.name.get(),
                is_folder: self.is_folder,
            }
        }
    }
}

/// # Safety
/// The games are valid.
unsafe fn states(games: &List<GameData>) -> Vec<Arc<State>> {
    // SAFETY: guaranteed by the caller
    let games = unsafe { games.get() };
    // SAFETY: guaranteed by the caller
    games.iter().map(|game| unsafe { game.now() }).collect()
}

/// # Safety
/// The games are valid during `'a`.
unsafe fn all<'a>(games: &List<GameData>, states: &'a [Arc<State>]) -> Vec<Game<'a>> {
    // SAFETY: guaranteed by the caller
    let games = unsafe { games.get() }.iter().zip(states);
    // SAFETY: guaranteed by the caller
    let games = games.map(|(game, state)| unsafe { game.get(state) });
    games.collect()
}

/// `EsGamelistHost`: what the lists need of ES
#[repr(C)]
pub struct GamelistHost {
    fields: Host,
    canonical: unsafe extern "C" fn(path: Text, folder: Text, out: *mut c_void, append: Append),
    log: unsafe extern "C" fn(level: Level, line: Text),
    use_cache: bool,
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

    fn log(&self, level: Level, line: &[u8]) {
        // SAFETY: as above
        unsafe { (self.log)(level, line.into()) }
    }
}

/// `EsGamelists`: the lists of a system
#[repr(C)]
pub struct Gamelists<'a> {
    name: Text,
    folder: Text,
    root: Text,
    data: Text,
    host: &'a GamelistHost,
}

impl<'a> Gamelists<'a> {
    /// # Safety
    /// The texts are valid as long as the result.
    unsafe fn get(&self) -> Lists<'a, GamelistHost> {
        // SAFETY: guaranteed by the caller
        let system = unsafe {
            System {
                name: self.name.get(),
                folder: self.folder.get(),
                root: self.root.get(),
                data: self.data.get(),
            }
        };
        Lists {
            system,
            host: self.host,
            disk: changer(self.host.use_cache),
        }
    }
}

/// Reads the games of a system, then the ones that changed since. Gives the size of the list.
///
/// # Safety
/// The texts are valid, and the functions follow what `GameFiles` says.
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_read(lists: &Gamelists, mut files: &GameFiles) -> u64 {
    // SAFETY: guaranteed by the caller
    let lists = unsafe { lists.get() };
    lists.read(files.root, files.source(), &mut files)
}

/// Reads a list that comes from another program.
///
/// # Safety
/// As [`es_gamelists_read`].
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_receive(
    lists: &Gamelists,
    text: Text,
    mut files: &GameFiles,
) {
    // SAFETY: guaranteed by the caller
    let (lists, text) = unsafe { (lists.get(), text.get()) };
    lists.receive(text, files.root, files.source(), &mut files);
}

/// Writes the games that changed in the list.
///
/// # Safety
/// The games and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_update(lists: &Gamelists, games: List<GameData>) {
    // SAFETY: guaranteed by the caller
    unsafe { lists.get().update(&all(&games, &states(&games))) }
}

/// Removes from the list what has no file any more.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_pack(lists: &Gamelists) {
    // SAFETY: guaranteed by the caller
    unsafe { lists.get() }.pack();
}

/// Writes the games that `changed` and the new ones, removes those that are gone, and repairs their medias.
///
/// # Safety
/// The games and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_clean(
    lists: &Gamelists,
    changed: List<GameData>,
    games: List<GameData>,
) {
    // SAFETY: guaranteed by the caller
    let (lists, now) = unsafe { (lists.get(), (states(&changed), states(&games))) };
    // SAFETY: guaranteed by the caller
    unsafe { lists.clean(&all(&changed, &now.0), &all(&games, &now.1)) }
}

/// Writes a list with a single game. False if there is nothing to write, or if it cannot be written.
///
/// # Safety
/// The game and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_write_game(
    lists: &Gamelists,
    game: &GameData,
    path: Text,
    size: u64,
    is_whole: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (lists, state, path) = unsafe { (lists.get(), game.now(), path.get()) };
    // SAFETY: guaranteed by the caller
    let game = unsafe { game.get(&state) };
    lists.write_game(&game, path, size, is_whole)
}

/// Writes the recovery file of a game.
///
/// # Safety
/// The game and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_keep_game(
    lists: &Gamelists,
    game: &GameData,
    size: u64,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { lists.get().keep_game(&game.get(&game.now()), size) }
}

/// Removes the recovery file of a game. False if it has none.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelists_forget_game(lists: &Gamelists, path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { lists.get().forget_game(path.get()) }
}

/// Whether the current path points into the cache of the server.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gamelist_media_is_cached(current: Text, cache_root: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (current, cache_root) = unsafe { (current.get(), cache_root.get()) };
    gamelist::media_is_cached(current, cache_root)
}
