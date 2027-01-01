//! The rules of the parent/clone versions of the games.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::game_version_rules::{self, Host as VersionHost};
use es_utils::metadata::Id;
use std::ffi::c_void;

type NodeAdd = unsafe extern "C" fn(out: *mut c_void, node: *mut c_void);
type TextAdd = unsafe extern "C" fn(out: *mut c_void, text: Text);
type TextOut = unsafe extern "C" fn(
    context: *mut c_void,
    handle: *mut c_void,
    out: *mut c_void,
    append: Append,
);
type HandleTextOut = unsafe extern "C" fn(
    context: *mut c_void,
    handle: *mut c_void,
    arg: usize,
    out: *mut c_void,
    append: Append,
);

/// `EsGameVersionRulesHost` of `es_rust_game_version_rules.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    grouping_enabled: unsafe extern "C" fn(*mut c_void) -> bool,
    source_file: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    root_folder: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    find_parent_game: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void) -> *mut c_void,
    find_child_games:
        unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, *mut c_void, NodeAdd),
    file_type: unsafe extern "C" fn(*mut c_void, *mut c_void) -> u8,
    file_path: TextOut,
    display_name: TextOut,
    metadata: unsafe extern "C" fn(*mut c_void, *mut c_void, u8, *mut c_void, Append),
    set_metadata: unsafe extern "C" fn(*mut c_void, *mut c_void, u8, Text),
    has_platform_arcade: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    has_platform_neogeo: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    mame_clone_of: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    environment: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    system_environment: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    env_start_path: TextOut,
    env_extension_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> usize,
    env_extension_at: HandleTextOut,
    bool_setting: unsafe extern "C" fn(*mut c_void, *mut c_void, Text) -> bool,
    detect_language_and_region: unsafe extern "C" fn(*mut c_void, *mut c_void, bool),
    locale: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    save_state_enabled: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    save_state_exists: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void) -> bool,
    system_cheevos_supported: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
}

fn collect_text(callback: TextOut, context: *mut c_void, handle: *mut c_void) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

fn collect_text_arg(
    callback: HandleTextOut,
    context: *mut c_void,
    handle: *mut c_void,
    arg: usize,
) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, arg, (&raw mut out).cast(), append_to_vec);
    }
    out
}

fn handle(pointer: *mut c_void) -> Option<usize> {
    (!pointer.is_null()).then_some(pointer as usize)
}

unsafe extern "C" fn push_node(out: *mut c_void, node: *mut c_void) {
    // SAFETY: `out` is the Vec<usize> of collect_nodes during the call.
    unsafe {
        (*out.cast::<Vec<usize>>()).push(node as usize);
    }
}

struct Callbacks<'a> {
    host: &'a Host,
}

