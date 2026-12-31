//! The media that a `RomM` server says it stores for a page of games (`GET /api/roms/media`).

use crate::json_view::View;
use crate::romm;

/// The stored media of the games: rom id, resource path without its query, size in bytes.
pub fn read(items: View) -> Vec<(i32, Vec<u8>, i64)> {
    let mut stored = Vec::new();
    for game in items.items() {
        let rom = game.get("rom_id").whole();
        let rom = rom.and_then(|rom| i32::try_from(rom).ok()).unwrap_or(0);
        let media = game.get("media");
        if !media.is_array() {
            continue;
        }
        for file in media.items() {
            let path = romm::resource_key(file.field("path")).to_vec();
            let size = file.get("size_bytes").whole().unwrap_or(0);
            stored.push((rom, path, size));
        }
    }
    stored
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::Json;

    #[test]
    fn games_and_their_media() {
        let json = Json::parse(
            br#"{"items":[
                {"rom_id": 7, "media": [
                    {"path": "/assets/romm/resources/a.png?ts=1", "size_bytes": 5},
                    {"path": "/api/roms/1/content/x", "size_bytes": "bad"},
                    {"path": 3, "size_bytes": 2.9}
                ]},
                {"rom_id": 0, "media": [{"path": "b", "size_bytes": 1}]},
                {"rom_id": 99999999999, "media": []},
                {"rom_id": 9, "media": null},
                {"rom_id": 8},
                5
            ]}"#,
        )
        .unwrap();
        let stored = read(View::root(&json).get("items"));
        assert_eq!(
            stored,
            [
                (7, b"a.png".to_vec(), 5),
                (7, b"api/roms/1/content/x".to_vec(), 0),
                (7, b"".to_vec(), 2),
                (0, b"b".to_vec(), 1),
            ]
        );
        assert!(read(View::root(&json).get("missing")).is_empty());
    }
}
