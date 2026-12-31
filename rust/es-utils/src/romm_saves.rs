//! The saves and the saved states of the games of `RomM`: where the emulators put them, and the archive that the server
//! gets when a save has several files.

use crate::crc32;
use crate::md5::Md5;
use crate::numbers::to_integer;
use crate::os::OsStrExt;
use crate::path::stays_in_folder;
use crate::romm::lower_extension;
use crate::state_names::replace_slot;
use crate::text::{replace, until_zero};
use std::ffi::OsStr;
use std::fs;
use std::path::Path;

/// Where an emulator puts its saves, with the name of the game
pub struct Rule {
    /// In the folder of the saves, with `{{system}}`
    pub folder: &'static str,
    pub extensions: &'static [&'static str],
    /// The save is a folder with the name of the game
    pub is_folder: bool,
}

const RETROARCH: Rule = Rule {
    folder: "{{system}}",
    extensions: &[
        ".srm", ".sav", ".rtc", ".dsv", ".eep", ".sra", ".fla", ".mpk", ".mcr", ".brm", ".bkr",
        ".bcr",
    ],
    is_folder: false,
};

pub fn rule(emulator: &[u8]) -> Option<Rule> {
    match emulator {
        b"libretro" | b"retroarch" => Some(RETROARCH),
        b"melonds" => Some(Rule {
            folder: "nds",
            extensions: &[".sav"],
            is_folder: false,
        }),
        b"mame" => Some(Rule {
            folder: "mame/nvram",
            extensions: &[],
            is_folder: true,
        }),
        _ => None,
    }
}

/// The name that the web player gives to a core that Batocera renamed. Other builds, such as `genesisplusgx-wide`, keep
/// their name.
pub fn core_name(core: &[u8]) -> &[u8] {
    match core {
        b"genesisplusgx" => b"genesis_plus_gx",
        b"mupen64plus-next" => b"mupen64plus_next",
        b"pce" => b"mednafen_pce",
        b"pce_fast" => b"mednafen_pce_fast",
        b"pcfx" => b"mednafen_pcfx",
        b"vb" => b"mednafen_vb",
        b"beetle-saturn" => b"mednafen_saturn_hw",
        b"mame078plus" => b"mame2003_plus",
        b"imame4all" => b"mame2000",
        b"fbalpha" => b"fbalpha2012",
        b"pocketsnes" => b"snes9x2002",
        b"snes9x_next" => b"snes9x2010",
        b"vba-m" => b"vbam",
        b"bsnes_hd" => b"bsnes_hd_beta",
        _ => core,
    }
}

pub fn replaced(text: &[u8], what: &str, with: &[u8]) -> Vec<u8> {
    let mut result = Vec::new();
    let add = |piece: &[u8]| result.extend_from_slice(piece);
    replace(text, what.as_bytes(), until_zero(with), add);
    result
}

/// The name of a saved state, from its pattern in `es_savestates.cfg`
pub fn state_name(pattern: &[u8], game: &[u8], slot: &[u8]) -> Vec<u8> {
    let name = replaced(pattern, "{{romfilename}}", game);
    replace_slot(&name, Some(to_integer(slot)))
}

/// The save of a game on the disk
pub struct Save<'a> {
    /// The name of its files, or of its folder
    pub stem: &'a [u8],
    pub extensions: Vec<&'a [u8]>,
    pub is_folder: bool,
}

impl Save<'_> {
    fn known_extension(&self, name: &[u8]) -> Option<Vec<u8>> {
        let extension = lower_extension(name);
        let is_known = self.extensions.contains(&extension.as_slice());
        is_known.then_some(extension)
    }

    /// The file for a save that the server has in one file. Nothing if this emulator has no such file.
    pub fn single(&self, server_name: &[u8]) -> Option<Vec<u8>> {
        let known = self.known_extension(server_name);
        let known = known.filter(|_| !self.is_folder);
        let first = || Some(self.extensions.first()?.to_vec());
        let extension = known.or_else(first).filter(|text| !text.is_empty())?;
        Some([self.stem, &extension].concat())
    }

    /// The file for an item of an archive, in the folder of the save. Nothing for what is not a file of this save, or
    /// would leave this folder.
    pub fn member(&self, name: &[u8]) -> Option<Vec<u8>> {
        if name.is_empty() || name.ends_with(b"/") {
            return None;
        }
        if !self.is_folder {
            // named after this game, whatever its name was
            let extension = self.known_extension(name)?;
            return Some([self.stem, &extension].concat());
        }
        let is_safe = !name.starts_with(b"/") && !name.contains(&b'\\') && !name.contains(&0);
        (is_safe && stays_in_folder(name)).then(|| name.to_vec())
    }
}

