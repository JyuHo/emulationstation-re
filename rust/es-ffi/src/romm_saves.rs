//! The BIOS files, the saves and the play sessions of RomM.

use crate::list::List;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::os::OsStrExt;
use es_utils::romm_bios::{self, Firmware, Missing};
use es_utils::romm_saves::{self, Save};
use es_utils::romm_sessions::{self, Session};
use es_utils::romm_sync;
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

/// The date of `t` seconds since 1970, as `2026-10-16T10:11:12Z`.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_utc(t: i64, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(es_utils::romm::utc(t).as_bytes()) }
}

/// The name of the battery slot.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_battery_slot(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(romm_saves::battery_slot()) }
}

/// The slot of a saved state from its number or name.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_state_slot_id(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&romm_saves::state_slot(name));
}

/// Whether the slot is the battery save.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_is_battery(slot: Text) -> bool {
    // SAFETY: guaranteed by the caller
    romm_saves::is_battery_slot(unsafe { slot.get() })
}

/// Whether the slot is a saved state.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_is_state(slot: Text) -> bool {
    // SAFETY: guaranteed by the caller
    romm_saves::is_state_slot(unsafe { slot.get() })
}

/// Gives the name of the state after `state-`, or nothing if the slot has none.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_state_slot(slot: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let slot = unsafe { slot.get() };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    if let Some(name) = romm_saves::state_slot_name(slot) {
        out(name);
    }
}

/// Whether the emulator can hold a save in this slot.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_can_place(
    slot: Text,
    has_save: bool,
    has_states: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    romm_saves::can_place_slot(unsafe { slot.get() }, has_save, has_states)
}

/// The name of the battery save on the server.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_battery_name(
    first_file: Text,
    file_count: usize,
    is_folder: bool,
    stem: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (first_file, stem, mut out) = unsafe { (first_file.get(), stem.get(), sink(out, append)) };
    out(&romm_saves::battery_file_name(
        first_file, file_count, is_folder, stem,
    ));
}

/// The shape of the local save: `SINGLE`, `MULTI` or `FOLDER`, nothing when there is none.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_local_shape(
    file_count: usize,
    is_folder: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(romm_saves::local_shape(file_count, is_folder)) }
}

/// The shape of a downloaded save, from the name of its server file.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_download_shape(
    server_name: Text,
    is_folder: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (server_name.get(), sink(out, append)) };
    out(romm_saves::download_shape(name, is_folder));
}

/// The file of a state in its folder, from the patterns of `es_savestates.cfg`.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_state_file(
    directory: Text,
    file_pattern: Text,
    auto_pattern: Text,
    rom_name: Text,
    slot: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (directory, file_pattern, auto_pattern, rom_name, slot, mut out) = unsafe {
        (
            directory.get(),
            file_pattern.get(),
            auto_pattern.get(),
            rom_name.get(),
            slot.get(),
            sink(out, append),
        )
    };
    out(&romm_saves::state_file(
        directory,
        file_pattern,
        auto_pattern,
        rom_name,
        slot,
    ));
}

/// The file of the screenshot of a state.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_state_screenshot(
    directory: Text,
    image_pattern: Text,
    auto_image_pattern: Text,
    file_pattern: Text,
    auto_pattern: Text,
    rom_name: Text,
    slot: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (directory, image_pattern, auto_image_pattern, file_pattern, auto_pattern, rom_name, slot) = unsafe {
        (
            directory.get(),
            image_pattern.get(),
            auto_image_pattern.get(),
            file_pattern.get(),
            auto_pattern.get(),
            rom_name.get(),
            slot.get(),
        )
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_saves::state_screenshot(
        directory,
        image_pattern,
        auto_image_pattern,
        file_pattern,
        auto_pattern,
        rom_name,
        slot,
    ));
}

/// What the server did with an upload: 0 done, 1 refused, 2 failed.
#[no_mangle]
pub extern "C" fn es_romm_save_upload_result(ok: bool, status: i32) -> u8 {
    romm_saves::upload_result(ok, status)
}

