//! What the web API tells and receives about the games.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::web_games::{self, media, read, Game, Games, System as WebSystem};
use std::ffi::c_void;

/// `EsWebGame` of `es_rust_web_games.h`.
#[repr(C)]
pub struct WebGame {
    id: Text,
    path: Text,
    name: Text,
    system: Text,
    source: Text,
}

#[no_mangle]
pub extern "C" fn es_web_games_new(is_list: bool) -> *mut Games {
    Box::into_raw(Box::new(Games::new(is_list)))
}

/// # Safety
/// The texts of the game are valid, and `value` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_web_games_add(
    games: &mut Games,
    game: &WebGame,
    has_paths: bool,
    context: *const c_void,
    value: unsafe extern "C" fn(
        context: *const c_void,
        field: u8,
        out: *mut c_void,
        append: Append,
    ),
) {
    // SAFETY: guaranteed by the caller
    let game = unsafe {
        Game {
            id: game.id.get(),
            path: game.path.get(),
            name: game.name.get(),
            system: game.system.get(),
            source: game.source.get(),
        }
    };
    games.add(&game, has_paths, |field| {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: guaranteed by the caller
        unsafe { value(context, field as u8, (&raw mut out).cast(), append_to_vec) };
        out
    });
}

/// Gives the JSON text.
///
/// # Safety
/// `games` comes from `es_web_games_new` and is not used afterwards, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_games_finish(games: *mut Games, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&Box::from_raw(games).finish()) };
}

/// Gives the fields that a client sent.
///
/// # Safety
/// The text is valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_game_read(
    json: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, field: u8, value: Text),
) {
    // SAFETY: guaranteed by the caller
    read(unsafe { json.get() }, |field, value| unsafe {
        set(out, field as u8, value.into());
    });
}

/// Returns the field of a media that a client sent, and gives its extension. -1 if ES cannot show it there.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_game_media(
    key: Text,
    content_type: Text,
    out: *mut c_void,
    append: Append,
) -> i32 {
    // SAFETY: guaranteed by the caller
    match media(unsafe { key.get() }, unsafe { content_type.get() }) {
        Some((field, extension)) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&extension) };
            field as i32
        }
        None => -1,
    }
}

/// Gives the capabilities of the web API as JSON.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_caps(version: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let version = unsafe { version.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&web_games::caps(version)) }
}

/// `EsWebSystem` of `es_rust_web_games.h`.
#[repr(C)]
pub struct WebSystemData {
    name: Text,
    full_name: Text,
    hardware_type: Text,
    manufacturer: Text,
    release_year: i32,
    theme: Text,
    extensions: Texts,
    visible: bool,
    group: Text,
    collection: bool,
    game_system: bool,
    group_system: bool,
    total_games: i32,
    visible_games: i32,
    favorite_games: i32,
    played_games: i32,
    hidden_games: i32,
    most_played_game: Text,
    has_logo: bool,
    logo: Text,
}

/// # Safety
/// The texts are valid.
unsafe fn system(data: &WebSystemData) -> WebSystem<'_> {
    // SAFETY: guaranteed by the caller
    unsafe {
        WebSystem {
            name: data.name.get(),
            full_name: data.full_name.get(),
            hardware_type: data.hardware_type.get(),
            manufacturer: data.manufacturer.get(),
            release_year: data.release_year,
            theme: data.theme.get(),
            extensions: data.extensions.get(),
            visible: data.visible,
            group: data.group.get(),
            collection: data.collection,
            game_system: data.game_system,
            group_system: data.group_system,
            total_games: data.total_games,
            visible_games: data.visible_games,
            favorite_games: data.favorite_games,
            played_games: data.played_games,
            hidden_games: data.hidden_games,
            most_played_game: data.most_played_game.get(),
            logo: data.has_logo.then(|| data.logo.get()),
        }
    }
}

/// Gives one system as the web API describes it.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_system_json(
    data: &WebSystemData,
    localpaths: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let system = unsafe { system(data) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&web_games::system_json(&system, localpaths)) }
}