fn put(out: &mut Vec<u8>, numbers: &[u16]) {
    for number in numbers {
        out.extend_from_slice(&number.to_le_bytes());
    }
}

fn put_long(out: &mut Vec<u8>, number: u32) {
    out.extend_from_slice(&number.to_le_bytes());
}

/// An archive without compression of files, given by name and content. The same files always give the same archive: they
/// are sorted, and their date is always the same. Nothing if it would be too large for the format.
pub fn stored_zip(files: &[(&[u8], Vec<u8>)]) -> Option<Vec<u8>> {
    const UTF8: u16 = 0x0800;
    const FIRST_DAY: u16 = (1 << 5) | 1; // of 1980
    let mut out = Vec::new();
    let mut list = Vec::new();
    for (name, data) in files {
        let start = u32::try_from(out.len()).ok()?;
        let size = u32::try_from(data.len()).ok()?;
        // the part that the header of the file and the list have in common
        let mut common = Vec::new();
        put(&mut common, &[20, UTF8, 0, 0, FIRST_DAY]);
        put_long(&mut common, crc32::update(0, data));
        put_long(&mut common, size);
        put_long(&mut common, size);
        put(&mut common, &[u16::try_from(name.len()).ok()?, 0]);

        out.extend_from_slice(b"PK\x03\x04");
        out.extend_from_slice(&common);
        out.extend_from_slice(name);
        out.extend_from_slice(data);

        list.extend_from_slice(b"PK\x01\x02");
        put(&mut list, &[20]);
        list.extend_from_slice(&common);
        put(&mut list, &[0, 0, 0]);
        put_long(&mut list, 0);
        put_long(&mut list, start);
        list.extend_from_slice(name);
    }
    let start = u32::try_from(out.len()).ok()?;
    let count = u16::try_from(files.len()).ok()?;
    out.extend_from_slice(&list);
    out.extend_from_slice(b"PK\x05\x06");
    put(&mut out, &[0, 0, count, count]);
    put_long(&mut out, u32::try_from(list.len()).ok()?);
    put_long(&mut out, start);
    put(&mut out, &[0]);
    Some(out)
}

/// The archive of the files of a save, given by name and path. Nothing if one cannot be read: the server would get an
/// empty save.
pub fn pack(mut files: Vec<(&[u8], &Path)>) -> Option<Vec<u8>> {
    files.sort_unstable();
    let read = |(name, path)| Some((name, fs::read(path).ok()?));
    let files: Option<Vec<_>> = files.into_iter().map(read).collect();
    stored_zip(&files?)
}

/// A leftover of another sync tool or of an interrupted write.
pub fn is_foreign_copy(name: &[u8]) -> bool {
    name.windows(b".sync-conflict-".len())
        .any(|part| part == b".sync-conflict-")
        || name.ends_with(b".tmp")
        || name.ends_with(b".romm-part")
}

/// The files of a save, with the path they have inside its archive.
pub fn members(root: &[u8], files: &[&[u8]]) -> Vec<(Vec<u8>, Vec<u8>)> {
    files
        .iter()
        .map(|file| {
            let relative = crate::path::create_relative(file, root, b"");
            let relative = relative.as_ref();
            let relative = relative.strip_prefix(&b"./"[..]).unwrap_or(relative);
            (relative.to_vec(), file.to_vec())
        })
        .collect()
}

fn md5_file(path: &[u8]) -> String {
    Md5::of_file(Path::new(OsStr::from_bytes(path)))
        .map(|digest| crate::hex(&digest))
        .unwrap_or_default()
}

/// RomM's hash of an archive: the md5 of its `name:md5` lines, sorted by name.
pub fn zip_hash(mut members: Vec<(&[u8], &[u8])>) -> String {
    members.sort_unstable();
    let mut lines = Vec::new();
    for (index, (name, path)) in members.iter().enumerate() {
        if index > 0 {
            lines.push(b'\n');
        }
        lines.extend_from_slice(name);
        lines.push(b':');
        lines.extend_from_slice(md5_file(path).as_bytes());
    }
    let mut md5 = Md5::new();
    md5.update(&lines);
    crate::hex(&md5.digest())
}