impl VersionHost for Callbacks<'_> {
    type Node = usize;
    type Environment = usize;

    fn grouping_enabled(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.grouping_enabled)(self.host.context) }
    }

    fn source_file(&self, file: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.source_file)(self.host.context, file as *mut c_void) })
    }

    fn system(&self, file: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.system)(self.host.context, file as *mut c_void) })
    }

    fn root_folder(&self, system: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.root_folder)(self.host.context, system as *mut c_void) })
    }

    fn find_parent_game(&self, root: usize, game: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe {
            (self.host.find_parent_game)(
                self.host.context,
                root as *mut c_void,
                game as *mut c_void,
            )
        })
    }

    fn find_child_games(&self, root: usize, game: usize) -> Vec<usize> {
        let mut children = Vec::new();
        // SAFETY: the callback pushes nodes into `children` during the call and does not keep it.
        unsafe {
            (self.host.find_child_games)(
                self.host.context,
                root as *mut c_void,
                game as *mut c_void,
                (&raw mut children).cast(),
                push_node,
            );
        }
        children
    }

    fn file_type(&self, file: usize) -> u8 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.file_type)(self.host.context, file as *mut c_void) }
    }

    fn file_path(&self, file: usize) -> Vec<u8> {
        collect_text(self.host.file_path, self.host.context, file as *mut c_void)
    }

    fn display_name(&self, file: usize) -> Vec<u8> {
        collect_text(
            self.host.display_name,
            self.host.context,
            file as *mut c_void,
        )
    }

    fn metadata(&self, file: usize, id: Id) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        unsafe {
            (self.host.metadata)(
                self.host.context,
                file as *mut c_void,
                id as u8,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn set_metadata(&self, file: usize, id: Id, value: &[u8]) {
        // SAFETY: the value is valid during the call and the callback does not keep it
        unsafe {
            (self.host.set_metadata)(
                self.host.context,
                file as *mut c_void,
                id as u8,
                value.into(),
            );
        }
    }

    fn has_platform_arcade(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_platform_arcade)(self.host.context, system as *mut c_void) }
    }

    fn has_platform_neogeo(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_platform_neogeo)(self.host.context, system as *mut c_void) }
    }

    fn mame_clone_of(&self, stem: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        unsafe {
            (self.host.mame_clone_of)(
                self.host.context,
                stem.into(),
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn environment(&self, file: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.environment)(self.host.context, file as *mut c_void) })
    }

    fn system_environment(&self, system: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.system_environment)(self.host.context, system as *mut c_void) })
    }

    fn env_start_path(&self, env: usize) -> Vec<u8> {
        collect_text(
            self.host.env_start_path,
            self.host.context,
            env as *mut c_void,
        )
    }

    fn env_extension_count(&self, env: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.env_extension_count)(self.host.context, env as *mut c_void) }
    }

    fn env_extension_at(&self, env: usize, index: usize) -> Vec<u8> {
        collect_text_arg(
            self.host.env_extension_at,
            self.host.context,
            env as *mut c_void,
            index,
        )
    }

    fn bool_setting(&self, system: usize, name: &[u8]) -> bool {
        // SAFETY: the name is valid during the call and the callback does not keep it
        unsafe { (self.host.bool_setting)(self.host.context, system as *mut c_void, name.into()) }
    }

    fn detect_language_and_region(&self, file: usize, overwrite: bool) {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe {
            (self.host.detect_language_and_region)(
                self.host.context,
                file as *mut c_void,
                overwrite,
            );
        }
    }

    fn locale(&self) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        unsafe {
            (self.host.locale)(self.host.context, (&raw mut out).cast(), append_to_vec);
        }
        out
    }

    fn save_state_enabled(&self, file: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.save_state_enabled)(self.host.context, file as *mut c_void) }
    }

    fn save_state_exists(&self, file: usize, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe {
            (self.host.save_state_exists)(
                self.host.context,
                file as *mut c_void,
                system as *mut c_void,
            )
        }
    }

    fn system_cheevos_supported(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.system_cheevos_supported)(self.host.context, system as *mut c_void) }
    }

    fn node_number(&self, node: usize) -> usize {
        node
    }
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_file_parent_game(host: &Host, file: *mut c_void) -> *mut c_void {
    let Some(file) = handle(file) else {
        return std::ptr::null_mut();
    };
    let callbacks = Callbacks { host };
    game_version_rules::parent_game(&callbacks, file)
        .map_or(std::ptr::null_mut(), |node| node as *mut c_void)
}

