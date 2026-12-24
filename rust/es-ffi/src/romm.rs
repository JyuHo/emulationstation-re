//! The synchronization with RomM.

use crate::text::{sink, Append, Text, Texts};
use es_utils::romm;
use es_utils::romm_files::{self, Game, Title};
use es_utils::romm_platforms;
use std::ffi::c_void;

/// Gives the address of a server, complete and without `/` at the end.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_server(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    out(&romm::server(url));
}

/// Gives the path of a picture on the server, or nothing if it is elsewhere.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_resource(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    if let Some(path) = romm::resource(url) {
        out(&path);
    }
}

/// The part of the address that the list of the stored files has.
///
/// # Safety
/// The text is valid. The result is a part of it.
#[no_mangle]
pub unsafe extern "C" fn es_romm_resource_key(url: Text) -> Text {
    // SAFETY: guaranteed by the caller
    romm::resource_key(unsafe { url.get() }).into()
}

/// Gives the extension of a file of the server, or nothing if it has no right one.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_extension(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    if let Some(extension) = romm::media_extension(url) {
        out(&extension);
    }
}

/// Gives a text ready for a request in JSON.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_escape(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (text, out) = unsafe { (text.get(), sink(out, append)) };
    romm::escape(text, out);
}

/// The seconds since 1970 of a date, or -1.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_seconds(date: Text) -> i64 {
    // SAFETY: guaranteed by the caller
    romm::seconds(unsafe { date.get() }).unwrap_or(-1)
}

/// Gives the date of a game, or nothing if it has none.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_release_date(milliseconds: i64, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    if let Some(date) = romm::release_date(milliseconds) {
        out(date.as_bytes());
    }
}

/// Whether a path stays in the folder of its game.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_is_safe(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    romm_files::is_safe(unsafe { path.get() })
}

#[repr(u8)]
pub enum TitleKind {
    Unknown,
    Base,
    Update,
    Addon,
}

/// What a file of the Switch is.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_title(file: Text) -> TitleKind {
    // SAFETY: guaranteed by the caller
    match romm_files::title(unsafe { file.get() }) {
        None => TitleKind::Unknown,
        Some(Title::Base) => TitleKind::Base,
        Some(Title::Update) => TitleKind::Update,
        Some(Title::Addon) => TitleKind::Addon,
    }
}

#[repr(u8)]
pub enum GameKind {
    None,
    Playlist,
    Folder,
    File,
    Sheet,
}

#[repr(C)]
pub struct RommGame {
    kind: GameKind,
    /// The main file, for `File` and `Sheet`.
    file: usize,
    /// What to add to the name of a folder. Always valid.
    extension: Text,
}

/// What a game with several files is. `add` receives the files of its playlist.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_game(
    system: Text,
    name: Text,
    extensions: Texts,
    files: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, file: u32),
) -> RommGame {
    // SAFETY: guaranteed by the caller
    let (system, name) = unsafe { (system.get(), name.get()) };
    // SAFETY: guaranteed by the caller
    let (extensions, files) = unsafe { (extensions.get(), files.get()) };
    let (kind, file, extension) = match romm_files::game(system, name, &extensions, &files) {
        None => (GameKind::None, 0, &b""[..]),
        Some(Game::Folder(extension)) => (GameKind::Folder, 0, extension),
        Some(Game::File(file)) => (GameKind::File, file, &b""[..]),
        Some(Game::Sheet(file)) => (GameKind::Sheet, file, &b""[..]),
        Some(Game::Playlist(discs)) => {
            for disc in discs {
                // SAFETY: guaranteed by the caller
                unsafe { add(out, disc as u32) }
            }
            (GameKind::Playlist, 0, &b""[..])
        }
    };
    RommGame {
        kind,
        file,
        extension: extension.into(),
    }
}

/// Gives the system of a platform among `systems`, or nothing. `binding` is the platform that the server gives to the
/// folder, or an empty text.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_system(
    platform: Text,
    folder: Text,
    binding: Text,
    systems: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (platform, folder, binding) = unsafe { (platform.get(), folder.get(), binding.get()) };
    // SAFETY: guaranteed by the caller
    let (systems, mut out) = unsafe { (systems.get(), sink(out, append)) };
    let has_system = |system: &[u8]| systems.contains(&system);
    if let Some(system) = romm_platforms::system(platform, folder, binding, has_system) {
        out(&system);
    }
}
