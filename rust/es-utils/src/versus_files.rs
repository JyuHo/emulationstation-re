//! Does the player have the files that the core needs for a game? Without them, the game does not start, or no other player
//! has the same ones. The definition has the names and the sums of these files, as the lists of the core give them.

use crate::challenge::is_name;
use crate::json_view::View;
use crate::zip::Archive;
use std::path::{Path, PathBuf};

/// The files that must be in an archive. The core finds them by their sums: their names are only for the player.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
struct List(Vec<(Vec<u8>, u32)>);

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Files {
    game: List,
    bios: Option<Bios>,
}

/// The archive of the machine, that several games share
#[derive(Clone, Debug, PartialEq, Eq)]
struct Bios {
    name: Vec<u8>,
    files: List,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Problem {
    /// The archive cannot be opened
    Damaged,
    /// Another version of the game, or not all of it: the names of what the core will not find
    Different(Vec<Vec<u8>>),
    /// The archive of the machine is absent, or is not the right one
    NoBios,
}

/// A CRC of 8 digits
pub(crate) fn read_sum(item: View) -> Option<u32> {
    let sum = std::str::from_utf8(item.text()).ok();
    let sum = sum.filter(|sum| sum.len() == 8);
    sum.and_then(|sum| u32::from_str_radix(sum, 16).ok())
}

impl List {
    fn read(list: View) -> Result<Self, String> {
        let file = |file: View| read_sum(file).map(|sum| (file.name().to_vec(), sum));
        let files: Option<_> = list.fields().map(file).collect();
        files
            .map(List)
            .ok_or_else(|| "\"files\" has a sum that is not a CRC of 8 digits".into())
    }

    fn absent(&self, archives: &[Archive]) -> Vec<Vec<u8>> {
        let has = |sum: u32| {
            let mut entries = archives.iter().flat_map(Archive::entries);
            entries.any(|entry| entry.crc == sum)
        };
        let absent = self.0.iter().filter(|(_, sum)| !has(*sum));
        absent.map(|(name, _)| name.clone()).collect()
    }
}

impl Files {
    pub(crate) fn read(root: View) -> Result<Self, String> {
        let bios = root.get("bios");
        let name = bios.field("name");
        if bios.exists() && !is_name(name) {
            return Err("the \"name\" of \"bios\" is wrong".into());
        }
        Ok(Files {
            game: List::read(root.get("files"))?,
            bios: match bios.exists() {
                true => Some(Bios {
                    name: name.to_vec(),
                    files: List::read(bios.get("files"))?,
                }),
                false => None,
            },
        })
    }

    /// The name of the archive of the machine, without extension, or nothing
    pub fn bios(&self) -> &[u8] {
        self.bios.as_ref().map_or(b"", |bios| &bios.name)
    }

    /// `folders` are the other places where the core looks for the archive of the machine. Only ZIP archives are checked.
    pub fn check(&self, game: &Path, folders: &[PathBuf]) -> Option<Problem> {
        let extension = game.extension()?;
        if !extension.eq_ignore_ascii_case("zip") {
            return None;
        }
        let Ok(archive) = Archive::open(game) else {
            return Some(Problem::Damaged);
        };
        let mut archives = vec![archive];
        let absent = self.game.absent(&archives);
        if !absent.is_empty() {
            return Some(Problem::Different(absent));
        }

        // some archives of games have the files of the machine too
        let bios = self.bios.as_ref()?;
        let name = format!("{}.zip", String::from_utf8_lossy(&bios.name));
        let folders = game
            .parent()
            .into_iter()
            .chain(folders.iter().map(PathBuf::as_path));
        archives.extend(folders.filter_map(|folder| Archive::open(&folder.join(&name)).ok()));
        let complete = bios.files.absent(&archives).is_empty();
        (!complete).then_some(Problem::NoBios)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::crc32;
    use crate::json::Json;
    use crate::romm_saves::stored_zip;

    fn read(json: &str) -> Result<Files, String> {
        Files::read(View::root(&Json::parse(json.as_bytes()).unwrap()))
    }

    fn sum(content: &[u8]) -> String {
        format!("{:08x}", crc32::update(0, content))
    }

    fn write(path: &Path, contents: &[&[u8]]) {
        let files: Vec<(&[u8], Vec<u8>)> = contents
            .iter()
            .map(|content| (*content, content.to_vec()))
            .collect();
        std::fs::write(path, stored_zip(&files).unwrap()).unwrap();
    }

    #[test]
    fn definitions() {
        assert_eq!(read("{}"), Ok(Files::default()));
        for wrong in [
            r#"{"files":{"a":"12"}}"#,
            r#"{"files":{"a":"1234567g"}}"#,
            r#"{"files":{"a":1}}"#,
            r#"{"bios":{"name":"../neogeo"}}"#,
            r#"{"bios":{"name":"neogeo","files":{"a":""}}}"#,
        ] {
            assert!(read(wrong).is_err(), "{wrong}");
        }
    }

    #[test]
    fn checks() {
        let folder = std::env::temp_dir().join(format!("es-versus-files-{}", std::process::id()));
        let other = folder.join("bios");
        std::fs::create_dir_all(&other).unwrap();
        let (game, near, far) = (
            folder.join("game.ZIP"),
            folder.join("neogeo.zip"),
            other.join("neogeo.zip"),
        );
        let files = read(&format!(
            r#"{{"files":{{"p1":"{}","c1":"{}"}},"bios":{{"name":"neogeo","files":{{"sfix":"{}"}}}}}}"#,
            sum(b"program"),
            sum(b"pictures"),
            sum(b"machine")
        ))
        .unwrap();
        assert_eq!(files.bios(), b"neogeo");
        let check = |files: &Files| files.check(&game, std::slice::from_ref(&other));

        std::fs::write(&game, b"not an archive").unwrap();
        assert_eq!(check(&files), Some(Problem::Damaged));
        assert_eq!(files.check(&folder.join("game.7z"), &[]), None);

        write(&game, &[b"program", b"other pictures"]);
        assert_eq!(
            check(&files),
            Some(Problem::Different(vec![b"c1".to_vec()]))
        );

        // what it has more does not matter
        write(&game, &[b"pictures", b"program", b"clone"]);
        assert_eq!(check(&files), Some(Problem::NoBios));
        write(&near, &[b"another machine"]);
        assert_eq!(check(&files), Some(Problem::NoBios));
        write(&far, &[b"machine"]);
        assert_eq!(check(&files), None);
        assert_eq!(files.check(&game, &[]), Some(Problem::NoBios));
        write(&near, &[b"machine"]);
        assert_eq!(files.check(&game, &[]), None);

        // all in one archive
        write(&game, &[b"pictures", b"program", b"machine"]);
        std::fs::remove_file(&near).unwrap();
        assert_eq!(files.check(&game, &[]), None);
        assert_eq!(check(&Files::default()), None);
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
