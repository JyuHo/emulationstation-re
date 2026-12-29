//! Where ES keeps its files.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::os::OsStrExt;
use es_utils::paths::{Field, Globals, Host, List, Mirror, PathsState, UserFolders};
use std::ffi::{c_void, OsStr};
use std::path::Path;
use std::sync::{Mutex, MutexGuard, PoisonError};

/// `EsPathsHost` of `es_rust_paths.h`.
#[repr(C)]
pub struct PathsHost {
    context: *mut c_void,
    home: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    files_folder: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    user_folders: unsafe extern "C" fn(*mut c_void, Text, bool, *mut c_void, Append),
    runtime_folder: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    config_folders: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    data_folders: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    video_filter_folders: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    cwd: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    is_directory: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    is_regular_file: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    create_directory: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    list_folder: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    copy_file: unsafe extern "C" fn(*mut c_void, Text, Text) -> bool,
    set_mode: unsafe extern "C" fn(*mut c_void, Text, u32),
    read_lines: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    read_text: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    entry_exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    entry_is_directory: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    rename: unsafe extern "C" fn(*mut c_void, Text, Text) -> bool,
    create_folder_all: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    write_stderr: unsafe extern "C" fn(*mut c_void, Text),
    windows_paths: bool,
}

unsafe extern "C" fn append_item(out: *mut c_void, data: *const u8, length: usize) {
    // SAFETY: `out` is a `Vec<Vec<u8>>`, and `data` points to `length` bytes that are copied now
    unsafe {
        (*out.cast::<Vec<Vec<u8>>>()).push(crate::bytes(data, length).to_vec());
    }
}

fn one(items: &[Vec<u8>], place: usize) -> Vec<u8> {
    items.get(place).cloned().unwrap_or_default()
}

struct Adapter<'a> {
    host: &'a PathsHost,
}

