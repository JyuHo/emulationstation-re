//! The BIOS files, the saves and the play sessions of RomM.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::os::OsStrExt;
use es_utils::romm_bios::{self, Firmware, Missing};
use es_utils::romm_saves::{self, Save};
use es_utils::romm_sessions::{self, Session};
use std::ffi::{c_void, OsStr};

fn views<T: AsRef<[u8]>>(texts: &[T]) -> Vec<Text> {
    texts.iter().map(|text| text.as_ref().into()).collect()
}

/// A BIOS file that misses
#[repr(C)]
pub struct MissingData {
    system: Text,
    path: Text,
    md5s: Texts,
}

/// Gives the files that miss in the report of `batocera-systems`.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_report(
    lines: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, missing: &MissingData),
) {
    // SAFETY: guaranteed by the caller
    for missing in romm_bios::report(&unsafe { lines.get() }) {
        let md5s = views(&missing.md5s);
        let data = MissingData {
            system: missing.system.as_slice().into(),
            path: missing.path.as_slice().into(),
            md5s: md5s.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}

/// A BIOS file of the server
#[repr(C)]
pub struct FirmwareData {
    system: Text,
    name: Text,
    md5: Text,
}

/// The number of the file to use, or the count of the files if there is none.
///
/// # Safety
/// The texts and the list are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_find(
    missing: &MissingData,
    firmware: List<FirmwareData>,
) -> usize {
    // SAFETY: guaranteed by the caller
    let missing = unsafe {
        let md5s = missing.md5s.get();
        Missing {
            system: missing.system.get().to_vec(),
            path: missing.path.get().to_vec(),
            md5s: md5s.iter().map(|md5| md5.to_vec()).collect(),
        }
    };
    // SAFETY: guaranteed by the caller
    let firmware = unsafe { firmware.get() }.iter();
    // SAFETY: guaranteed by the caller
    let firmware = firmware.map(|file| unsafe {
        Firmware {
            system: file.system.get(),
            name: file.name.get(),
            md5: file.md5.get(),
        }
    });
    let firmware: Vec<_> = firmware.collect();
    romm_bios::find(&missing, &firmware).unwrap_or(firmware.len())
}

/// Where an emulator puts its saves
#[repr(C)]
pub struct RuleData {
    folder: Text,
    extensions: Texts,
    is_folder: bool,
}

/// Gives the place of the saves of an emulator, or nothing if it is not known.
///
/// # Safety
/// The texts are valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_rule(
    emulator: Text,
    system: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, rule: &RuleData),
) {
    // SAFETY: guaranteed by the caller
    let (emulator, system) = unsafe { (emulator.get(), system.get()) };
    let Some(rule) = romm_saves::rule(emulator) else {
        return;
    };
    let folder = romm_saves::replaced(rule.folder.as_bytes(), "{{system}}", system);
    let extensions = views(rule.extensions);
    let data = RuleData {
        folder: folder.as_slice().into(),
        extensions: extensions.as_slice().into(),
        is_folder: rule.is_folder,
    };
    // SAFETY: guaranteed by the caller; `set` copies the texts
    unsafe { set(out, &data) }
}

/// The name of a core on the server.
///
/// # Safety
/// The text is valid. The result is this text, or a constant.
#[no_mangle]
pub unsafe extern "C" fn es_romm_core_name(core: Text) -> Text {
    // SAFETY: guaranteed by the caller
    romm_saves::core_name(unsafe { core.get() }).into()
}

/// Gives the name of a saved state, from its pattern.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_state_name(
    pattern: Text,
    game: Text,
    slot: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (pattern, game, slot) = unsafe { (pattern.get(), game.get(), slot.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&romm_saves::state_name(pattern, game, slot)) }
}

/// The save of a game on the disk
#[repr(C)]
pub struct SaveData {
    stem: Text,
    extensions: Texts,
    is_folder: bool,
}

