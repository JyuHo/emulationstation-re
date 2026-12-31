//! The requests and files of the downloads of a RomM server.

use crate::text::{sink, Append, Text, Texts};
use es_utils::romm_download;
use std::ffi::c_void;

/// # Safety
/// The paths are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_content_request(
    rom: i32,
    file: Text,
    file_id: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (file, mut out) = unsafe { (file.get(), sink(out, append)) };
    out(&romm_download::content_request(rom, file, file_id));
}

/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_firmware_request(
    id: i32,
    file_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (file_name, mut out) = unsafe { (file_name.get(), sink(out, append)) };
    out(&romm_download::firmware_request(id, file_name));
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_content_request(
    save: i64,
    device: Text,
    session: i64,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (device, mut out) = unsafe { (device.get(), sink(out, append)) };
    out(&romm_download::save_content_request(save, device, session));
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_upload_request(
    rom: i32,
    emulator: Text,
    slot: Text,
    hash: Text,
    device: Text,
    session: i64,
    overwrite: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (emulator, slot, hash, device) =
        unsafe { (emulator.get(), slot.get(), hash.get(), device.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::save_upload_request(
        rom, emulator, slot, hash, device, session, overwrite,
    ));
}

/// # Safety
/// `ids` has `count` items and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_stored_media_request(
    ids: *const i32,
    count: usize,
    out: *mut c_void,
    append: Append,
) {
    let ids = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(ids, count) }
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::stored_media_request(ids));
}

/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_path(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    out(&romm_download::media_path(url));
}

/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_playlist_entries(
    text: Text,
    folder: Text,
    own_playlist: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, entry: Text),
) {
    // SAFETY: guaranteed by the caller
    let (text, folder, own) = unsafe { (text.get(), folder.get(), own_playlist.get()) };
    for entry in romm_download::playlist_entries(text, folder, own) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, entry.as_slice().into()) };
    }
}

/// # Safety
/// The list is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_playlist_text(entries: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let entries = unsafe { entries.get() };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::playlist_text(&entries));
}

/// The request that reads one page of a platform's games.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_library_page_request(
    platform: i32,
    limit: i32,
    offset: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::library_page_request(
        platform, limit, offset,
    ));
}

/// Where Batocera's Switch emulators look for updates and DLC.
///
/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_switch_update_dir(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (path, mut out) = unsafe { (path.get(), sink(out, append)) };
    out(&romm_download::switch_update_dir(path));
}

/// The target of a media with its own suffix.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_suffix_name(
    target: Text,
    suffix: Text,
    extension: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (target, suffix, extension) = unsafe { (target.get(), suffix.get(), extension.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::media_suffix_name(target, suffix, extension));
}

/// How a game is downloaded: 0 one file, 1 several files, 2 a loose playlist, 3 a PS3 PSN package.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_download_kind(kind: Text, has_packages: bool) -> u8 {
    // SAFETY: guaranteed by the caller
    romm_download::download_kind(unsafe { kind.get() }, has_packages)
}

/// Why a download failed: 0 cancelled, 1 refused, 2 failed.
#[no_mangle]
pub extern "C" fn es_romm_download_error(cancelled: bool, unauthorized: bool) -> u8 {
    romm_download::download_error(cancelled, unauthorized)
}

/// The progress percentage of a download, or -1.
#[no_mangle]
pub extern "C" fn es_romm_download_progress(done: i64, total: i64) -> i32 {
    romm_download::progress_percent(done, total)
}

#[repr(C)]
pub struct FetchMediaData {
    media: i32,
    directory: Text,
    file: Text,
    path: Text,
    remove_first: bool,
}

/// Gives the medias to fetch. `wanted` has one flag per media.
///
/// # Safety
/// The texts are valid, `wanted` has one flag per media, and `exists` accepts a path.
#[no_mangle]
pub unsafe extern "C" fn es_romm_download_fetch_plan(
    directories: Texts,
    files: Texts,
    urls: Texts,
    wanted: *const u8,
    fresh: bool,
    exists: unsafe extern "C" fn(path: Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, media: &FetchMediaData),
) {
    // SAFETY: guaranteed by the caller
    let (directories, files, urls) = unsafe { (directories.get(), files.get(), urls.get()) };
    let wanted: Vec<bool> = (0..es_utils::romm_medias::COUNT)
        .map(|index| {
            // SAFETY: guaranteed by the caller
            unsafe { *wanted.add(index) != 0 }
        })
        .collect();
    let plan = romm_download::fetch_plan(&directories, &files, &urls, &wanted, fresh, |path| {
        // SAFETY: the callback accepts any path and only uses it during the call
        unsafe { exists(path.into()) }
    });
    for item in plan {
        let data = FetchMediaData {
            media: i32::try_from(item.media).unwrap_or(0),
            directory: item.directory.as_slice().into(),
            file: item.file.as_slice().into(),
            path: item.remote_path.as_slice().into(),
            remove_first: item.remove_first,
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}

/// The target folder of a multi-file game.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_parts_target(
    system_dir: Text,
    folder_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system_dir, folder_name, mut out) =
        unsafe { (system_dir.get(), folder_name.get(), sink(out, append)) };
    out(&romm_download::parts_target(system_dir, folder_name));
}

/// The staging folder of a multi-file game.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_parts_staging(target: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (target, mut out) = unsafe { (target.get(), sink(out, append)) };
    out(&romm_download::parts_staging(target));
}