impl Host for Adapter<'_> {
    fn home(&self) -> Vec<u8> {
        let host = self.host;
        let mut text = Vec::new();
        // SAFETY: the callback accepts the context, out and append; append copies the bytes
        unsafe { (host.home)(host.context, (&raw mut text).cast(), append_to_vec) };
        text
    }

    fn files_folder(&self, program_folder: &[u8]) -> Vec<u8> {
        let host = self.host;
        let mut text = Vec::new();
        // SAFETY: the folder is valid during the call, and append copies the answer
        unsafe {
            (host.files_folder)(
                host.context,
                program_folder.into(),
                (&raw mut text).cast(),
                append_to_vec,
            )
        };
        text
    }

    fn user_folders(&self, home: &[u8], is_home_chosen: bool) -> UserFolders {
        let host = self.host;
        let mut items: Vec<Vec<u8>> = Vec::new();
        // SAFETY: the home text is valid during the call, and append_item copies the eight folders
        unsafe {
            (host.user_folders)(
                host.context,
                home.into(),
                is_home_chosen,
                (&raw mut items).cast(),
                append_item,
            )
        };
        UserFolders {
            config: one(&items, 0),
            data: one(&items, 1),
            cache: one(&items, 2),
            state: one(&items, 3),
            media: one(&items, 4),
            emulators: one(&items, 5),
            cores: one(&items, 6),
            games: one(&items, 7),
        }
    }

    fn runtime_folder(&self, state: &[u8]) -> Vec<u8> {
        let host = self.host;
        let mut text = Vec::new();
        // SAFETY: the state text is valid during the call, and append copies the answer
        unsafe {
            (host.runtime_folder)(
                host.context,
                state.into(),
                (&raw mut text).cast(),
                append_to_vec,
            )
        };
        text
    }

    fn config_folders(&self) -> Vec<Vec<u8>> {
        let host = self.host;
        let mut items = Vec::new();
        // SAFETY: the callback accepts the context, out and append; append_item copies each folder
        unsafe { (host.config_folders)(host.context, (&raw mut items).cast(), append_item) };
        items
    }

    fn data_folders(&self) -> Vec<Vec<u8>> {
        let host = self.host;
        let mut items = Vec::new();
        // SAFETY: the callback accepts the context, out and append; append_item copies each folder
        unsafe { (host.data_folders)(host.context, (&raw mut items).cast(), append_item) };
        items
    }

    fn video_filter_folders(&self) -> Vec<Vec<u8>> {
        let host = self.host;
        let mut items = Vec::new();
        // SAFETY: the callback accepts the context, out and append; append_item copies each folder
        unsafe { (host.video_filter_folders)(host.context, (&raw mut items).cast(), append_item) };
        items
    }

    fn cwd(&self) -> Vec<u8> {
        let host = self.host;
        let mut text = Vec::new();
        // SAFETY: the callback accepts the context, out and append; append copies the bytes
        unsafe { (host.cwd)(host.context, (&raw mut text).cast(), append_to_vec) };
        text
    }

    fn windows(&self) -> bool {
        self.host.windows_paths
    }

    fn exists(&self, path: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.exists)(host.context, path.into()) }
    }

    fn is_directory(&self, path: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.is_directory)(host.context, path.into()) }
    }

    fn is_regular_file(&self, path: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.is_regular_file)(host.context, path.into()) }
    }

    fn create_directory(&self, path: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.create_directory)(host.context, path.into()) }
    }

    fn list_folder(&self, path: &[u8]) -> Vec<Vec<u8>> {
        let host = self.host;
        let mut items = Vec::new();
        // SAFETY: the path is valid during the call, and append_item copies each entry
        unsafe {
            (host.list_folder)(
                host.context,
                path.into(),
                (&raw mut items).cast(),
                append_item,
            )
        };
        items
    }

    fn copy_file(&self, from: &[u8], to: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: both paths are valid during the call
        unsafe { (host.copy_file)(host.context, from.into(), to.into()) }
    }

    fn set_mode(&self, path: &[u8], mode: u32) {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.set_mode)(host.context, path.into(), mode) };
    }

    fn read_lines(&self, path: &[u8]) -> Vec<Vec<u8>> {
        let host = self.host;
        let mut items = Vec::new();
        // SAFETY: the path is valid during the call, and append_item copies each line
        unsafe {
            (host.read_lines)(
                host.context,
                path.into(),
                (&raw mut items).cast(),
                append_item,
            )
        };
        items
    }

    fn read_text(&self, path: &[u8]) -> Vec<u8> {
        let host = self.host;
        let mut text = Vec::new();
        // SAFETY: the path is valid during the call, and append copies the bytes
        unsafe {
            (host.read_text)(
                host.context,
                path.into(),
                (&raw mut text).cast(),
                append_to_vec,
            )
        };
        text
    }

    fn entry_exists(&self, path: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.entry_exists)(host.context, path.into()) }
    }

    fn entry_is_directory(&self, path: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.entry_is_directory)(host.context, path.into()) }
    }

    fn rename(&self, from: &[u8], to: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: both paths are valid during the call
        unsafe { (host.rename)(host.context, from.into(), to.into()) }
    }

    fn create_folder_all(&self, path: &[u8]) -> bool {
        let host = self.host;
        // SAFETY: the path is valid during the call
        unsafe { (host.create_folder_all)(host.context, path.into()) }
    }

    fn stderr(&self, text: &[u8]) {
        let host = self.host;
        // SAFETY: the text is valid during the call
        unsafe { (host.write_stderr)(host.context, text.into()) };
    }
}

/// `EsPathsMirror` of `es_rust_paths.h`.
#[repr(C)]
pub struct PathsMirror {
    chosen_roms_path: Text,
    root_path: Text,
    system_conf_file_path: Text,
    log_path: Text,
    screen_shots_path: Text,
    save_states_path: Text,
    music_path: Text,
    user_music_path: Text,
    themes_path: Text,
    user_themes_path: Text,
    keyboard_mappings_path: Text,
    user_keyboard_mappings_path: Text,
    decorations_path: Text,
    user_decorations_path: Text,
    shaders_path: Text,
    user_shaders_path: Text,
    video_filters_path: Text,
    user_video_filters_path: Text,
    retroachievement_sounds: Text,
    user_retroachievement_sounds: Text,
    emulation_station_path: Text,
    time_zones_path: Text,
    kodi_path: Text,
    bios_path: Text,
    version_info_path: Text,
    user_manual_path: Text,
    absent_folders: Texts,
}