/// What to do after a refused upload: 0 nothing, 1 conflict, 2 download.
#[no_mangle]
pub extern "C" fn es_romm_save_upload_followup(policy: u8, sent: u8, save_id: i64) -> u8 {
    let policy = match policy {
        1 => romm_sync::Policy::KeepLocal,
        2 => romm_sync::Policy::UseServer,
        _ => romm_sync::Policy::Skip,
    };
    romm_saves::upload_followup(policy, sent, save_id)
}

/// Whether an operation changed the saved states.
///
/// # Safety
/// The slot is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_states_changed(step: u8, slot: Text) -> bool {
    // SAFETY: guaranteed by the caller
    romm_saves::states_changed(step, unsafe { slot.get() })
}

/// The kind of summary of a synchronization: 0 up to date, 1 synced, 2 conflicts only.
#[no_mangle]
pub extern "C" fn es_romm_save_summary_kind(completed: i32, failed: i32, conflicts: usize) -> u8 {
    romm_saves::summary_kind(completed, failed, conflicts)
}

/// Whether a synchronization counts as a success.
#[no_mangle]
pub extern "C" fn es_romm_save_sync_ok(completed: i32, failed: i32) -> bool {
    romm_saves::sync_ok(completed, failed)
}

/// The pending conflict count after a synchronization.
#[no_mangle]
pub extern "C" fn es_romm_save_pending_conflicts_after(
    policy: u8,
    previous: usize,
    conflicts: usize,
) -> usize {
    let policy = match policy {
        1 => romm_sync::Policy::KeepLocal,
        2 => romm_sync::Policy::UseServer,
        _ => romm_sync::Policy::Skip,
    };
    romm_saves::pending_conflicts_after(policy, previous, conflicts)
}