/// Gives the list of systems as the web API describes it.
///
/// # Safety
/// The list and its texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_system_list_json(
    data: *const WebSystemData,
    count: usize,
    localpaths: bool,
    out: *mut c_void,
    append: Append,
) {
    let list = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(data, count) }
    };
    let systems: Vec<WebSystem> = list
        .iter()
        // SAFETY: guaranteed by the caller
        .map(|data| unsafe { system(data) })
        .collect();
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&web_games::system_list_json(&systems, localpaths)) }
}

type ObjectAdd = unsafe extern "C" fn(out: *mut c_void, object: *mut c_void);
type NodeTextOut = unsafe extern "C" fn(
    context: *mut c_void,
    object: *mut c_void,
    out: *mut c_void,
    append: Append,
);

unsafe extern "C" fn push_object(out: *mut c_void, object: *mut c_void) {
    // SAFETY: `out` is the `Vec<usize>` of the collector during the call
    unsafe {
        (*out.cast::<Vec<usize>>()).push(object as usize);
    }
}

/// `EsWebGameTreeHost` of `es_rust_web_games.h`.
#[repr(C)]
pub struct TreeHost {
    context: *mut c_void,
    children: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, ObjectAdd),
    is_folder: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    path: NodeTextOut,
}

struct TreeCallbacks<'a>(&'a TreeHost);

impl web_games::FileTree for TreeCallbacks<'_> {
    type Node = usize;

    fn children(&self, folder: usize) -> Vec<usize> {
        let mut out = Vec::new();
        // SAFETY: the callback adds the children to `out` before returning
        unsafe {
            (self.0.children)(
                self.0.context,
                folder as *mut c_void,
                (&raw mut out).cast(),
                push_object,
            )
        };
        out
    }

    fn is_folder(&self, node: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.0.is_folder)(self.0.context, node as *mut c_void) }
    }

    fn path(&self, node: usize) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends the path to `out` before returning
        unsafe {
            (self.0.path)(
                self.0.context,
                node as *mut c_void,
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }
}

/// Whether a system is shown as a folder of the file manager.
#[no_mangle]
pub extern "C" fn es_web_is_folder_system(
    collection: bool,
    group_system: bool,
    game_system: bool,
    has_root: bool,
) -> bool {
    web_games::is_folder_system(collection, group_system, game_system, has_root)
}

/// The MD5 of a game path in lowercase hexadecimal.
///
/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_game_id(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let id = web_games::game_id(path);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&id) }
}

/// The first non-folder whose path has this MD5, or null.
///
/// # Safety
/// The host callbacks accept its context and the id is valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_find_file_by_id(
    host: &TreeHost,
    root: *mut c_void,
    id: Text,
) -> *mut c_void {
    if root.is_null() {
        return std::ptr::null_mut();
    }
    let tree = TreeCallbacks(host);
    // SAFETY: guaranteed by the caller
    let id = unsafe { id.get() };
    web_games::find_file_by_id(&tree, root as usize, id)
        .map_or(std::ptr::null_mut(), |node| node as *mut c_void)
}

/// The non-folder entries of a system in the order of the recursive walk.
///
/// # Safety
/// The host callbacks accept its context, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_list_files(
    host: &TreeHost,
    root: *mut c_void,
    out: *mut c_void,
    add: ObjectAdd,
) {
    if root.is_null() {
        return;
    }
    let tree = TreeCallbacks(host);
    for file in web_games::list_files(&tree, root as usize) {
        // SAFETY: guaranteed by the caller; `add` copies the handle
        unsafe { add(out, file as *mut c_void) }
    }
}

/// `EsWebGameSearchHost` of `es_rust_web_games.h`.
#[repr(C)]
pub struct SearchHost {
    context: *mut c_void,
    systems: unsafe extern "C" fn(*mut c_void, *mut c_void, ObjectAdd),
    is_collection: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_game_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    games: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, ObjectAdd),
    path: NodeTextOut,
    full_path: NodeTextOut,
}

struct SearchCallbacks<'a>(&'a SearchHost);

