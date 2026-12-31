//! The choices of the view controller.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::view_navigation::{
    self, GameViewer, NetplayProbe, RommSavesProbe, SaveStateProbe, Start, VersionPick, ViewerProbe,
};
use std::ffi::c_void;

/// Gives the system to look for when ES starts.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_view_startup_system(
    setting: Text,
    last: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (setting, last) = unsafe { (setting.get(), last.get()) };
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    append(view_navigation::startup_system(setting, last));
}

/// Whether the requested system can be looked for.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_view_start_candidate(requested: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let requested = unsafe { requested.get() };
    view_navigation::is_requested(requested)
}

/// The system and the view that a start opens.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_view_start(
    requested: Text,
    found: bool,
    is_group_child: bool,
    start_on_game_list: bool,
) -> Start {
    // SAFETY: guaranteed by the caller
    let requested = unsafe { requested.get() };
    view_navigation::start(requested, found, is_group_child, start_on_game_list)
}

#[no_mangle]
pub extern "C" fn es_view_destination_is_bundle(
    is_collection: bool,
    has_bundle: bool,
    system_id: i32,
) -> bool {
    view_navigation::destination_is_bundle(is_collection, has_bundle, system_id)
}

#[no_mangle]
pub extern "C" fn es_view_pick_version(
    version_selected: bool,
    has_versions: bool,
    ask_at_launch: bool,
) -> VersionPick {
    view_navigation::pick_version(version_selected, has_versions, ask_at_launch)
}

/// `EsSaveStateHost` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct SaveStateHost {
    context: *mut c_void,
    is_enabled: unsafe extern "C" fn(*mut c_void) -> bool,
    mode: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    has_saves: unsafe extern "C" fn(*mut c_void) -> bool,
}

struct SaveStateCallbacks<'a> {
    host: &'a SaveStateHost,
}

// SAFETY of the calls: the functions only use the context and the out during the call.
impl SaveStateProbe for SaveStateCallbacks<'_> {
    fn is_enabled(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_enabled)(self.host.context) }
    }

    fn mode(&self) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: the callback appends into `out` during the call
        unsafe {
            (self.host.mode)(
                self.host.context,
                std::ptr::from_mut(&mut out).cast(),
                append_to_vec,
            )
        };
        out
    }

    fn has_saves(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_saves)(self.host.context) }
    }
}

/// Whether the saved states of a game are asked at launch.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_view_ask_save_state_at_launch(
    host: &SaveStateHost,
    force: bool,
) -> bool {
    view_navigation::ask_save_state_at_launch(&SaveStateCallbacks { host }, force)
}

/// `EsViewerHost` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct ViewerHost {
    context: *mut c_void,
    is_video: unsafe extern "C" fn(*mut c_void) -> bool,
    is_document: unsafe extern "C" fn(*mut c_void) -> bool,
    is_audio: unsafe extern "C" fn(*mut c_void) -> bool,
    image_exists: unsafe extern "C" fn(*mut c_void) -> bool,
}

struct ViewerCallbacks<'a> {
    host: &'a ViewerHost,
}

// SAFETY of the calls: the functions only read the context.
impl ViewerProbe for ViewerCallbacks<'_> {
    fn is_video(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_video)(self.host.context) }
    }

    fn is_document(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_document)(self.host.context) }
    }

    fn is_audio(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_audio)(self.host.context) }
    }

    fn image_exists(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.image_exists)(self.host.context) }
    }
}

/// What opens a game of the image viewer system.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_view_game_viewer(host: &ViewerHost) -> GameViewer {
    view_navigation::game_viewer(&ViewerCallbacks { host })
}

/// `EsNetplayHost` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct NetplayHost {
    context: *mut c_void,
    is_locked: unsafe extern "C" fn(*mut c_void) -> bool,
    is_enabled: unsafe extern "C" fn(*mut c_void) -> bool,
    is_connected: unsafe extern "C" fn(*mut c_void) -> bool,
    supports_netplay: unsafe extern "C" fn(*mut c_void) -> bool,
    auto_create_lobby: unsafe extern "C" fn(*mut c_void) -> bool,
}

struct NetplayCallbacks<'a> {
    host: &'a NetplayHost,
}

// SAFETY of the calls: the functions only read the context.
impl NetplayProbe for NetplayCallbacks<'_> {
    fn is_locked(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_locked)(self.host.context) }
    }

    fn is_enabled(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_enabled)(self.host.context) }
    }

    fn is_connected(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_connected)(self.host.context) }
    }

    fn supports_netplay(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.supports_netplay)(self.host.context) }
    }

    fn auto_create_lobby(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.auto_create_lobby)(self.host.context) }
    }
}

/// The NetPlay mode of a launch.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_view_netplay_mode(host: &NetplayHost, mode: i32) -> i32 {
    view_navigation::netplay_mode(&NetplayCallbacks { host }, mode)
}

/// `EsRommSavesHost` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct RommSavesHost {
    context: *mut c_void,
    is_enabled: unsafe extern "C" fn(*mut c_void) -> bool,
    has_save_state: unsafe extern "C" fn(*mut c_void) -> bool,
    is_locked: unsafe extern "C" fn(*mut c_void) -> bool,
    rom_id: unsafe extern "C" fn(*mut c_void) -> i32,
    consume_checked: unsafe extern "C" fn(*mut c_void) -> bool,
}

struct RommSavesCallbacks<'a> {
    host: &'a RommSavesHost,
}

// SAFETY of the calls: the functions only use the context.
impl RommSavesProbe for RommSavesCallbacks<'_> {
    fn is_enabled(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_enabled)(self.host.context) }
    }

    fn has_save_state(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_save_state)(self.host.context) }
    }

    fn is_locked(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_locked)(self.host.context) }
    }

    fn rom_id(&self) -> i32 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.rom_id)(self.host.context) }
    }

    fn consume_checked(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.consume_checked)(self.host.context) }
    }
}

/// Whether the saves of RomM are checked before a launch.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_view_needs_romm_saves_check(host: &RommSavesHost) -> bool {
    view_navigation::needs_romm_saves_check(&RommSavesCallbacks { host })
}

#[no_mangle]
pub extern "C" fn es_view_volume_step(volume: i32, increment: i32) -> i32 {
    view_navigation::volume_step(volume, increment)
}
