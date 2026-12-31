//! The requests and files of the downloads of a `RomM` server.

use crate::http;
use crate::path;
use crate::romm;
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
}
