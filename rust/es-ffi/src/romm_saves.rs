//! The BIOS files, the saves and the play sessions of RomM.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::os::OsStrExt;
use es_utils::romm_bios::{self, Firmware, Missing};
use es_utils::romm_saves::{self, Save};
use es_utils::romm_sessions::{self, Session};
use std::ffi::{c_void, OsStr};
use std::path::Path;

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

/// Where a BIOS file of the report goes, under the BIOS folder; nothing if it would leave it.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_destination(
    path: Text,
    bios_folder: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (path, bios, mut out) = unsafe { (path.get(), bios_folder.get(), sink(out, append)) };
    out(&romm_bios::destination(path, bios));
}

/// Gives the firmware files of `system` that are not in the BIOS folder.
///
/// # Safety
/// The records and texts are valid, `exists` accepts a path, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_missing(
    firmware: *const FirmwareRecordData,
    count: usize,
    system: Text,
    bios_folder: Text,
    exists: unsafe extern "C" fn(Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, missing: &MissingData),
) {
    // SAFETY: guaranteed by the caller
    let (system, bios) = unsafe { (system.get(), bios_folder.get()) };
    let firmware = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(firmware, count) }
    };
    let firmware = firmware.iter().map(|record| {
        // SAFETY: guaranteed by the caller
        unsafe {
            Firmware {
                system: record.system.get(),
                name: record.file_name.get(),
                md5: record.md5.get(),
            }
        }
    });
    let missing = romm_bios::missing_firmware(firmware, system, bios, |path| {
        // SAFETY: the callback accepts any path and only uses it during the call
        unsafe { exists(path.into()) }
    });
    for missing in missing {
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

/// A BIOS file of the snapshot in the cache of a server
#[repr(C)]
pub struct FirmwareRecordData {
    id: i32,
    platform_id: i32,
    system: Text,
    file_name: Text,
    md5: Text,
    size: i64,
}

/// Writes `firmware.xml`.
///
/// # Safety
/// The path is valid, `firmware` has `count` records, and their texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_firmware_write(
    file: Text,
    firmware: *const FirmwareRecordData,
    count: usize,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { file.get() };
    let firmware = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(firmware, count) }
    };
    let records: Vec<romm_bios::Record> = firmware
        .iter()
        .map(|record| romm_bios::Record {
            id: record.id,
            platform_id: record.platform_id,
            // SAFETY: guaranteed by the caller
            system: unsafe { record.system.get() }.to_vec(),
            // SAFETY: guaranteed by the caller
            file_name: unsafe { record.file_name.get() }.to_vec(),
            // SAFETY: guaranteed by the caller
            md5: unsafe { record.md5.get() }.to_vec(),
            size: record.size,
        })
        .collect();
    let is_saved = romm_bios::write_snapshot(Path::new(OsStr::from_bytes(path)), &records);
    if is_saved {
        crate::disk::forget(path);
    }
    is_saved
}

/// Reads `firmware.xml` and gives each record to `add`.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_firmware_read(
    file: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, firmware: &FirmwareRecordData),
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { file.get() };
    let Some(firmware) = romm_bios::read_snapshot_file(Path::new(OsStr::from_bytes(path))) else {
        return false;
    };
    for record in firmware {
        let data = FirmwareRecordData {
            id: record.id,
            platform_id: record.platform_id,
            system: record.system.as_slice().into(),
            file_name: record.file_name.as_slice().into(),
            md5: record.md5.as_slice().into(),
            size: record.size,
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
    true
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

/// Whether a file name is a leftover of another sync tool or of an interrupted write.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_is_foreign_copy(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    romm_saves::is_foreign_copy(unsafe { name.get() })
}

/// Gives the files of a save with their path inside its archive.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_members(
    root: Text,
    files: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, name: Text, path: Text),
) {
    // SAFETY: guaranteed by the caller
    let (root, files) = unsafe { (root.get(), files.get()) };
    for (name, path) in romm_saves::members(root, &files) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, name.as_slice().into(), path.as_slice().into()) }
    }
}

/// Gives RomM's hash of an archive of files.
///
/// # Safety
/// The lists have as many texts, that are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_zip_hash(
    names: Texts,
    paths: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (names, paths, mut out) = unsafe { (names.get(), paths.get(), sink(out, append)) };
    let members = names
        .iter()
        .zip(paths.iter())
        .map(|(n, p)| (*n, *p))
        .collect();
    out(romm_saves::zip_hash(members).as_bytes());
}

/// Gives the hash that tells whether a save changed.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_fingerprint(
    save_hash: Text,
    slots: Texts,
    hashes: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (save_hash, slots, hashes, mut out) = unsafe {
        (
            save_hash.get(),
            slots.get(),
            hashes.get(),
            sink(out, append),
        )
    };
    let states: Vec<_> = slots
        .iter()
        .zip(hashes.iter())
        .map(|(s, h)| (*s, *h))
        .collect();
    out(romm_saves::fingerprint(save_hash, &states).as_bytes());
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

/// Gives the sessions that were not handled, in their order.
///
/// # Safety
/// The lists are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_remaining(
    sessions: List<Session>,
    handled: List<Session>,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, session: &Session),
) {
    // SAFETY: guaranteed by the caller
    let (sessions, handled) = unsafe { (sessions.get(), handled.get()) };
    for session in romm_sessions::remaining(sessions, handled) {
        // SAFETY: guaranteed by the caller; `add` copies the session
        unsafe { add(out, &session) };
    }
}

/// Gives the JSON that closes a save synchronization session.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_session_complete(
    completed: i32,
    failed: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_saves::session_complete_body(completed, failed));
}