/// Gives the name of the file for a file of the server, alone or in an archive, or nothing if it has no place.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_name(
    save: &SaveData,
    name: Text,
    in_archive: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let save = unsafe {
        Save {
            stem: save.stem.get(),
            extensions: save.extensions.get(),
            is_folder: save.is_folder,
        }
    };
    let file = if in_archive {
        save.member(name)
    } else {
        save.single(name)
    };
    if let Some(file) = file {
        out(&file);
    }
}

/// The whole file of a save: false if it cannot be read to its end.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_read(path: Text, out: *mut c_void, append: Append) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, mut out) = unsafe { (path.get(), sink(out, append)) };
    let bytes = std::fs::read(OsStr::from_bytes(path));
    bytes.map(|bytes| out(&bytes)).is_ok()
}

/// Gives the archive of the files of a save. Gives nothing if one cannot be read, or if they are too large.
///
/// # Safety
/// The lists have as many texts, that are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_pack(
    names: Texts,
    paths: Texts,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (names, paths) = unsafe { (names.get(), paths.get()) };
    let paths = paths
        .into_iter()
        .map(|path| OsStr::from_bytes(path).as_ref());
    let archive = romm_saves::pack(names.into_iter().zip(paths).collect());
    if let Some(archive) = &archive {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(archive) }
    }
    archive.is_some()
}

/// Gives the sessions of the file of those that wait.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_read(
    text: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, session: &Session),
) {
    // SAFETY: guaranteed by the caller
    for session in romm_sessions::read(unsafe { text.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &session) }
    }
}

/// Gives the text of the file, or the request that sends the sessions.
///
/// # Safety
/// The list is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_write(
    sessions: List<Session>,
    as_request: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (sessions, mut out) = unsafe { (sessions.get(), sink(out, append)) };
    let text = if as_request {
        romm_sessions::request(sessions)
    } else {
        romm_sessions::write(sessions)
    };
    out(text.as_bytes());
}

/// Whether a session can be queued.
#[no_mangle]
pub extern "C" fn es_romm_session_valid(session: &Session) -> bool {
    romm_sessions::valid(session)
}

/// Gives the sessions of the queue file.
///
/// # Safety
/// The path is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_queue_read(
    file: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, session: &Session),
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { file.get() };
    for session in romm_sessions::read_queue_file(path) {
        // SAFETY: guaranteed by the caller; `add` copies the session
        unsafe { add(out, &session) }
    }
}

/// Appends a session to the queue file.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_queue_append(file: Text, session: &Session) {
    // SAFETY: guaranteed by the caller
    romm_sessions::append_queue_file(unsafe { file.get() }, *session);
}

/// Removes the handled sessions from the queue file.
///
/// # Safety
/// The path is valid and the sessions are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_queue_remove_handled(file: Text, handled: List<Session>) {
    // SAFETY: guaranteed by the caller
    let (path, handled) = unsafe { (file.get(), handled.get()) };
    romm_sessions::remove_handled_from_file(path, handled);
}

/// The number of sessions in the queue file.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_queue_pending(file: Text) -> usize {
    // SAFETY: guaranteed by the caller
    romm_sessions::pending_in_file(unsafe { file.get() })
}

/// The end of the batch that starts at `first`.
#[no_mangle]
pub extern "C" fn es_romm_sessions_batch_end(total: usize, first: usize) -> usize {
    romm_sessions::batch_end(total, first)
}

/// What the status of a request means: 1 no permission, 2 done, 3 retry later.
#[no_mangle]
pub extern "C" fn es_romm_sessions_response_status(status: i32) -> u8 {
    romm_sessions::response_status(status)
}

#[repr(C)]
pub struct SessionCounts {
    created: i64,
    skipped: i64,
}

/// The created and skipped counts of an answer of the server; false if it is not an object.
///
/// # Safety
/// The text is valid and `out` is writable.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_response_counts(
    body: Text,
    out: &mut SessionCounts,
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some((created, skipped)) = romm_sessions::response_counts(unsafe { body.get() }) else {
        return false;
    };
    *out = SessionCounts { created, skipped };
    true
}
