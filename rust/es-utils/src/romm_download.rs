//! The requests and files of the downloads of a `RomM` server.

use crate::http;
use crate::path;
use crate::romm;
use crate::romm_medias::{self, MEDIAS};
use crate::text::trim;

fn encode(value: &[u8], out: &mut Vec<u8>) {
    http::encode(value, |piece| out.extend_from_slice(piece));
}

/// The content of a file of a rom: its name in the path, its file id in the query.
pub fn content_request(rom_id: i32, file_name: &[u8], file_id: i32) -> Vec<u8> {
    let mut out = format!("/api/roms/{rom_id}/content/").into_bytes();
    encode(file_name, &mut out);
    out.extend_from_slice(format!("?file_ids={file_id}").as_bytes());
    out
}

/// The content of a BIOS file of the server.
pub fn firmware_request(id: i32, file_name: &[u8]) -> Vec<u8> {
    let mut out = format!("/api/firmware/{id}/content/").into_bytes();
    encode(file_name, &mut out);
    out
}

/// The content of a save slot.
pub fn save_content_request(save_id: i64, device_id: &[u8], session_id: i64) -> Vec<u8> {
    let mut out = format!("/api/saves/{save_id}/content").into_bytes();
    if !device_id.is_empty() {
        out.extend_from_slice(b"?device_id=");
        encode(device_id, &mut out);
    }
    if session_id > 0 {
        out.push(if out.contains(&b'?') { b'&' } else { b'?' });
        out.extend_from_slice(format!("session_id={session_id}").as_bytes());
    }
    out
}

/// Where a save is uploaded, with the fields that identify it to the server.
pub fn save_upload_request(
    rom_id: i32,
    emulator: &[u8],
    slot: &[u8],
    hash: &[u8],
    device_id: &[u8],
    session_id: i64,
    overwrite: bool,
) -> Vec<u8> {
    let mut out = format!("/api/saves?rom_id={rom_id}&emulator=").into_bytes();
    encode(emulator, &mut out);
    out.extend_from_slice(b"&slot=");
    encode(slot, &mut out);
    out.extend_from_slice(b"&content_hash=");
    encode(hash, &mut out);
    if !device_id.is_empty() {
        out.extend_from_slice(b"&device_id=");
        encode(device_id, &mut out);
    }
    if session_id > 0 {
        out.extend_from_slice(format!("&session_id={session_id}").as_bytes());
    }
    if overwrite {
        out.extend_from_slice(b"&overwrite=true");
    }
    out
}

/// The media that the server stores for a batch of roms.
pub fn stored_media_request(ids: &[i32]) -> Vec<u8> {
    let mut out = format!("/api/roms/media?include_shadowed=true&limit={}", ids.len()).into_bytes();
    for id in ids {
        out.extend_from_slice(format!("&rom_ids={id}").as_bytes());
    }
    out
}

/// The path to download a media: documents uploaded to RomM come from the content endpoint, the other resources
/// from the resource endpoint of the server.
pub fn media_path(url: &[u8]) -> Vec<u8> {
    if url.starts_with(b"/api/") {
        url.to_vec()
    } else {
        romm::resource(url).unwrap_or_default()
    }
}

/// The entries of the game's own `.m3u` playlist, relative to the system folder where the playlist goes. `folder` is
/// the folder of the game, `own_playlist` its path inside that folder.
pub fn playlist_entries(text: &[u8], folder: &[u8], own_playlist: &[u8]) -> Vec<Vec<u8>> {
    let dir = path::parent(own_playlist);
    let prefix = if dir == own_playlist || dir.is_empty() || dir == b"." {
        [folder, b"/"].concat()
    } else {
        [folder, b"/", dir, b"/"].concat()
    };
    let mut entries = Vec::new();
    for raw in text.split(|byte| *byte == b'\n') {
        let mut line = Vec::with_capacity(raw.len());
        let mut pieces = raw.split(|byte| *byte == b'\\').peekable();
        while let Some(piece) = pieces.next() {
            line.extend_from_slice(piece);
            if pieces.peek().is_some() {
                line.push(b'/');
            }
        }
        let line = trim(&line);
        if !line.is_empty() && line[0] != b'#' && line[0] != b'/' && path::stays_in_folder(line) {
            entries.push([prefix.as_slice(), line].concat());
        }
    }
    entries
}