/// The paths of ES, that its threads share.
pub struct EsPaths {
    inner: Mutex<Inner>,
}

#[derive(Default)]
struct Inner {
    globals: Globals,
    state: Option<PathsState>,
}

fn lock(paths: &EsPaths) -> MutexGuard<'_, Inner> {
    paths.inner.lock().unwrap_or_else(PoisonError::into_inner)
}

#[no_mangle]
pub extern "C" fn es_paths_new() -> Box<EsPaths> {
    Box::new(EsPaths {
        inner: Mutex::new(Inner::default()),
    })
}

#[no_mangle]
pub extern "C" fn es_paths_free(paths: Option<Box<EsPaths>>) {
    drop(paths);
}

/// # Safety
/// The host functions accept its context, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_set_home(
    paths: &EsPaths,
    host: &PathsHost,
    path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let adapter = Adapter { host };
    let mut inner = lock(paths);
    let stored = inner.globals.set_home(&adapter, path);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&stored) };
}

/// # Safety
/// The host functions accept its context, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_get_home(
    paths: &EsPaths,
    host: &PathsHost,
    out: *mut c_void,
    append: Append,
) {
    let adapter = Adapter { host };
    let mut inner = lock(paths);
    let home = inner.globals.get_home(&adapter);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&home) };
}

/// # Safety
/// The host functions accept its context, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_set_exe(
    paths: &EsPaths,
    host: &PathsHost,
    path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let adapter = Adapter { host };
    let mut inner = lock(paths);
    let stored = inner.globals.set_exe(&adapter, path);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&stored) };
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_get_exe(paths: &EsPaths, out: *mut c_void, append: Append) {
    let inner = lock(paths);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(inner.globals.exe()) };
}

/// # Safety
/// The host functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_paths_initialize(paths: &EsPaths, host: &PathsHost) {
    let adapter = Adapter { host };
    let mut inner = lock(paths);
    let state = PathsState::initialize(&adapter, &mut inner.globals);
    inner.state = Some(state);
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_field(
    paths: &EsPaths,
    field: u8,
    out: *mut c_void,
    append: Append,
) {
    let inner = lock(paths);
    let Some(state) = inner.state.as_ref() else {
        return;
    };
    let Some(field) = Field::from_number(field) else {
        return;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(state.field(field)) };
}

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_list(paths: &EsPaths, list: u8, out: *mut c_void, add: Append) {
    let inner = lock(paths);
    let Some(state) = inner.state.as_ref() else {
        return;
    };
    let Some(list) = List::from_number(list) else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let mut give = unsafe { sink(out, add) };
    for item in state.list(list) {
        give(item);
    }
}

/// # Safety
/// All the texts of the mirror are valid during the call.
unsafe fn mirror_of(mirror: &PathsMirror) -> Mirror {
    // SAFETY: guaranteed by the caller of `mirror_of`
    unsafe {
        Mirror {
            chosen_roms_path: mirror.chosen_roms_path.get().to_vec(),
            root_path: mirror.root_path.get().to_vec(),
            system_conf_file_path: mirror.system_conf_file_path.get().to_vec(),
            log_path: mirror.log_path.get().to_vec(),
            screen_shots_path: mirror.screen_shots_path.get().to_vec(),
            save_states_path: mirror.save_states_path.get().to_vec(),
            music_path: mirror.music_path.get().to_vec(),
            user_music_path: mirror.user_music_path.get().to_vec(),
            themes_path: mirror.themes_path.get().to_vec(),
            user_themes_path: mirror.user_themes_path.get().to_vec(),
            keyboard_mappings_path: mirror.keyboard_mappings_path.get().to_vec(),
            user_keyboard_mappings_path: mirror.user_keyboard_mappings_path.get().to_vec(),
            decorations_path: mirror.decorations_path.get().to_vec(),
            user_decorations_path: mirror.user_decorations_path.get().to_vec(),
            shaders_path: mirror.shaders_path.get().to_vec(),
            user_shaders_path: mirror.user_shaders_path.get().to_vec(),
            video_filters_path: mirror.video_filters_path.get().to_vec(),
            user_video_filters_path: mirror.user_video_filters_path.get().to_vec(),
            retroachievement_sounds: mirror.retroachievement_sounds.get().to_vec(),
            user_retroachievement_sounds: mirror.user_retroachievement_sounds.get().to_vec(),
            emulation_station_path: mirror.emulation_station_path.get().to_vec(),
            time_zones_path: mirror.time_zones_path.get().to_vec(),
            kodi_path: mirror.kodi_path.get().to_vec(),
            bios_path: mirror.bios_path.get().to_vec(),
            version_info_path: mirror.version_info_path.get().to_vec(),
            user_manual_path: mirror.user_manual_path.get().to_vec(),
            absent_folders: mirror
                .absent_folders
                .get()
                .into_iter()
                .map(<[u8]>::to_vec)
                .collect(),
        }
    }
}