/// Whether a multi-file game conflicts with an existing folder or file; gives its path.
///
/// # Safety
/// The texts are valid, `exists` accepts a path, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_parts_conflict(
    target: Text,
    kind: Text,
    system_dir: Text,
    parts: Texts,
    exists: unsafe extern "C" fn(path: Text) -> bool,
    out: *mut c_void,
    append: Append,
) -> u8 {
    // SAFETY: guaranteed by the caller
    let (target, kind, system_dir, parts) =
        unsafe { (target.get(), kind.get(), system_dir.get(), parts.get()) };
    let found = romm_download::parts_conflict(target, kind, system_dir, &parts, |path| {
        // SAFETY: the callback accepts any path and only uses it during the call
        unsafe { exists(path.into()) }
    });
    match found {
        Some((code, path)) => {
            // SAFETY: guaranteed by the caller
            let mut out = unsafe { sink(out, append) };
            out(&path);
            code
        }
        None => 0,
    }
}

/// The game's own `.m3u` of a multi-file game.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_parts_own_playlist(
    kind: Text,
    parts: Texts,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (kind, parts) = unsafe { (kind.get(), parts.get()) };
    // SAFETY: guaranteed by the caller
    let Some(path) = romm_download::parts_own_playlist(kind, &parts) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(path);
    true
}

/// Gives the lines of a playlist when the game has no `.m3u` of its own.
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_playlist_fallback(
    folder_name: Text,
    discs: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, entry: Text),
) {
    // SAFETY: guaranteed by the caller
    let (folder_name, discs) = unsafe { (folder_name.get(), discs.get()) };
    for entry in romm_download::playlist_fallback_entries(folder_name, &discs) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, entry.as_slice().into()) }
    }
}

/// The destination of a game of a loose playlist.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_loose_destination(
    system_dir: Text,
    part_path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system_dir, part_path, mut out) =
        unsafe { (system_dir.get(), part_path.get(), sink(out, append)) };
    out(&romm_download::loose_destination(system_dir, part_path));
}

/// Gives the tracks to remove for a sheet.
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sheet_tracks(
    system_dir: Text,
    sheet_name: Text,
    parts: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, path: Text),
) {
    // SAFETY: guaranteed by the caller
    let (system_dir, sheet_name, parts) =
        unsafe { (system_dir.get(), sheet_name.get(), parts.get()) };
    for path in romm_download::sheet_tracks(system_dir, sheet_name, &parts) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, path.as_slice().into()) }
    }
}

/// The folder of a multi-file game to remove with it; false if it has no folder.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_playlist_folder(
    game_path: Text,
    folder_name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (game_path, folder_name) = unsafe { (game_path.get(), folder_name.get()) };
    let Some(folder) = romm_download::playlist_folder(game_path, folder_name) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&folder);
    true
}

/// Gives the discs of a loose playlist to remove with it.
///
/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_loose_playlist_files(
    game_path: Text,
    parts: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, path: Text),
) {
    // SAFETY: guaranteed by the caller
    let (game_path, parts) = unsafe { (game_path.get(), parts.get()) };
    for path in romm_download::loose_playlist_files(game_path, &parts) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, path.as_slice().into()) }
    }
}

/// Gives the actions that place the cached medias next to a downloaded rom. `media`: 0 remove, 1 place.
///
/// # Safety
/// The texts are valid, `exists` accepts a path, `save_as_path` and `add` accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_romm_download_placement_plan(
    directories: Texts,
    files: Texts,
    image: i32,
    exists: unsafe extern "C" fn(path: Text) -> bool,
    save_context: *mut c_void,
    save_as_path: unsafe extern "C" fn(
        context: *mut c_void,
        media: i32,
        extension: Text,
        out: *mut c_void,
        append: Append,
    ),
    out: *mut c_void,
    add: unsafe extern "C" fn(
        out: *mut c_void,
        kind: u8,
        media: i32,
        cached: Text,
        target: Text,
        sets_metadata: bool,
        is_image: bool,
    ),
) {
    // SAFETY: guaranteed by the caller
    let (directories, files) = unsafe { (directories.get(), files.get()) };
    let image = usize::try_from(image).ok();
    let plan = romm_download::placement_plan(
        &directories,
        &files,
        image,
        |path| {
            // SAFETY: the callback accepts any path and only uses it during the call
            unsafe { exists(path.into()) }
        },
        |media, extension| {
            let mut target = Vec::new();
            // SAFETY: guaranteed by the caller; the callback appends to `target`
            unsafe {
                save_as_path(
                    save_context,
                    i32::try_from(media).unwrap_or(0),
                    extension.into(),
                    (&raw mut target).cast(),
                    crate::text::append_to_vec,
                )
            };
            target
        },
    );
    for action in plan {
        match action {
            romm_download::PlacementAction::Remove { cached } => {
                // SAFETY: guaranteed by the caller; `add` copies the text
                unsafe {
                    add(
                        out,
                        0,
                        0,
                        cached.as_slice().into(),
                        Text::from(&b""[..]),
                        false,
                        false,
                    )
                }
            }
            romm_download::PlacementAction::Place(place) => {
                let media = i32::try_from(place.media).unwrap_or(0);
                // SAFETY: guaranteed by the caller; `add` copies the texts
                unsafe {
                    add(
                        out,
                        1,
                        media,
                        place.cached.as_slice().into(),
                        place.target.as_slice().into(),
                        place.sets_metadata,
                        place.is_image,
                    )
                }
            }
        }
    }
}