/// The text of an `.m3u` playlist built from its entries.
pub fn playlist_text(entries: &[&[u8]]) -> Vec<u8> {
    let mut text = Vec::new();
    for entry in entries {
        text.extend_from_slice(entry);
        text.push(b'\n');
    }
    text
}

/// The request that reads one page of the games of a platform.
pub fn library_page_request(platform_id: i32, limit: i32, offset: i32) -> Vec<u8> {
    format!(
        "/api/roms?platform_ids={platform_id}&order_by=id&order_dir=asc&limit={limit}&offset={offset}&with_files=true&with_char_index=false&with_filter_values=false&with_rom_id_index=false"
    )
    .into_bytes()
}

/// Where Batocera's Switch emulators look for updates and DLC, given a game in a system folder.
pub fn switch_update_dir(game_path: &[u8]) -> Vec<u8> {
    let system = path::parent(game_path);
    [path::parent(system), b"/switch_update"].concat()
}

/// The target of a media with its own name (`<name>-<suffix><ext>`) instead of the scraper's one.
pub fn media_suffix_name(target: &[u8], suffix: &[u8], extension: &[u8]) -> Vec<u8> {
    let stem = &target[..target.len().saturating_sub(extension.len())];
    match stem.iter().rposition(|byte| *byte == b'-') {
        Some(dash) => [&stem[..dash], b"-", suffix, extension].concat(),
        None => target.to_vec(),
    }
}

/// How a game is downloaded: 0 one file, 1 several files staged in a folder, 2 a loose playlist, 3 a PS3 PSN package.
pub fn download_kind(kind: &[u8], has_packages: bool) -> u8 {
    if has_packages && kind == b"psn" {
        3
    } else if kind == b"loose" {
        2
    } else if !kind.is_empty() && kind != b"ps3addons" && kind != b"switchaddons" {
        1
    } else {
        0
    }
}

/// Why a download failed: 0 cancelled, 1 refused (pair again), 2 failed.
pub fn download_error(cancelled: bool, unauthorized: bool) -> u8 {
    if cancelled {
        0
    } else if unauthorized {
        1
    } else {
        2
    }
}

/// The progress percentage of a download, or -1 when the total is not known.
pub fn progress_percent(done: i64, total: i64) -> i32 {
    if total > 0 {
        let percent = done.saturating_mul(100) / total;
        i32::try_from(percent.clamp(0, 100)).unwrap_or(100)
    } else {
        -1
    }
}

/// A media to fetch with a game or from the library.
pub struct FetchMedia {
    pub media: usize,
    pub directory: Vec<u8>,
    pub file: Vec<u8>,
    pub remote_path: Vec<u8>,
    /// The cached copy is dropped first (`fresh`)
    pub remove_first: bool,
}

/// The medias to fetch: the ones the player wants that have a file, skipping the cached copies unless `fresh`.
/// `exists` receives the path of the cached file.
pub fn fetch_plan(
    directories: &[&[u8]],
    files: &[&[u8]],
    urls: &[&[u8]],
    wanted: &[bool],
    fresh: bool,
    exists: impl Fn(&[u8]) -> bool,
) -> Vec<FetchMedia> {
    let mut plan = Vec::new();
    for index in 0..MEDIAS.len() {
        if !wanted.get(index).copied().unwrap_or(false) {
            continue;
        }
        let file_name = files.get(index).copied().unwrap_or_default();
        if file_name.is_empty() {
            continue;
        }
        let directory = directories.get(index).copied().unwrap_or_default();
        let file = [directory, b"/", file_name].concat();
        let remove_first = fresh;
        if !fresh && exists(&file) {
            continue;
        }
        let url = urls.get(index).copied().unwrap_or_default();
        plan.push(FetchMedia {
            media: index,
            directory: directory.to_vec(),
            file,
            remote_path: media_path(url),
            remove_first,
        });
    }
    plan
}