/// # Safety
/// The texts of the mirror are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_paths_sync(paths: &EsPaths, mirror: &PathsMirror) {
    // SAFETY: guaranteed by the caller
    let mirror = unsafe { mirror_of(mirror) };
    let mut inner = lock(paths);
    if let Some(state) = inner.state.as_mut() {
        state.apply_mirror(mirror);
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_paths_is_absent(paths: &EsPaths, path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let inner = lock(paths);
    inner
        .state
        .as_ref()
        .is_some_and(|state| state.is_absent(path))
}

/// # Safety
/// The host functions accept its context, the text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_find_system_file(
    paths: &EsPaths,
    host: &PathsHost,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let file = unsafe { file.get() };
    let adapter = Adapter { host };
    let inner = lock(paths);
    let Some(state) = inner.state.as_ref() else {
        return;
    };
    let found = state.find_system_file(&adapter, file);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&found) };
}

/// # Safety
/// The host functions accept its context, the text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_find_emulationstation_file(
    paths: &EsPaths,
    host: &PathsHost,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let file = unsafe { file.get() };
    let adapter = Adapter { host };
    let inner = lock(paths);
    let Some(state) = inner.state.as_ref() else {
        return;
    };
    let found = state.find_emulation_station_file(&adapter, file);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&found) };
}

/// # Safety
/// The host functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_paths_create_user_directories(
    paths: &EsPaths,
    host: &PathsHost,
) -> bool {
    let adapter = Adapter { host };
    let inner = lock(paths);
    inner
        .state
        .as_ref()
        .is_some_and(|state| state.create_user_directories(&adapter))
}

/// # Safety
/// The host functions accept its context, and the folder text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_paths_install_default_games(
    paths: &EsPaths,
    host: &PathsHost,
    roms_folder: Text,
) {
    // SAFETY: guaranteed by the caller
    let roms_folder = unsafe { roms_folder.get() };
    let adapter = Adapter { host };
    let inner = lock(paths);
    if let Some(state) = inner.state.as_ref() {
        state.install_default_games(&adapter, roms_folder);
    }
}

/// # Safety
/// The host functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_paths_load_custom_configuration(
    paths: &EsPaths,
    host: &PathsHost,
    overrides_only: bool,
) {
    let adapter = Adapter { host };
    let mut inner = lock(paths);
    let Inner { globals, state } = &mut *inner;
    if let Some(state) = state.as_mut() {
        state.load_custom_configuration(&adapter, globals, overrides_only);
    }
}

fn path_of(path: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(path))
}

/// Whether there is something at this path, without following a link.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_paths_entry_exists(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    std::fs::symlink_metadata(path_of(unsafe { path.get() })).is_ok()
}

/// Whether this path itself is a folder, without following a link.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_paths_entry_is_directory(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    std::fs::symlink_metadata(path_of(unsafe { path.get() })).is_ok_and(|info| info.is_dir())
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_paths_rename(from: Text, to: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (from, to) = unsafe { (from.get(), to.get()) };
    std::fs::rename(path_of(from), path_of(to)).is_ok()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_paths_create_folder_all(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    std::fs::create_dir_all(path_of(unsafe { path.get() })).is_ok()
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_paths_read_text(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let text = es_utils::files::read_text(path_of(path));
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) };
}