/// The configuration of `es_savestates.cfg` to use: its index, or the count if none.
///
/// # Safety
/// The texts and the lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_state_config_index(
    emulator: Text,
    core: Text,
    count: usize,
    emulators: Texts,
    cores: Texts,
) -> usize {
    // SAFETY: guaranteed by the caller
    let (emulator, core) = unsafe { (emulator.get(), core.get()) };
    // SAFETY: guaranteed by the caller
    let (emulators, cores) = unsafe { (emulators.get(), cores.get()) };
    let configs: Vec<(&[u8], &[u8])> = emulators.into_iter().zip(cores).take(count).collect();
    romm_saves::state_config_index(emulator, core, &configs).unwrap_or(count)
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

/// Writes the queue file, or removes it when it is empty.
///
/// # Safety
/// The path is valid and the sessions are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sessions_queue_write(file: Text, sessions: List<Session>) {
    // SAFETY: guaranteed by the caller
    let (path, sessions) = unsafe { (file.get(), sessions.get()) };
    romm_sessions::write_queue_file(path, sessions);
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

/// Gives the missing files of the report of `batocera-systems` for one system (all when it is empty).
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_report_for_system(
    lines: Texts,
    system: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, missing: &MissingData),
) {
    // SAFETY: guaranteed by the caller
    let (lines, system) = unsafe { (lines.get(), system.get()) };
    for missing in romm_bios::report_for_system(&lines, system) {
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

#[repr(C)]
pub struct FirmwareSourceData {
    id: i32,
    system: Text,
    name: Text,
    md5: Text,
}

#[repr(C)]
pub struct DownloadPlanCounts {
    unavailable: usize,
}

/// Plans the downloads of firmware files: `kind`: 0 a job, 1 failed, 2 not available.
///
/// # Safety
/// The texts, lists and callbacks are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_download_plan(
    usable: bool,
    firmware: *const FirmwareSourceData,
    firmware_count: usize,
    only_missing: bool,
    missing: *const MissingData,
    missing_count: usize,
    bios_folder: Text,
    exists: unsafe extern "C" fn(path: Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(
        out: *mut c_void,
        kind: u8,
        source: usize,
        destination: Text,
        display: Text,
    ),
    counts: &mut DownloadPlanCounts,
) {
    let firmware = if firmware_count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(firmware, firmware_count) }
    };
    let sources: Vec<romm_bios::Source> = firmware
        .iter()
        .map(|file| {
            // SAFETY: guaranteed by the caller
            unsafe {
                romm_bios::Source {
                    id: file.id,
                    system: file.system.get(),
                    name: file.name.get(),
                    md5: file.md5.get(),
                }
            }
        })
        .collect();
    let missing_data = if missing_count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(missing, missing_count) }
    };
    let mut missing_lists: Vec<Vec<Vec<u8>>> = Vec::new();
    let mut prepared: Vec<romm_bios::Missing> = Vec::new();
    for item in missing_data {
        // SAFETY: guaranteed by the caller
        let md5s: Vec<Vec<u8>> = unsafe { item.md5s.get() }
            .into_iter()
            .map(<[u8]>::to_vec)
            .collect();
        // SAFETY: guaranteed by the caller
        let (system, path) = unsafe { (item.system.get().to_vec(), item.path.get().to_vec()) };
        missing_lists.push(md5s);
        prepared.push(romm_bios::Missing {
            system,
            path,
            md5s: Vec::new(),
        });
    }
    for (item, md5s) in prepared.iter_mut().zip(&missing_lists) {
        item.md5s.clone_from(md5s);
    }

    // SAFETY: guaranteed by the caller
    let bios_folder = unsafe { bios_folder.get() };
    let plan = romm_bios::download_plan(
        usable,
        &sources,
        only_missing,
        only_missing.then_some(prepared.as_slice()),
        bios_folder,
        |path| {
            // SAFETY: the callback accepts any path and only uses it during the call
            unsafe { exists(path.into()) }
        },
    );
    counts.unavailable = plan.unavailable;
    for step in plan.steps {
        match step {
            romm_bios::DownloadStep::Job {
                source,
                destination,
                display,
            } => {
                // SAFETY: guaranteed by the caller; `add` copies the texts
                unsafe {
                    add(
                        out,
                        0,
                        source,
                        destination.as_slice().into(),
                        display.as_slice().into(),
                    )
                }
            }
            romm_bios::DownloadStep::Failed => {
                // SAFETY: guaranteed by the caller; `add` copies the texts
                unsafe { add(out, 1, 0, Text::from(&b""[..]), Text::from(&b""[..])) }
            }
            romm_bios::DownloadStep::NotAvailable => {
                // SAFETY: guaranteed by the caller; `add` copies the texts
                unsafe { add(out, 2, 0, Text::from(&b""[..]), Text::from(&b""[..])) }
            }
        }
    }
}

/// The missing firmware files of `system` from a `firmware.xml` file.
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_missing_from_snapshot(
    file: Text,
    system: Text,
    bios_folder: Text,
    exists: unsafe extern "C" fn(path: Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, missing: &MissingData),
) {
    // SAFETY: guaranteed by the caller
    let (file, system, bios) = unsafe { (file.get(), system.get(), bios_folder.get()) };
    for missing in romm_bios::missing_firmware_from_snapshot_file(
        Path::new(OsStr::from_bytes(file)),
        system,
        bios,
        |path| {
            // SAFETY: the callback accepts any path and only uses it during the call
            unsafe { exists(path.into()) }
        },
    ) {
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

/// Remembers the game whose BIOS files were just checked.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_mark_launch_checked(path: Text) {
    // SAFETY: guaranteed by the caller
    romm_bios::mark_launch_checked(unsafe { path.get() })
}

/// Whether this game's BIOS files were already checked; clears the mark.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_consume_launch_checked(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    romm_bios::consume_launch_checked(unsafe { path.get() })
}

/// The number of games that one negotiation of the saves sends.
#[no_mangle]
pub extern "C" fn es_romm_save_max_roms() -> usize {
    romm_saves::MAX_ROMS
}

/// The end of the chunk of games that starts at `first`.
#[no_mangle]
pub extern "C" fn es_romm_save_batch_end(total: usize, first: usize) -> usize {
    romm_saves::batch_end(total, first)
}