/// Where the files of a multi-file game are staged and then moved.
pub fn parts_target(system_dir: &[u8], folder_name: &[u8]) -> Vec<u8> {
    [system_dir, b"/", folder_name].concat()
}

pub fn parts_staging(target: &[u8]) -> Vec<u8> {
    [target, b".rommpart"].concat()
}

/// What stops a download of several files before it starts: 0 none, 1 the target folder exists, 2 a file of a sheet
/// (the path of the sheet and the path of the conflicting file are given).
pub fn parts_conflict(
    target: &[u8],
    kind: &[u8],
    system_dir: &[u8],
    parts: &[&[u8]],
    exists: impl Fn(&[u8]) -> bool,
) -> Option<(u8, Vec<u8>)> {
    if exists(target) {
        return Some((1, target.to_vec()));
    }
    if kind == b"sheet" {
        for part in parts {
            if exists(&[system_dir, b"/", part].concat()) {
                return Some((2, part.to_vec()));
            }
        }
    }
    None
}

/// The game's own `.m3u` in a multi-file game, the first one.
pub fn parts_own_playlist<'a>(kind: &[u8], parts: &'a [&'a [u8]]) -> Option<&'a [u8]> {
    if kind != b"m3u" {
        return None;
    }
    parts
        .iter()
        .copied()
        .find(|path| romm::lower_extension(path) == b".m3u")
}

/// The lines of a playlist when the game has no `.m3u` of its own: the discs in its folder.
pub fn playlist_fallback_entries(folder_name: &[u8], discs: &[&[u8]]) -> Vec<Vec<u8>> {
    discs
        .iter()
        .map(|disc| [folder_name, b"/", disc].concat())
        .collect()
}

/// The destination of one game of a loose playlist, beside the playlist.
pub fn loose_destination(system_dir: &[u8], part_path: &[u8]) -> Vec<u8> {
    [system_dir, b"/", path::file_name(part_path)].concat()
}

/// The paths to remove for a sheet: its tracks, not the sheet itself.
pub fn sheet_tracks(system_dir: &[u8], sheet_name: &[u8], parts: &[&[u8]]) -> Vec<Vec<u8>> {
    parts
        .iter()
        .filter(|part| **part != sheet_name)
        .map(|part| [system_dir, b"/", *part].concat())
        .collect()
}

/// The folder of a multi-file game (a playlist and its discs) to remove with it.
pub fn playlist_folder(game_path: &[u8], folder_name: &[u8]) -> Option<Vec<u8>> {
    (!folder_name.is_empty()).then(|| [path::parent(game_path), b"/", folder_name].concat())
}

/// The discs of a loose playlist to remove with it, beside it.
pub fn loose_playlist_files(game_path: &[u8], parts: &[&[u8]]) -> Vec<Vec<u8>> {
    let parent = path::parent(game_path);
    parts
        .iter()
        .map(|part| [parent, b"/", path::file_name(part)].concat())
        .collect()
}

/// Where a media of a game goes next to the rom. `media`: its kind, `cached`: the file in the cache.
pub struct Placement {
    pub media: usize,
    pub cached: Vec<u8>,
    pub target: Vec<u8>,
    pub sets_metadata: bool,
    pub is_image: bool,
}

/// An action of the placement: remove a cached copy, or move it next to the rom.
pub enum PlacementAction {
    Remove { cached: Vec<u8> },
    Place(Placement),
}

/// Chooses the medias to place next to a downloaded rom, in the order of `MEDIAS`: the large cover takes the
/// place of the small one, and `save_as_path(media, extension)` gives the target from the ES scraper.
pub fn placement_plan(
    directories: &[&[u8]],
    files: &[&[u8]],
    image: Option<usize>,
    exists: impl Fn(&[u8]) -> bool,
    save_as_path: impl Fn(usize, &[u8]) -> Vec<u8>,
) -> Vec<PlacementAction> {
    let cached_for = |index: usize| -> Vec<u8> {
        let file = files.get(index).copied().unwrap_or_default();
        if file.is_empty() {
            Vec::new()
        } else {
            let directory = directories.get(index).copied().unwrap_or_default();
            [directory, b"/", file].concat()
        }
    };
    let large = cached_for(romm_medias::Media::CoverLarge as usize);
    let has_large = !large.is_empty() && exists(&large);
    let mut plan: Vec<PlacementAction> = Vec::new();
    for (index, info) in MEDIAS.iter().enumerate() {
        let cached = cached_for(index);
        if cached.is_empty() || !exists(&cached) {
            continue;
        }
        if info.media == romm_medias::Media::Cover && has_large {
            plan.push(PlacementAction::Remove { cached });
            continue;
        }
        let extension = path::extension(&cached, true);
        let mut target = save_as_path(index, extension);
        if !info.suffix.is_empty() {
            target = media_suffix_name(&target, info.suffix.as_bytes(), extension);
        }
        let sets_metadata = !info.is_image_only || info.media == romm_medias::Media::CoverLarge;
        plan.push(PlacementAction::Place(Placement {
            media: index,
            cached,
            target,
            sets_metadata,
            is_image: image == Some(index),
        }));
    }
    plan
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn queries() {
        assert_eq!(
            content_request(7, b"Game Of \"X\".zip", 9),
            b"/api/roms/7/content/Game%20Of%20%22X%22.zip?file_ids=9"
        );
        assert_eq!(
            firmware_request(3, b"a b.bin"),
            b"/api/firmware/3/content/a%20b.bin"
        );
        assert_eq!(save_content_request(5, b"", 0), b"/api/saves/5/content");
        assert_eq!(
            save_content_request(5, b"dev id", 8),
            b"/api/saves/5/content?device_id=dev%20id&session_id=8"
        );
        assert_eq!(
            save_content_request(5, b"", 8),
            b"/api/saves/5/content?session_id=8"
        );
        assert_eq!(
            save_upload_request(7, b"libretro", b"battery", b"abc", b"", 0, false),
            b"/api/saves?rom_id=7&emulator=libretro&slot=battery&content_hash=abc"
        );
        assert_eq!(
            save_upload_request(7, b"s n", b"auto", b"a", b"dev", 4, true),
            b"/api/saves?rom_id=7&emulator=s%20n&slot=auto&content_hash=a&device_id=dev&session_id=4&overwrite=true"
        );
        assert_eq!(
            stored_media_request(&[4, 9]),
            b"/api/roms/media?include_shadowed=true&limit=2&rom_ids=4&rom_ids=9"
        );
        assert_eq!(
            library_page_request(3, 500, 1000),
            b"/api/roms?platform_ids=3&order_by=id&order_dir=asc&limit=500&offset=1000&with_files=true&with_char_index=false&with_filter_values=false&with_rom_id_index=false"
        );
        assert_eq!(
            switch_update_dir(b"/roms/switch/Game.nsp"),
            b"/roms/switch_update"
        );
        assert_eq!(switch_update_dir(b"Game.nsp"), b"/switch_update");
        assert_eq!(
            media_path(b"/api/roms/1/content/a"),
            b"/api/roms/1/content/a"
        );
        assert_eq!(
            media_path(b"assets/1/a.png"),
            b"/assets/romm/resources/assets/1/a.png"
        );
        assert!(media_path(b"https://other/a.png").is_empty());
    }

    #[test]
    fn playlists() {
        let text = b" disc1.chd \r\n# comment\n\tsub\\disc2.chd\n../escape.chd\n/abs.chd\n\n";
        let entries = playlist_entries(text, b"Game", b"Game.m3u");
        assert_eq!(
            entries,
            [b"Game/disc1.chd".to_vec(), b"Game/sub/disc2.chd".to_vec()]
        );
        let entries = playlist_entries(b"a.chd\n", b"Game", b"data/Game.m3u");
        assert_eq!(entries, [b"Game/data/a.chd".to_vec()]);
        let entries = playlist_entries(b"a.chd\n", b"Game", b"./Game.m3u");
        assert_eq!(entries, [b"Game/a.chd".to_vec()]);
        let refs: Vec<&[u8]> = entries.iter().map(Vec::as_slice).collect();
        assert_eq!(playlist_text(&refs), b"Game/a.chd\n");
        assert!(playlist_text(&[]).is_empty());

        assert_eq!(
            media_suffix_name(b"/roms/Game-mix.png", b"mixv2", b".png"),
            b"/roms/Game-mixv2.png"
        );
        assert_eq!(
            media_suffix_name(b"/roms/Game.png", b"mixv2", b".png"),
            b"/roms/Game.png"
        );
        assert_eq!(media_suffix_name(b"abc", b"x", b""), b"abc");
    }

    #[test]
    fn plans_fetches_and_kinds() {
        let dirs = [&b"/cache/covers"[..], b"/cache/manuals", b"/cache/marquees"];
        let files = [&b"1.png"[..], b"m.pdf", b""];
        let urls = [
            &b"/assets/romm/resources/1.png"[..],
            b"/api/roms/1/content/m.pdf",
            b"x",
        ];
        let wanted = [true, true, true];
        let plan = fetch_plan(&dirs, &files, &urls, &wanted, false, |path| {
            path == b"/cache/covers/1.png"
        });
        assert_eq!(plan.len(), 1);
        assert_eq!(plan[0].media, 1);
        assert_eq!(plan[0].directory, b"/cache/manuals");
        assert_eq!(plan[0].file, b"/cache/manuals/m.pdf");
        assert_eq!(plan[0].remote_path, b"/api/roms/1/content/m.pdf");
        assert!(!plan[0].remove_first);
        let fresh = fetch_plan(&dirs, &files, &urls, &wanted, true, |_| true);
        assert_eq!(fresh.len(), 2);
        assert!(fresh.iter().all(|item| item.remove_first));
        assert_eq!(
            fetch_plan(&dirs, &files, &urls, &[false; 3], false, |_| true).len(),
            0
        );
    }

    #[test]
    fn download_rules() {
        assert_eq!(download_kind(b"", true), 0);
        assert_eq!(download_kind(b"ps3addons", true), 0);
        assert_eq!(download_kind(b"switchaddons", true), 0);
        assert_eq!(download_kind(b"psn", true), 3);
        assert_eq!(download_kind(b"psn", false), 1);
        assert_eq!(download_kind(b"loose", true), 2);
        assert_eq!(download_kind(b"m3u", true), 1);
        assert_eq!(download_error(true, true), 0);
        assert_eq!(download_error(false, true), 1);
        assert_eq!(download_error(false, false), 2);
        assert_eq!(progress_percent(5, 10), 50);
        assert_eq!(progress_percent(20, 10), 100);
        assert_eq!(progress_percent(0, 0), -1);

        assert_eq!(parts_target(b"/roms/psx", b"Game"), b"/roms/psx/Game");
        assert_eq!(parts_staging(b"/roms/psx/Game"), b"/roms/psx/Game.rommpart");
        let parts = [&b"Game (Disc 1).cue"[..], b"Game.m3u", b"Game.bin"];
        assert_eq!(
            parts_conflict(b"/roms/psx/Game", b"m3u", b"/roms/psx", &parts, |_| false),
            None
        );
        assert_eq!(
            parts_conflict(b"/roms/psx/Game", b"m3u", b"/roms/psx", &parts, |p| p
                == b"/roms/psx/Game"),
            Some((1, b"/roms/psx/Game".to_vec()))
        );
        assert_eq!(
            parts_conflict(b"/roms/psx/Game", b"sheet", b"/roms/psx", &parts, |p| p
                == b"/roms/psx/Game.m3u"),
            Some((2, b"Game.m3u".to_vec()))
        );
        assert_eq!(parts_own_playlist(b"m3u", &parts), Some(&b"Game.m3u"[..]));
        assert_eq!(parts_own_playlist(b"folder", &parts), None);
        assert_eq!(
            playlist_fallback_entries(b"Game", &[b"a.cue", b"b.cue"]),
            [b"Game/a.cue".to_vec(), b"Game/b.cue".to_vec()]
        );
        assert_eq!(
            loose_destination(b"/roms/psx", b"sub/Game.cue"),
            b"/roms/psx/Game.cue"
        );
        assert_eq!(
            sheet_tracks(b"/roms/psx", b"Game.m3u", &parts),
            [
                b"/roms/psx/Game (Disc 1).cue".to_vec(),
                b"/roms/psx/Game.bin".to_vec()
            ]
        );
        assert_eq!(
            playlist_folder(b"/roms/psx/Game.m3u", b"Game"),
            Some(b"/roms/psx/Game".to_vec())
        );
        assert_eq!(playlist_folder(b"/roms/psx/Game.m3u", b""), None);
        assert_eq!(
            loose_playlist_files(b"/roms/psx/Game.m3u", &parts),
            [
                b"/roms/psx/Game (Disc 1).cue".to_vec(),
                b"/roms/psx/Game.m3u".to_vec(),
                b"/roms/psx/Game.bin".to_vec()
            ]
        );
    }

    #[test]
    fn places_medias_next_to_a_rom() {
        let mut dirs = vec![Vec::new(); romm_medias::COUNT];
        dirs[romm_medias::Media::Cover as usize] = b"/cache/covers".to_vec();
        dirs[romm_medias::Media::CoverLarge as usize] = b"/cache/coverslarge".to_vec();
        dirs[romm_medias::Media::Mix as usize] = b"/cache/mixes".to_vec();
        let mut files = vec![Vec::new(); romm_medias::COUNT];
        files[romm_medias::Media::Cover as usize] = b"1.png".to_vec();
        files[romm_medias::Media::CoverLarge as usize] = b"1l.png".to_vec();
        files[romm_medias::Media::Mix as usize] = b"1-mix.png".to_vec();
        let dirs: Vec<&[u8]> = dirs.iter().map(Vec::as_slice).collect();
        let files: Vec<&[u8]> = files.iter().map(Vec::as_slice).collect();
        let exists = |path: &[u8]| {
            path == b"/cache/covers/1.png"
                || path == b"/cache/coverslarge/1l.png"
                || path == b"/cache/mixes/1-mix.png"
        };
        let save_as = |media: usize, ext: &[u8]| match media {
            x if x == romm_medias::Media::CoverLarge as usize => {
                [b"/roms/Game-image".as_slice(), ext].concat()
            }
            x if x == romm_medias::Media::Mix as usize => {
                [b"/roms/Game-mix".as_slice(), ext].concat()
            }
            _ => [b"/roms/Game-image".as_slice(), ext].concat(),
        };
        let plan = placement_plan(
            &dirs,
            &files,
            Some(romm_medias::Media::Mix as usize),
            exists,
            save_as,
        );
        assert_eq!(plan.len(), 3);
        assert!(matches!(
            &plan[0],
            PlacementAction::Remove { cached } if cached == b"/cache/covers/1.png"
        ));
        match &plan[1] {
            PlacementAction::Place(place) => {
                assert_eq!(place.media, romm_medias::Media::Mix as usize);
                assert_eq!(place.target, b"/roms/Game-mix.png");
                assert!(place.sets_metadata);
                assert!(place.is_image);
            }
            _ => panic!("expected mix"),
        }
        match &plan[2] {
            PlacementAction::Place(place) => {
                assert_eq!(place.media, romm_medias::Media::CoverLarge as usize);
                assert_eq!(place.target, b"/roms/Game-image.png");
                assert!(place.sets_metadata);
                assert!(!place.is_image);
            }
            _ => panic!("expected large cover"),
        }
    }
}
