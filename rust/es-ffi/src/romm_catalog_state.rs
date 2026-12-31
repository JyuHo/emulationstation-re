//! The state of the library of a `RomM` server, as ES keeps it in memory.

use crate::romm_catalog::{CatalogMedia, CatalogPart};
use crate::text::{sink, Append, Text, Texts};
use es_utils::romm_catalog_state::{self as state, RemoteGame};
use es_utils::romm_medias;
use std::ffi::c_void;

#[repr(C)]
pub struct RommRemoteGame {
    rom_id: i32,
    file_id: i32,
    size: i64,
    file_name: Text,
    kind: Text,
    folder_name: Text,
    parts: *const CatalogPart,
    parts_count: usize,
    discs: Texts,
    medias: *const CatalogMedia,
    medias_count: usize,
}

fn remote_game(game: &RommRemoteGame) -> RemoteGame {
    // SAFETY: guaranteed by the caller
    let parts = if game.parts_count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(game.parts, game.parts_count) }
    };
    // SAFETY: guaranteed by the caller
    let medias = if game.medias_count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(game.medias, game.medias_count) }
    };
    // SAFETY: guaranteed by the caller
    let discs = unsafe { game.discs.get() };
    let mut media_url = std::array::from_fn(|_| Vec::new());
    let mut media_file = std::array::from_fn(|_| Vec::new());
    for (index, media) in medias.iter().take(romm_medias::COUNT).enumerate() {
        // SAFETY: guaranteed by the caller
        media_url[index] = unsafe { media.url.get() }.to_vec();
        // SAFETY: guaranteed by the caller
        media_file[index] = unsafe { media.file.get() }.to_vec();
    }
    RemoteGame {
        rom_id: game.rom_id,
        file_id: game.file_id,
        size: game.size,
        // SAFETY: guaranteed by the caller
        file_name: unsafe { game.file_name.get() }.to_vec(),
        media_url,
        media_file,
        // SAFETY: guaranteed by the caller
        kind: unsafe { game.kind.get() }.to_vec(),
        // SAFETY: guaranteed by the caller
        folder_name: unsafe { game.folder_name.get() }.to_vec(),
        parts: parts
            .iter()
            .map(|part| es_utils::romm_catalog::Part {
                id: part.id,
                // SAFETY: guaranteed by the caller
                path: unsafe { part.path.get() }.to_vec(),
                size: part.size,
                rom_id: part.rom_id,
            })
            .collect(),
        discs: discs.iter().map(|disc| disc.to_vec()).collect(),
    }
}

/// Gives a game to C++ for the time of the call.
fn give_game(game: &RemoteGame, give: impl FnOnce(&RommRemoteGame)) {
    let parts: Vec<CatalogPart> = game
        .parts
        .iter()
        .map(|part| CatalogPart {
            id: part.id,
            path: part.path.as_slice().into(),
            size: part.size,
            rom_id: part.rom_id,
        })
        .collect();
    let medias: Vec<CatalogMedia> = (0..romm_medias::COUNT)
        .map(|index| CatalogMedia {
            url: game.media_url[index].as_slice().into(),
            file: game.media_file[index].as_slice().into(),
            size: 0,
        })
        .collect();
    let discs: Vec<Text> = game
        .discs
        .iter()
        .map(|disc| disc.as_slice().into())
        .collect();
    give(&RommRemoteGame {
        rom_id: game.rom_id,
        file_id: game.file_id,
        size: game.size,
        file_name: game.file_name.as_slice().into(),
        kind: game.kind.as_slice().into(),
        folder_name: game.folder_name.as_slice().into(),
        parts: parts.as_ptr(),
        parts_count: parts.len(),
        discs: discs.as_slice().into(),
        medias: medias.as_ptr(),
        medias_count: medias.len(),
    });
}

/// Starts a new index of the systems of `es_systems`.
#[no_mangle]
pub extern "C" fn es_romm_catalog_begin() {
    state::begin();
}

