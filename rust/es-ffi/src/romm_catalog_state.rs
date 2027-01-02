//! The games of a `RomM` server in the lists of ES, and their medias.

use crate::list::List;
use crate::romm_server::RommHost;
use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::romm_catalog_inject::{self as inject, Games};
use es_utils::romm_catalog_state as state;
use es_utils::romm_library_medias::cache_use;
use es_utils::romm_media_worker::{self as worker, ApplyTarget};
use es_utils::{romm_demand as demand, romm_page};
use std::ffi::c_void;

/// A system of `es_systems.cfg`
#[repr(C)]
pub struct CatalogSystem {
    name: Text,
    full_name: Text,
    path: Text,
    /// Separated by spaces
    extensions: Text,
}

/// Before ES makes its systems: reads what is kept of the library of the server.
///
/// # Safety
/// The list and its texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_prepare(host: &RommHost, systems: List<CatalogSystem>) {
    // SAFETY: guaranteed by the caller
    let systems = unsafe { systems.get() }.iter().map(|system| unsafe {
        state::System {
            name: system.name.get(),
            full_name: system.full_name.get(),
            path: system.path.get(),
            extensions: system.extensions.get(),
        }
    });
    state::prepare(host, &systems.collect::<Vec<_>>());
}

/// Whether there are games of a server.
#[no_mangle]
pub extern "C" fn es_romm_catalog_active() -> bool {
    state::is_active()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_has_games(system: Text) -> bool {
    // SAFETY: guaranteed by the caller
    state::has_games_for(unsafe { system.get() })
}

/// The name that is shown, even if ES does not show the system.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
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

/// The number of a game on the server, or 0.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_rom_id(path: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    state::get_rom_id(unsafe { path.get() })
}

/// The bytes of a game that is not on this device, or 0.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_remote_size(path: Text) -> i64 {
    // SAFETY: guaranteed by the caller
    state::get_remote_game(unsafe { path.get() }).map_or(0, |game| game.size)
}

/// For the tests: all that ES knows of a game, or nothing. `is_remote`: only if it is not on this device.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_describe(
    path: Text,
    is_remote: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (path, mut out) = unsafe { (path.get(), sink(out, append)) };
    let game = if is_remote {
        state::get_remote_game(path)
    } else {
        state::get_known_game(path)
    };
    if let Some(game) = game {
        out(&game.describe());
    }
}

/// The games of a system of ES. It gives `context` to each function.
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

impl Games for InjectAdapter<'_> {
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
                append_to_vec,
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

/// Adds the games of the server to a system of ES. `after_gamelist`: its `gamelist.xml` was read, and it is the only
/// source of its games.
///
/// # Safety
/// The texts are valid, and the functions of `games` accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_romm_catalog_inject(
    host: &RommHost,
    system: Text,
    start_path: Text,
    after_gamelist: bool,
    games: &InjectHost,
) {
    // SAFETY: guaranteed by the caller
    let (system, start_path) = unsafe { (system.get(), start_path.get()) };
    let games = InjectAdapter { host: games };
    inject::inject(host, system, start_path, after_gamelist, &games);
}

/// A list stopped on a game: downloads its missing medias in another thread. `when` is in seconds since 1970.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_demand_show(
    host: &'static RommHost,
    path: Text,
    is_remote: bool,
    when: i64,
) {
    // SAFETY: guaranteed by the caller
    demand::show(host, unsafe { path.get() }, is_remote, when);
}

/// Waits for the thread.
#[no_mangle]
pub extern "C" fn es_romm_demand_stop() {
    demand::stop();
}

/// What a downloaded media fills in its game: nothing, its image, or the field of the media. `image` is the media that
/// the lists show, or negative.
#[no_mangle]
pub extern "C" fn es_romm_media_apply_target(
    kind: i32,
    image: i32,
    is_image_only: bool,
    has_image: bool,
) -> ApplyTarget {
    worker::apply_target(kind, image, is_image_only, has_image)
}

/// The room that the medias take, and the most that they can take.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_cache_text(host: &RommHost, out: *mut c_void, append: Append) {
    let (used, limit) = cache_use(host);
    let text = romm_page::cache_use(used, (limit != u64::MAX).then_some(limit));
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(text.as_bytes()) };
}