impl web_games::SearchHost for SearchCallbacks<'_> {
    type System = usize;
    type Game = usize;

    fn systems(&self) -> Vec<usize> {
        let mut out = Vec::new();
        // SAFETY: the callback adds the systems to `out` before returning
        unsafe { (self.0.systems)(self.0.context, (&raw mut out).cast(), push_object) };
        out
    }

    fn is_collection(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.0.is_collection)(self.0.context, system as *mut c_void) }
    }

    fn is_game_system(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.0.is_game_system)(self.0.context, system as *mut c_void) }
    }

    fn games(&self, system: usize) -> Vec<usize> {
        let mut out = Vec::new();
        // SAFETY: the callback adds the games to `out` before returning
        unsafe {
            (self.0.games)(
                self.0.context,
                system as *mut c_void,
                (&raw mut out).cast(),
                push_object,
            )
        };
        out
    }

    fn full_path(&self, game: usize) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends the path to `out` before returning
        unsafe {
            (self.0.full_path)(
                self.0.context,
                game as *mut c_void,
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }

    fn path(&self, game: usize) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends the path to `out` before returning
        unsafe {
            (self.0.path)(
                self.0.context,
                game as *mut c_void,
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }
}

/// The first game of an eligible system whose full path or path matches, or null.
///
/// # Safety
/// The host callbacks accept its context and the path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_find_game_by_path(host: &SearchHost, path: Text) -> *mut c_void {
    let callbacks = SearchCallbacks(host);
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    web_games::find_game_by_path(&callbacks, path)
        .map_or(std::ptr::null_mut(), |game| game as *mut c_void)
}

/// `EsWebCollectionsHost` of `es_rust_web_games.h`.
#[repr(C)]
pub struct CollectionsHost {
    context: *mut c_void,
    system_count: unsafe extern "C" fn(*mut c_void) -> usize,
    system_at: unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void,
    is_collection: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    has_path: unsafe extern "C" fn(*mut c_void, *mut c_void, Text) -> bool,
}

struct CollectionsCallbacks<'a>(&'a CollectionsHost);

impl web_games::CollectionsHost for CollectionsCallbacks<'_> {
    type System = usize;

    fn system_count(&self) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.0.system_count)(self.0.context) }
    }

    fn system_at(&self, place: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.0.system_at)(self.0.context, place) as usize }
    }

    fn is_collection(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.0.is_collection)(self.0.context, system as *mut c_void) }
    }

    fn has_path(&self, system: usize, path: &[u8]) -> bool {
        // SAFETY: the path is valid during the call and the callback does not keep it
        unsafe { (self.0.has_path)(self.0.context, system as *mut c_void, path.into()) }
    }
}

/// The collections that hold a game path, in the order of the systems.
///
/// # Safety
/// The host callbacks accept its context, the path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_collections_with_path(
    host: &CollectionsHost,
    path: Text,
    out: *mut c_void,
    add: ObjectAdd,
) {
    let callbacks = CollectionsCallbacks(host);
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    for collection in web_games::collections_with_path(&callbacks, path) {
        // SAFETY: guaranteed by the caller; `add` copies the handle
        unsafe { add(out, collection as *mut c_void) }
    }
}

/// The body and status of the answer to the running game page.
///
/// # Safety
/// The text is valid, `append` accepts `out`, and `status` is valid or null.
#[no_mangle]
pub unsafe extern "C" fn es_web_running_game_reply(
    game: Text,
    out: *mut c_void,
    append: Append,
    status: *mut u16,
) {
    // SAFETY: guaranteed by the caller
    let game = unsafe { game.get() };
    let (code, body) = web_games::running_game_reply(game);
    // SAFETY: guaranteed by the caller
    if let Some(status) = unsafe { status.as_mut() } {
        *status = code;
    }
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(body) }
}

/// The body and status of the answer to the idle page.
///
/// # Safety
/// `append` accepts `out`, and `status` is valid or null.
#[no_mangle]
pub unsafe extern "C" fn es_web_idle_reply(
    is_idle: bool,
    out: *mut c_void,
    append: Append,
    status: *mut u16,
) {
    let (code, body) = web_games::idle_reply(is_idle);
    // SAFETY: guaranteed by the caller
    if let Some(status) = unsafe { status.as_mut() } {
        *status = code;
    }
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(body) }
}
