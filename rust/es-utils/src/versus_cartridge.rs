//! The game of a console is one file, and the players do not all give it the same name: ES knows it by its content.

use crate::crc32;
use crate::json_view::View;
use crate::versus_files::read_sum;
use crate::versus_room::{content_sum, short};
use crate::zip::Archive;
use std::path::Path;

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Cartridge {
    /// As the lists of games write it: only for the player
    pub name: Vec<u8>,
    size: u64,
    crc: u32,
}

impl Cartridge {
    /// Nothing for a game of an arcade machine, that is an archive with a fixed name
    pub(crate) fn read(item: View) -> Result<Option<Self>, String> {
        if !item.exists() {
            return Ok(None);
        }
        let cartridge = Cartridge {
            name: item.field("name").to_vec(),
            size: item.get("size").integer().unwrap_or(0),
            crc: read_sum(item.get("crc")).unwrap_or(0),
        };
        if cartridge.name.is_empty() || cartridge.size == 0 || cartridge.crc == 0 {
            return Err("\"cartridge\" needs a \"name\", a \"size\" and a \"crc\"".into());
        }
        Ok(Some(cartridge))
    }

    /// In the file itself, or in an archive. A file is only read when it has the right size: a player can have thousands.
    pub fn is_in(&self, game: &Path) -> bool {
        if let Ok(archive) = Archive::open(game) {
            let mut entries = archive.entries().iter();
            return entries.any(|entry| (entry.crc, entry.size) == (self.crc, self.size));
        }
        let size = game.metadata().map_or(0, |data| data.len());
        size == self.size && crc32::of_file(game).is_ok_and(|(crc, _)| crc == self.crc)
    }

    /// Does the host of a match have this game? See [`crate::versus_room::Prints`]
    pub fn has_print(&self, print: u16) -> bool {
        short(content_sum(&mut [(self.crc, self.size)])) == print
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::Json;
    use crate::romm_saves::stored_zip;
    use crate::versus_room::Prints;

    fn read(json: &str) -> Result<Option<Cartridge>, String> {
        let json = Json::parse(json.as_bytes()).unwrap();
        Cartridge::read(View::root(&json).get("cartridge"))
    }

    #[test]
    fn definitions() {
        assert_eq!(read("{}"), Ok(None));
        for wrong in [
            r#"{"size":9,"crc":"cbf43926"}"#,
            r#"{"name":"a","crc":"cbf43926"}"#,
            r#"{"name":"a","size":9,"crc":"cbf439"}"#,
        ] {
            assert!(
                read(&format!(r#"{{"cartridge":{wrong}}}"#)).is_err(),
                "{wrong}"
            );
        }
    }

    #[test]
    fn known_by_its_content() {
        let game = read(r#"{"cartridge":{"name":"Game (World).md","size":9,"crc":"cbf43926"}}"#);
        let game = game.unwrap().unwrap();
        let folder = std::env::temp_dir().join(format!("es-cartridge-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let (file, archive) = (folder.join("my game.bin"), folder.join("other name.zip"));
        assert!(!game.is_in(&file));

        std::fs::write(&file, b"123456789").unwrap();
        let zip = stored_zip(&[(&b"g.md"[..], b"123456789".to_vec())]).unwrap();
        std::fs::write(&archive, zip).unwrap();
        for path in [&file, &archive] {
            assert!(game.is_in(path));
            // in an archive or not, two players can meet
            let prints = Prints::of_files(path, &file).unwrap();
            assert!(game.has_print(prints.game));
            assert!(!game.has_print(!prints.game));
        }

        std::fs::write(&file, b"123456780").unwrap();
        assert!(!game.is_in(&file));
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