/// The JSON that closes a save synchronization session, with the counts of its operations.
pub fn session_complete_body(completed: i32, failed: i32) -> Vec<u8> {
    format!(r#"{{"operations_completed":{completed},"operations_failed":{failed}}}"#).into_bytes()
}

/// The hash that tells whether a save changed: its files and the hashes of its states.
pub fn fingerprint(save_hash: &[u8], states: &[(&[u8], &[u8])]) -> String {
    let mut content = b"save:".to_vec();
    content.extend_from_slice(save_hash);
    for (slot, hash) in states {
        content.push(b'|');
        content.extend_from_slice(slot);
        content.push(b':');
        content.extend_from_slice(hash);
    }
    let mut md5 = Md5::new();
    md5.update(&content);
    crate::hex(&md5.digest())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn names_of_the_states() {
        let name = |pattern: &str, slot: &str| {
            String::from_utf8(state_name(pattern.as_bytes(), b"Game", slot.as_bytes())).unwrap()
        };
        assert_eq!(name("{{romfilename}}.state{{slot}}", "0"), "Game.state");
        assert_eq!(name("{{romfilename}}.state{{slot}}", "3"), "Game.state3");
        assert_eq!(name("{{romfilename}}_{{slot00}}.p2s", "3"), "Game_03.p2s");
        assert_eq!(name("{{slot0}}-{{slot2d}}", "12"), "12-12");
    }

    #[test]
    fn files_of_a_save() {
        let mut save = Save {
            stem: b"Game...",
            extensions: vec![b".srm", b".rtc"],
            is_folder: false,
        };
        assert_eq!(save.single(b"x.RTC").unwrap(), b"Game....rtc");
        assert_eq!(save.single(b"x.zip").unwrap(), b"Game....srm");
        assert_eq!(save.member(b"Game....srm").unwrap(), b"Game....srm");
        assert_eq!(save.member(b"../../x.srm").unwrap(), b"Game....srm");
        assert_eq!(save.member(b"x.zip"), None);
        save.is_folder = true;
        assert_eq!(save.member(b"a/b..c").unwrap(), b"a/b..c");
        for name in ["", "a/", "/a", "../a", "a/../../b", "a\\b", "..", "a\0"] {
            assert_eq!(save.member(name.as_bytes()), None, "{name}");
        }
        save.extensions.clear();
        assert_eq!(save.single(b"x.srm"), None);
    }

    #[test]
    fn archives_and_fingerprints() {
        assert!(is_foreign_copy(b"Game.sync-conflict-1.srm"));
        assert!(is_foreign_copy(b"Game.tmp"));
        assert!(is_foreign_copy(b"Game.romm-part"));
        assert!(!is_foreign_copy(b"Game.srm"));

        let files: Vec<&[u8]> = vec![b"/save/Game.srm", b"/save/sub/a.bin", b"/other/x"];
        let found = members(b"/save", &files);
        assert_eq!(found[0].0, b"Game.srm");
        assert_eq!(found[1].0, b"sub/a.bin");
        assert_eq!(found[2].0, b"/other/x");
        assert_eq!(found[0].1, b"/save/Game.srm");

        let folder = std::env::temp_dir().join(format!("es-save-hash-{}", std::process::id()));
        std::fs::create_dir_all(folder.join("sub")).unwrap();
        std::fs::write(folder.join("a.txt"), b"hello").unwrap();
        std::fs::write(folder.join("sub/b.txt"), b"world").unwrap();
        let a = folder.join("a.txt");
        let b = folder.join("sub/b.txt");
        let paths: Vec<Vec<u8>> = vec![
            b.as_os_str().as_bytes().to_vec(),
            a.as_os_str().as_bytes().to_vec(),
        ];
        let members = vec![
            (&b"sub/b.txt"[..], &paths[0][..]),
            (&b"a.txt"[..], &paths[1][..]),
        ];
        assert_eq!(zip_hash(members), "2148fa46ea706a663ca94fe7de653b56");
        assert_eq!(
            zip_hash(vec![(b"a.txt", &b"/nonexistent"[..])]),
            md5_of_lines(b"a.txt:")
        );
        std::fs::remove_dir_all(&folder).unwrap();

        assert_eq!(
            fingerprint(b"abc", &[(b"0", b"hash0"), (b"auto", b"hashA")]),
            "388cbda0078f506a2803f72ffab70cd9"
        );
        assert_eq!(
            session_complete_body(3, 1),
            br#"{"operations_completed":3,"operations_failed":1}"#
        );
    }

    fn md5_of_lines(lines: &[u8]) -> String {
        let mut md5 = Md5::new();
        md5.update(lines);
        crate::hex(&md5.digest())
    }
}