/// Adds a system of `es_systems`. The path is already normalized like `SystemData` does.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_add_system(
    name: Text,
    full_name: Text,
    system_path: Text,
    extensions: Text,
) {
    // SAFETY: guaranteed by the caller
    let (name, full_name, system_path, extensions) = unsafe {
        (
            name.get(),
            full_name.get(),
            system_path.get(),
            extensions.get(),
        )
    };
    state::add_system(name, full_name, system_path, extensions);
}

/// Reads the library and the cache of the medias. Returns whether the catalog is active.
///
/// # Safety
/// The texts are valid; `media_dirs` has one entry per media.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_prepare_library(
    usable: bool,
    base_url: Text,
    library_dir: Text,
    collections_snapshot: Text,
    media_dirs: Texts,
    hidden_systems: Texts,
    image: i32,
    sync_favorites: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (base_url, library_dir, snapshot) = unsafe {
        (
            base_url.get(),
            library_dir.get(),
            collections_snapshot.get(),
        )
    };
    // SAFETY: guaranteed by the caller
    let (media_dirs, hidden) = unsafe { (media_dirs.get(), hidden_systems.get()) };
    state::prepare_library(&state::Library {
        usable,
        base_url,
        library_dir,
        collections_snapshot: snapshot,
        media_dirs: &media_dirs,
        hidden_systems: &hidden,
        image,
        sync_favorites,
    })
}

#[no_mangle]
pub extern "C" fn es_romm_catalog_active() -> bool {
    state::is_active()
}

#[no_mangle]
pub extern "C" fn es_romm_catalog_system_count() -> usize {
    state::systems_with_games().len()
}

/// The number of files cached for a media.
#[no_mangle]
pub extern "C" fn es_romm_catalog_cached_count(media: usize) -> usize {
    state::cached_count(media)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_has_games(system: Text) -> bool {
    // SAFETY: guaranteed by the caller
    state::has_games_for(unsafe { system.get() })
}

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_defined_systems(
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, system: Text),
) {
    for system in state::defined_systems() {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, system.as_slice().into()) }
    }
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_system_full_name(
    system: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system, mut out) = unsafe { (system.get(), sink(out, append)) };
    out(&state::system_full_name(system));
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_system_path(
    system: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system, mut out) = unsafe { (system.get(), sink(out, append)) };
    out(&state::system_path(system));
}

/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_system_extensions(
    system: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, extension: Text),
) {
    // SAFETY: guaranteed by the caller
    let system = unsafe { system.get() };
    for extension in state::system_extensions(system) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, extension.as_slice().into()) }
    }
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_base_url(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&state::base_url()) }
}

/// # Safety
/// The text is valid and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_get_remote(
    path: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, game: &RommRemoteGame),
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(game) = state::get_remote_game(unsafe { path.get() }) else {
        return false;
    };
    give_game(&game, |given| {
        // SAFETY: guaranteed by the caller; `set` copies the texts
        unsafe { set(out, given) }
    });
    true
}

/// # Safety
/// The text is valid and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_get_known(
    path: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, game: &RommRemoteGame),
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(game) = state::get_known_game(unsafe { path.get() }) else {
        return false;
    };
    give_game(&game, |given| {
        // SAFETY: guaranteed by the caller; `set` copies the texts
        unsafe { set(out, given) }
    });
    true
}

/// # Safety
/// The path is valid and the game's texts and lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_register_remote(path: Text, game: &RommRemoteGame) {
    // SAFETY: guaranteed by the caller
    state::register_remote(unsafe { path.get() }, remote_game(game));
}

/// # Safety
/// The path is valid and the game's texts and lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_set_known(path: Text, game: &RommRemoteGame, rom_id: i32) {
    // SAFETY: guaranteed by the caller
    state::set_known(unsafe { path.get() }, remote_game(game), rom_id);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_rom_id(path: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    state::get_rom_id(unsafe { path.get() })
}