/// # Safety
/// The host is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_child_games(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    add: NodeAdd,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    for child in game_version_rules::child_games(&callbacks, file) {
        // SAFETY: guaranteed by the caller; `add` copies the handle during the call
        unsafe { add(out, child as *mut c_void) };
    }
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_file_media_parent(host: &Host, file: *mut c_void) -> *mut c_void {
    let Some(file) = handle(file) else {
        return std::ptr::null_mut();
    };
    let callbacks = Callbacks { host };
    game_version_rules::media_parent(&callbacks, file)
        .map_or(std::ptr::null_mut(), |node| node as *mut c_void)
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_file_version_group_parent(
    host: &Host,
    file: *mut c_void,
) -> *mut c_void {
    let Some(file) = handle(file) else {
        return std::ptr::null_mut();
    };
    let callbacks = Callbacks { host };
    game_version_rules::version_group_parent(&callbacks, file) as *mut c_void
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_file_has_versions(host: &Host, file: *mut c_void) -> bool {
    let Some(file) = handle(file) else {
        return false;
    };
    let callbacks = Callbacks { host };
    game_version_rules::has_versions(&callbacks, file)
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_file_default_version(host: &Host, file: *mut c_void) -> *mut c_void {
    let Some(file) = handle(file) else {
        return std::ptr::null_mut();
    };
    let callbacks = Callbacks { host };
    game_version_rules::default_version(&callbacks, file) as *mut c_void
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_file_set_default_version(
    host: &Host,
    file: *mut c_void,
    version: *mut c_void,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    game_version_rules::set_default_version(&callbacks, file, handle(version));
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_file_ask_version_at_launch(host: &Host, file: *mut c_void) -> bool {
    let Some(file) = handle(file) else {
        return false;
    };
    let callbacks = Callbacks { host };
    game_version_rules::ask_version_at_launch(&callbacks, file)
}

/// # Safety
/// The host is valid, the list is valid, and `places` has room for `count` numbers.
#[no_mangle]
pub unsafe extern "C" fn es_file_versions_parents(
    host: &Host,
    games: *const *const c_void,
    count: usize,
    places: *mut i64,
) {
    if count > 0 && (games.is_null() || places.is_null()) {
        return;
    }
    let games: Vec<usize> = if count == 0 {
        Vec::new()
    } else {
        // SAFETY: guaranteed by the caller, and count > 0
        unsafe { std::slice::from_raw_parts(games, count) }
            .iter()
            .map(|game| *game as usize)
            .collect()
    };
    let callbacks = Callbacks { host };
    let found = game_version_rules::versions_parents(&callbacks, &games);
    for (at, place) in found.iter().enumerate() {
        let value = place
            .and_then(|place| i64::try_from(place).ok())
            .unwrap_or(-1);
        // SAFETY: guaranteed by the caller, places has room for count numbers, and at < count
        unsafe { places.add(at).write(value) };
    }
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_game_version_is_entry_of(
    host: &Host,
    cursor: *mut c_void,
    game: *mut c_void,
) -> bool {
    let (Some(cursor), Some(game)) = (handle(cursor), handle(game)) else {
        return false;
    };
    let callbacks = Callbacks { host };
    game_version_rules::is_entry_of(&callbacks, cursor, game)
}

/// # Safety
/// The host is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_versions_of(
    host: &Host,
    game: *mut c_void,
    out: *mut c_void,
    add: NodeAdd,
) {
    let Some(game) = handle(game) else {
        return;
    };
    let callbacks = Callbacks { host };
    for version in game_version_rules::versions_of(&callbacks, game) {
        // SAFETY: guaranteed by the caller; `add` copies the handle during the call
        unsafe { add(out, version as *mut c_void) };
    }
}

/// # Safety
/// The host is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_version_parent_extensions(
    host: &Host,
    game: *mut c_void,
    out: *mut c_void,
    add: TextAdd,
) {
    let callbacks = Callbacks { host };
    for extension in game_version_rules::parent_extensions(&callbacks, handle(game)) {
        // SAFETY: guaranteed by the caller; `add` copies the text during the call
        unsafe { add(out, extension.as_slice().into()) };
    }
}

/// # Safety
/// The host is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_version_label(
    host: &Host,
    version: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let Some(version) = handle(version) else {
        return;
    };
    let callbacks = Callbacks { host };
    let label = game_version_rules::label(&callbacks, version);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&label) }
}

/// # Safety
/// The host is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_version_badges(
    host: &Host,
    version: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let Some(version) = handle(version) else {
        return;
    };
    let callbacks = Callbacks { host };
    let badges = game_version_rules::badges(&callbacks, version);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&badges) }
}

/// # Safety
/// The host is valid, the list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_hidden_versions(
    host: &Host,
    items: *const *const c_void,
    count: usize,
    is_collection: bool,
    out: *mut c_void,
    add: NodeAdd,
) {
    if count > 0 && items.is_null() {
        return;
    }
    let items: Vec<usize> = if count == 0 {
        Vec::new()
    } else {
        // SAFETY: guaranteed by the caller, and count > 0
        unsafe { std::slice::from_raw_parts(items, count) }
            .iter()
            .map(|item| *item as usize)
            .collect()
    };
    let callbacks = Callbacks { host };
    for hidden in game_version_rules::hidden_versions(&callbacks, &items, is_collection) {
        // SAFETY: guaranteed by the caller; `add` copies the handle during the call
        unsafe { add(out, hidden as *mut c_void) };
    }
}