/// Merges the conflicts of a chunk into the count of the previous chunks. 0 nothing, 1 the caller takes the
/// conflict, 2 the count was added. `currentCount` is not changed when it returns 1.
///
/// # Safety
/// `currentCount` is valid and writable.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_conflict_merge(
    current_count: *mut i32,
    next_count: i32,
) -> u8 {
    if current_count.is_null() {
        return romm_saves::CONFLICT_NOTHING;
    }
    // SAFETY: guaranteed by the caller
    let current = unsafe { &mut *current_count };
    romm_saves::merge_conflicts(current, next_count)
}

/// Whether a game can be prepared for the synchronization.
#[no_mangle]
pub extern "C" fn es_romm_save_can_prepare_source(
    is_game: bool,
    has_source: bool,
    is_remote: bool,
    rom_id: i32,
) -> bool {
    romm_saves::can_prepare_source(is_game, has_source, is_remote, rom_id)
}

/// Whether a layout has a save or states.
#[no_mangle]
pub extern "C" fn es_romm_save_layout_valid(has_save: bool, has_states: bool) -> bool {
    romm_saves::layout_valid(has_save, has_states)
}

/// Whether the synchronization of the saves is enabled.
#[no_mangle]
pub extern "C" fn es_romm_save_sync_enabled(sync_saves: bool, usable: bool) -> bool {
    romm_saves::sync_enabled(sync_saves, usable)
}

/// The bank that RomM uses for the saves of an emulator.
///
/// # Safety
/// The texts are valid. The result is a part of one of them or a constant.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_bank_core(emulator: Text, core: Text) -> Text {
    // SAFETY: guaranteed by the caller
    romm_saves::bank_core(unsafe { emulator.get() }, unsafe { core.get() }).into()
}

/// Batocera's name for the bank core, when it differs; empty otherwise.
///
/// # Safety
/// The texts are valid. The result is a part of one of them or a constant.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_bank_alias(emulator: Text, core: Text) -> Text {
    // SAFETY: guaranteed by the caller
    romm_saves::bank_alias(unsafe { emulator.get() }, unsafe { core.get() }).into()
}

/// The emulator that the saves of a job are sent for.
///
/// # Safety
/// The texts are valid. The result is a part of one of them.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_emulator_of(emulator: Text, bank_core: Text) -> Text {
    // SAFETY: guaranteed by the caller
    romm_saves::emulator_of(unsafe { emulator.get() }, unsafe { bank_core.get() }).into()
}

/// The name of the game in the files of a state.
///
/// # Safety
/// The text is valid. The result is a part of it.
#[no_mangle]
pub unsafe extern "C" fn es_romm_state_rom_name(no_file_extension: bool, path: Text) -> Text {
    // SAFETY: guaranteed by the caller
    es_utils::state_config::state_rom_name(no_file_extension, unsafe { path.get() }).into()
}

/// A candidate file of a local save.
#[repr(C)]
pub struct LocalSaveFileData {
    path: Text,
    is_folder: bool,
    is_file: bool,
    size: u64,
}

/// Gives the files of a local save, sorted, to `add`.
///
/// # Safety
/// The entries are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_local_files(
    is_folder_save: bool,
    entries: *const LocalSaveFileData,
    count: usize,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let entries = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(entries, count) }
    };
    let mut files = Vec::with_capacity(entries.len());
    for entry in entries {
        // SAFETY: guaranteed by the caller
        let path = unsafe { entry.path.get() };
        files.push(romm_saves::LocalFile {
            path,
            is_folder: entry.is_folder,
            is_file: entry.is_file,
            size: entry.size,
        });
    }
    let selected = romm_saves::local_files(is_folder_save, &files);
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for file in &selected {
        add(file);
    }
}