#[no_mangle]
pub extern "C" fn es_romm_catalog_image_media() -> i32 {
    state::image_media()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_media_dir(media: usize, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&state::media_dir(media)) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_is_cached(media: usize, file: Text) -> bool {
    // SAFETY: guaranteed by the caller
    state::is_cached(media, unsafe { file.get() })
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_is_favorite(system: Text, file: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (system, file) = unsafe { (system.get(), file.get()) };
    state::is_favorite(system, file)
}

/// The games of ES, that the injection of a system changes through these callbacks.
#[repr(C)]
pub struct InjectHost {
    context: *mut c_void,
    existing_kind: unsafe extern "C" fn(context: *mut c_void, path: Text) -> u8,
    game_of: unsafe extern "C" fn(context: *mut c_void, path: Text) -> *mut c_void,
    create_game: unsafe extern "C" fn(context: *mut c_void, path: Text) -> *mut c_void,
    file_exists: unsafe extern "C" fn(context: *mut c_void, path: Text) -> bool,
    set_remote: unsafe extern "C" fn(context: *mut c_void, game: *mut c_void),
    set_metadata:
        unsafe extern "C" fn(context: *mut c_void, game: *mut c_void, field: i32, value: Text),
    get_metadata: unsafe extern "C" fn(
        context: *mut c_void,
        game: *mut c_void,
        field: i32,
        out: *mut c_void,
        append: Append,
    ),
    was_changed: unsafe extern "C" fn(context: *mut c_void, game: *mut c_void) -> bool,
    reset_changed: unsafe extern "C" fn(context: *mut c_void, game: *mut c_void),
    convert_genre: unsafe extern "C" fn(context: *mut c_void, game: *mut c_void),
}

struct InjectAdapter<'a> {
    host: &'a InjectHost,
}

impl InjectAdapter<'_> {
    fn game(&self, game: usize) -> *mut c_void {
        game as *mut c_void
    }
}

impl es_utils::romm_catalog_inject::Host for InjectAdapter<'_> {
    fn existing_kind(&self, path: &[u8]) -> u8 {
        // SAFETY: guaranteed by the caller; the callback copies or reads the path during the call
        unsafe { (self.host.existing_kind)(self.host.context, path.into()) }
    }

    fn game_of(&self, path: &[u8]) -> usize {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.game_of)(self.host.context, path.into()) as usize }
    }

    fn create_game(&self, path: &[u8]) -> usize {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.create_game)(self.host.context, path.into()) as usize }
    }

    fn file_exists(&self, path: &[u8]) -> bool {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.file_exists)(self.host.context, path.into()) }
    }

    fn set_remote(&self, game: usize) {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.set_remote)(self.host.context, self.game(game)) }
    }

    fn set_metadata(&self, game: usize, field: i32, value: &[u8]) {
        // SAFETY: guaranteed by the caller; the callback copies the text
        unsafe { (self.host.set_metadata)(self.host.context, self.game(game), field, value.into()) }
    }

    fn get_metadata(&self, game: usize, field: i32) -> Vec<u8> {
        let mut value = Vec::new();
        // SAFETY: guaranteed by the caller; the callback appends through `append_to_vec`
        unsafe {
            (self.host.get_metadata)(
                self.host.context,
                self.game(game),
                field,
                (&raw mut value).cast(),
                crate::text::append_to_vec,
            )
        };
        value
    }

    fn was_changed(&self, game: usize) -> bool {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.was_changed)(self.host.context, self.game(game)) }
    }

    fn reset_changed(&self, game: usize) {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.reset_changed)(self.host.context, self.game(game)) }
    }

    fn convert_genre(&self, game: usize) {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.convert_genre)(self.host.context, self.game(game)) }
    }
}

#[repr(C)]
pub struct InjectResult {
    parsed: bool,
    added: usize,
}

/// Injects the snapshot records of a system into its game list.
///
/// # Safety
/// The texts are valid and the host callbacks accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_inject(
    system: Text,
    start_path: Text,
    snapshot_file: Text,
    after_gamelist: bool,
    cache_root: Text,
    host: &InjectHost,
    out: &mut InjectResult,
) {
    // SAFETY: guaranteed by the caller
    let (system, start_path, snapshot_file, cache_root) = unsafe {
        (
            system.get(),
            start_path.get(),
            snapshot_file.get(),
            cache_root.get(),
        )
    };
    let result = es_utils::romm_catalog_inject::inject(
        system,
        start_path,
        snapshot_file,
        after_gamelist,
        cache_root,
        &InjectAdapter { host },
    );
    *out = InjectResult {
        parsed: result.parsed,
        added: result.added,
    };
}