/// Gives RomM's hash of the files of a local save to `append`.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_local_hash(
    save_dir: Text,
    save_stem: Text,
    is_folder: bool,
    files: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (save_dir, save_stem, files) = unsafe { (save_dir.get(), save_stem.get(), files.get()) };
    let hash = romm_saves::local_hash(save_dir, save_stem, is_folder, &files);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(hash.as_bytes()) }
}

/// A file of the folder of the states.
#[repr(C)]
pub struct LocalStateEntryData {
    path: Text,
    hidden: bool,
    directory: bool,
}

/// What `es_savestates.cfg` says of the states of a layout.
#[repr(C)]
pub struct LocalStatePatternsData {
    directory: Text,
    image: Text,
    auto_image: Text,
    file: Text,
    auto_file: Text,
    rom_name: Text,
}

/// What the rules of the local states need from C++.
#[repr(C)]
pub struct LocalStateHostData {
    context: *mut c_void,
    match_slot: unsafe extern "C" fn(*mut c_void, Text, &mut i32, *mut c_void, Append) -> bool,
    match_auto: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append) -> bool,
    file_size: unsafe extern "C" fn(*mut c_void, Text) -> u64,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
}

/// A state kept for the synchronization.
#[repr(C)]
pub struct LocalStateData {
    slot: Text,
    path: Text,
    screenshot: Text,
    hash: Text,
}

/// Gives each state of the game to `add`, in the order of the folder.
///
/// # Safety
/// The patterns, entries, host and callbacks are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_local_states(
    patterns: &LocalStatePatternsData,
    entries: *const LocalStateEntryData,
    count: usize,
    host: &LocalStateHostData,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, state: &LocalStateData),
) {
    // SAFETY: guaranteed by the caller
    let (directory, image, auto_image, file, auto, rom_name) = unsafe {
        (
            patterns.directory.get(),
            patterns.image.get(),
            patterns.auto_image.get(),
            patterns.file.get(),
            patterns.auto_file.get(),
            patterns.rom_name.get(),
        )
    };
    let patterns = romm_saves::StatePatterns {
        directory,
        image,
        auto_image,
        file,
        auto,
        rom_name,
    };
    // SAFETY: guaranteed by the caller
    let entries = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(entries, count) }
    };
    let entries: Vec<romm_saves::LocalStateEntry> = entries
        .iter()
        .map(|entry| {
            // SAFETY: guaranteed by the caller
            let path = unsafe { entry.path.get() };
            romm_saves::LocalStateEntry {
                path,
                hidden: entry.hidden,
                directory: entry.directory,
            }
        })
        .collect();
    let match_slot = |file_name: &[u8]| -> Option<(i32, Vec<u8>)> {
        let mut slot = 0i32;
        let mut rom = Vec::new();
        // SAFETY: the host callback fills `rom` during the call and returns whether it matched
        let matched = unsafe {
            (host.match_slot)(
                host.context,
                file_name.into(),
                &mut slot,
                (&raw mut rom).cast(),
                append_to_vec,
            )
        };
        matched.then_some((slot, rom))
    };
    let match_auto = |file_name: &[u8]| -> Option<Vec<u8>> {
        let mut rom = Vec::new();
        // SAFETY: the host callback fills `rom` during the call and returns whether it matched
        let matched = unsafe {
            (host.match_auto)(
                host.context,
                file_name.into(),
                (&raw mut rom).cast(),
                append_to_vec,
            )
        };
        matched.then_some(rom)
    };
    let file_size = |path: &[u8]| -> u64 {
        // SAFETY: guaranteed by the caller
        unsafe { (host.file_size)(host.context, path.into()) }
    };
    let exists = |path: &[u8]| -> bool {
        // SAFETY: guaranteed by the caller
        unsafe { (host.exists)(host.context, path.into()) }
    };
    let states = romm_saves::local_states(
        &patterns, &entries, match_slot, match_auto, file_size, exists,
    );
    for state in states {
        let data = LocalStateData {
            slot: state.slot.as_slice().into(),
            path: state.path.as_slice().into(),
            screenshot: state.screenshot.as_slice().into(),
            hash: state.hash.as_bytes().into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}
