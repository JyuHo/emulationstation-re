//! The saves and the saved states of the games of `RomM`: where the emulators put them, and the archive that the server
//! gets when a save has several files.

use crate::crc32;
use crate::md5::Md5;
use crate::numbers::to_integer;
use crate::os::OsStrExt;
use crate::path::stays_in_folder;
use crate::romm::lower_extension;
use crate::romm_sync::{Policy, Step};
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
            let path = crate::path::generic(file);
            let folder = crate::path::generic(root);
            let relative = crate::path::create_relative(&path, &folder, b"");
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

/// The slot of the battery save of a game, in the protocol of the server.
pub const BATTERY_SLOT: &[u8] = b"battery";
/// The prefix of the slots of its saved states.
pub const STATE_SLOT: &[u8] = b"state-";

/// The name of the battery slot.
pub fn battery_slot() -> &'static [u8] {
    BATTERY_SLOT
}

/// The slot of a saved state from its number or name (`auto`, `0`, `1`...).
pub fn state_slot(name: &[u8]) -> Vec<u8> {
    [STATE_SLOT, name].concat()
}

/// Whether `slot` is the battery save.
pub fn is_battery_slot(slot: &[u8]) -> bool {
    slot == BATTERY_SLOT
}

/// Whether `slot` is a saved state (`state-<number>` or another name after the prefix).
pub fn is_state_slot(slot: &[u8]) -> bool {
    slot.starts_with(STATE_SLOT)
}

/// Whether the emulator can hold a save in this slot.
pub fn can_place_slot(slot: &[u8], has_save: bool, has_states: bool) -> bool {
    if is_battery_slot(slot) {
        has_save
    } else {
        is_state_slot(slot) && has_states
    }
}

/// The slot of a state after its prefix; None if the slot is not long enough or has no prefix.
pub fn state_slot_name(slot: &[u8]) -> Option<&[u8]> {
    slot.strip_prefix(STATE_SLOT)
        .filter(|name| !name.is_empty())
}

/// The name of the battery save on the server: the file itself when there is only one file, else an archive named
/// after the game.
pub fn battery_file_name(
    first_file: &[u8],
    file_count: usize,
    is_folder: bool,
    stem: &[u8],
) -> Vec<u8> {
    if file_count == 1 && !is_folder {
        crate::path::file_name(first_file).to_vec()
    } else {
        [stem, b".zip"].concat()
    }
}

/// The shape of the local save: `SINGLE`, `MULTI` or `FOLDER`, nothing when there is no save.
pub fn local_shape(file_count: usize, is_folder: bool) -> &'static [u8] {
    match file_count {
        0 => b"",
        1 if !is_folder => b"SINGLE",
        _ if is_folder => b"FOLDER",
        _ => b"MULTI",
    }
}

/// The shape of a downloaded save, from the name of its file on the server.
pub fn download_shape(server_name: &[u8], is_folder: bool) -> &'static [u8] {
    if crate::case::lower(server_name).ends_with(b".zip") {
        if is_folder {
            b"FOLDER"
        } else {
            b"MULTI"
        }
    } else {
        b"SINGLE"
    }
}

/// The file of the state in its folder, from the patterns of `es_savestates.cfg`. Nothing when the slot has no name.
pub fn state_file(
    directory: &[u8],
    file_pattern: &[u8],
    auto_pattern: &[u8],
    rom_name: &[u8],
    slot: &[u8],
) -> Vec<u8> {
    let pattern = if slot == b"auto" {
        auto_pattern
    } else {
        file_pattern
    };
    let slot = if slot == b"auto" { b"0" } else { slot };
    let name = state_name(pattern, rom_name, slot);
    if name.is_empty() {
        Vec::new()
    } else {
        crate::path::combine(directory, &name)
    }
}

/// The file of the screenshot of a state. Without an image pattern, it is the state file with `.png`.
pub fn state_screenshot(
    directory: &[u8],
    image_pattern: &[u8],
    auto_image_pattern: &[u8],
    file_pattern: &[u8],
    auto_pattern: &[u8],
    rom_name: &[u8],
    slot: &[u8],
) -> Vec<u8> {
    let pattern = if slot == b"auto" {
        auto_image_pattern
    } else {
        image_pattern
    };
    if pattern.is_empty() {
        let mut file = state_file(directory, file_pattern, auto_pattern, rom_name, slot);
        file.extend_from_slice(b".png");
        return file;
    }
    crate::path::combine(directory, &state_name(pattern, rom_name, slot))
}

/// What the server did with an upload: 0 done, 1 refused (the server has a newer save), 2 failed.
pub fn upload_result(ok: bool, status: i32) -> u8 {
    if ok {
        0
    } else if status == 409 {
        1
    } else {
        2
    }
}

/// What to do after a refused upload: 0 nothing, 1 record a conflict, 2 download the save of the server.
/// `save_id` is the save of the server, or 0 when it does not know one.
pub fn upload_followup(policy: Policy, sent: u8, save_id: i64) -> u8 {
    if sent != 1 || save_id <= 0 {
        return 0;
    }
    match policy {
        Policy::Skip => 1,
        Policy::UseServer => 2,
        Policy::KeepLocal => 0,
    }
}

/// Whether an operation of a save changed the saved states (a state downloaded or removed).
pub fn states_changed(step: u8, slot: &[u8]) -> bool {
    step != Step::Upload as u8 && is_state_slot(slot)
}

/// The kind of summary of a synchronization: 0 saves up to date, 1 synced, 2 conflicts only.
pub fn summary_kind(completed: i32, failed: i32, conflicts: usize) -> u8 {
    if completed > 0 || failed > 0 {
        1
    } else if conflicts > 0 {
        2
    } else {
        0
    }
}

/// Whether a synchronization counts as a success.
pub fn sync_ok(completed: i32, failed: i32) -> bool {
    failed == 0 || completed > 0
}

/// The pending conflict count after a synchronization.
pub fn pending_conflicts_after(policy: Policy, previous: usize, conflicts: usize) -> usize {
    if conflicts > 0 {
        conflicts
    } else if policy != Policy::Skip {
        0
    } else {
        previous
    }
}

/// The index of the configuration of `es_savestates.cfg` to use: the exact core, else the first of the emulator.
pub fn state_config_index(
    emulator: &[u8],
    core: &[u8],
    configs: &[(&[u8], &[u8])],
) -> Option<usize> {
    if let Some(index) = configs
        .iter()
        .position(|(other_emulator, other_core)| *other_emulator == emulator && *other_core == core)
    {
        return Some(index);
    }
    configs
        .iter()
        .position(|(other_emulator, _)| *other_emulator == emulator)
}

/// The number of games that one synchronization negotiation sends (`MAX_ROMS`).
pub const MAX_ROMS: usize = 500;

/// The end of the chunk of `MAX_ROMS` games that starts at `first`.
pub fn batch_end(total: usize, first: usize) -> usize {
    total.min(first.saturating_add(MAX_ROMS))
}

/// What merging the conflicts of a chunk does: 0 nothing, 1 takes the conflict, 2 adds its count.
pub const CONFLICT_NOTHING: u8 = 0;
pub const CONFLICT_REPLACE: u8 = 1;
pub const CONFLICT_ADD: u8 = 2;

/// Merges the conflicts of a chunk into the count of the previous chunks. The first conflict keeps its details:
/// the caller copies it when this returns `CONFLICT_REPLACE`; `CONFLICT_ADD` has already updated `current`.
pub fn merge_conflicts(current: &mut i32, next: i32) -> u8 {
    if next == 0 {
        CONFLICT_NOTHING
    } else if *current == 0 {
        CONFLICT_REPLACE
    } else {
        *current = current.wrapping_add(next);
        CONFLICT_ADD
    }
}

/// Whether a game can be prepared for the synchronization: a local game with a RomM id and a layout.
pub fn can_prepare_source(is_game: bool, has_source: bool, is_remote: bool, rom_id: i32) -> bool {
    is_game && has_source && !is_remote && rom_id > 0
}

/// Whether a layout has a save or states.
pub fn layout_valid(has_save: bool, has_states: bool) -> bool {
    has_save || has_states
}

/// Whether the synchronization of the saves is enabled.
pub fn sync_enabled(sync_saves: bool, usable: bool) -> bool {
    sync_saves && usable
}

/// The bank that RomM uses for the saves of an emulator: the libretro core name, else the emulator.
pub fn bank_core<'a>(emulator: &'a [u8], core: &'a [u8]) -> &'a [u8] {
    if emulator == b"libretro" && !core.is_empty() {
        core_name(core)
    } else {
        emulator
    }
}

/// Batocera's name for that core, when it differs from the name that RomM uses.
pub fn bank_alias<'a>(emulator: &'a [u8], core: &'a [u8]) -> &'a [u8] {
    if emulator == b"libretro" && bank_core(emulator, core) != core {
        core
    } else {
        b""
    }
}

/// The emulator that the saves of a job are sent for.
pub fn emulator_of<'a>(emulator: &'a [u8], bank_core: &'a [u8]) -> &'a [u8] {
    if bank_core.is_empty() {
        emulator
    } else {
        bank_core
    }
}

/// A candidate file of a local save, with what the disk says of it.
pub struct LocalFile<'a> {
    pub path: &'a [u8],
    pub is_folder: bool,
    pub is_file: bool,
    pub size: u64,
}

/// The files of a local save, sorted: a folder save keeps its files without other tools' leftovers; the others keep
/// their regular non-empty files.
pub fn local_files(is_folder_save: bool, entries: &[LocalFile]) -> Vec<Vec<u8>> {
    let mut files: Vec<Vec<u8>> = entries
        .iter()
        .filter(|entry| {
            if is_folder_save {
                !entry.is_folder && !is_foreign_copy(crate::path::file_name(entry.path))
            } else {
                entry.is_file && entry.size > 0
            }
        })
        .map(|entry| entry.path.to_vec())
        .collect();
    files.sort_unstable();
    files
}

/// RomM's hash of the local save: the md5 of a single file, else the hash of the archive of its files.
pub fn local_hash(save_dir: &[u8], save_stem: &[u8], is_folder: bool, files: &[&[u8]]) -> String {
    if files.is_empty() {
        return String::new();
    }
    if files.len() == 1 && !is_folder {
        return md5_file(files[0]);
    }
    let root = if is_folder {
        crate::path::combine(save_dir, save_stem)
    } else {
        save_dir.to_vec()
    };
    let members = members(&root, files);
    let pairs: Vec<(&[u8], &[u8])> = members
        .iter()
        .map(|(name, path)| (name.as_slice(), path.as_slice()))
        .collect();
    zip_hash(pairs)
}

/// A file of the folder of the states, as `getDirectoryFiles` gives it.
pub struct LocalStateEntry<'a> {
    pub path: &'a [u8],
    pub hidden: bool,
    pub directory: bool,
}

/// What `es_savestates.cfg` says of the states of a layout.
pub struct StatePatterns<'a> {
    pub directory: &'a [u8],
    pub image: &'a [u8],
    pub auto_image: &'a [u8],
    pub file: &'a [u8],
    pub auto: &'a [u8],
    pub rom_name: &'a [u8],
}

/// A state kept for the synchronization.
#[derive(Debug, PartialEq, Eq)]
pub struct LocalStateFile {
    pub slot: Vec<u8>,
    pub path: Vec<u8>,
    pub screenshot: Vec<u8>,
    pub hash: String,
}

/// The states of a game in `entries`, in the order of the folder: files of its rom, with their slot, screenshot
/// and hash. The callbacks read the name of the rom from a file name, the size of a file and what exists.
pub fn local_states(
    patterns: &StatePatterns,
    entries: &[LocalStateEntry],
    mut match_slot: impl FnMut(&[u8]) -> Option<(i32, Vec<u8>)>,
    mut match_auto: impl FnMut(&[u8]) -> Option<Vec<u8>>,
    file_size: impl Fn(&[u8]) -> u64,
    exists: impl Fn(&[u8]) -> bool,
) -> Vec<LocalStateFile> {
    let mut states = Vec::new();
    for entry in entries {
        if entry.hidden || entry.directory {
            continue;
        }
        let file_name = crate::path::file_name(entry.path);
        if is_foreign_copy(file_name) {
            continue;
        }
        let (slot, rom) = if let Some((slot, rom)) = match_slot(file_name) {
            (slot.to_string(), rom)
        } else if let Some(rom) = match_auto(file_name) {
            ("auto".to_owned(), rom)
        } else {
            continue;
        };
        if rom != patterns.rom_name || file_size(entry.path) == 0 {
            continue;
        }
        let hash = md5_file(entry.path);
        let screenshot = state_screenshot(
            patterns.directory,
            patterns.image,
            patterns.auto_image,
            patterns.file,
            patterns.auto,
            patterns.rom_name,
            slot.as_bytes(),
        );
        let screenshot = if exists(&screenshot) {
            screenshot
        } else {
            let png = [entry.path, b".png"].concat();
            if exists(&png) {
                png
            } else {
                Vec::new()
            }
        };
        states.push(LocalStateFile {
            slot: slot.into_bytes(),
            path: entry.path.to_vec(),
            screenshot,
            hash,
        });
    }
    states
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

    #[test]
    fn slots_and_shapes() {
        assert!(is_battery_slot(b"battery"));
        assert!(is_state_slot(b"state-auto"));
        assert_eq!(state_slot_name(b"state-0"), Some(&b"0"[..]));
        assert_eq!(state_slot_name(b"state-"), None);
        assert_eq!(state_slot_name(b"battery"), None);
        assert!(can_place_slot(b"battery", true, false));
        assert!(!can_place_slot(b"battery", false, true));
        assert!(can_place_slot(b"state-1", false, true));
        assert!(!can_place_slot(b"state-1", true, false));
        assert!(!can_place_slot(b"other", true, true));

        assert_eq!(
            battery_file_name(b"/saves/Game.srm", 1, false, b"Game"),
            b"Game.srm"
        );
        assert_eq!(
            battery_file_name(b"/saves/Game.srm", 1, true, b"Game"),
            b"Game.zip"
        );
        assert_eq!(
            battery_file_name(b"/saves/a.srm", 2, false, b"Game"),
            b"Game.zip"
        );
        assert_eq!(local_shape(0, false), b"");
        assert_eq!(local_shape(1, false), b"SINGLE");
        assert_eq!(local_shape(1, true), b"FOLDER");
        assert_eq!(local_shape(2, false), b"MULTI");
        assert_eq!(local_shape(2, true), b"FOLDER");
        assert_eq!(download_shape(b"save.ZIP", false), b"MULTI");
        assert_eq!(download_shape(b"save.zip", true), b"FOLDER");
        assert_eq!(download_shape(b"save.srm", true), b"SINGLE");
    }

    #[test]
    fn state_paths_and_negotiation() {
        assert_eq!(
            state_file(
                b"/states",
                b"{{romfilename}}.state{{slot}}",
                b"{{romfilename}}.auto",
                b"Game",
                b"1"
            ),
            b"/states/Game.state1"
        );
        assert_eq!(
            state_file(
                b"/states",
                b"{{romfilename}}.state{{slot}}",
                b"{{romfilename}}.auto",
                b"Game",
                b"auto"
            ),
            b"/states/Game.auto"
        );
        assert_eq!(state_file(b"/states", b"", b"", b"Game", b"1"), b"");
        assert_eq!(
            state_screenshot(
                b"/states",
                b"{{romfilename}}.{{slot0}}.png",
                b"",
                b"{{romfilename}}.state{{slot}}",
                b"{{romfilename}}.auto",
                b"Game",
                b"0"
            ),
            b"/states/Game.0.png"
        );
        assert_eq!(
            state_screenshot(
                b"/states",
                b"",
                b"",
                b"{{romfilename}}.state{{slot}}",
                b"{{romfilename}}.auto",
                b"Game",
                b"auto"
            ),
            b"/states/Game.auto.png"
        );

        assert_eq!(upload_result(true, 200), 0);
        assert_eq!(upload_result(false, 409), 1);
        assert_eq!(upload_result(false, 500), 2);
        assert_eq!(upload_followup(Policy::Skip, 1, 5), 1);
        assert_eq!(upload_followup(Policy::KeepLocal, 1, 5), 0);
        assert_eq!(upload_followup(Policy::UseServer, 1, 5), 2);
        assert_eq!(upload_followup(Policy::Skip, 1, 0), 0);
        assert_eq!(upload_followup(Policy::Skip, 0, 5), 0);
        assert!(states_changed(Step::Download as u8, b"state-1"));
        assert!(!states_changed(Step::Upload as u8, b"state-1"));
        assert!(!states_changed(Step::Download as u8, b"battery"));
        assert_eq!(summary_kind(0, 0, 0), 0);
        assert_eq!(summary_kind(1, 0, 0), 1);
        assert_eq!(summary_kind(0, 1, 2), 1);
        assert_eq!(summary_kind(0, 0, 2), 2);
        assert!(sync_ok(1, 1));
        assert!(!sync_ok(0, 1));
        assert!(sync_ok(0, 0));
        assert_eq!(pending_conflicts_after(Policy::Skip, 4, 2), 2);
        assert_eq!(pending_conflicts_after(Policy::Skip, 4, 0), 4);
        assert_eq!(pending_conflicts_after(Policy::KeepLocal, 4, 0), 0);

        let configs: [(&[u8], &[u8]); 3] = [
            (b"libretro", b"genesisplusgx"),
            (b"libretro", b"snes9x"),
            (b"melonds", b""),
        ];
        assert_eq!(
            state_config_index(b"libretro", b"snes9x", &configs),
            Some(1)
        );
        assert_eq!(state_config_index(b"libretro", b"other", &configs), Some(0));
        assert_eq!(state_config_index(b"mame", b"", &configs), None);
    }

    #[test]
    fn batches_banks_and_eligibility() {
        assert_eq!(MAX_ROMS, 500);
        assert_eq!(batch_end(0, 0), 0);
        assert_eq!(batch_end(250, 0), 250);
        assert_eq!(batch_end(1200, 0), 500);
        assert_eq!(batch_end(1200, 500), 1000);
        assert_eq!(batch_end(1200, 1000), 1200);

        let mut count = 0;
        assert_eq!(merge_conflicts(&mut count, 0), CONFLICT_NOTHING);
        assert_eq!(count, 0);
        assert_eq!(merge_conflicts(&mut count, 3), CONFLICT_REPLACE);
        assert_eq!(count, 0);
        count = 3;
        assert_eq!(merge_conflicts(&mut count, 2), CONFLICT_ADD);
        assert_eq!(count, 5);
        assert_eq!(merge_conflicts(&mut count, 0), CONFLICT_NOTHING);
        assert_eq!(count, 5);

        assert!(can_prepare_source(true, true, false, 4));
        assert!(!can_prepare_source(false, true, false, 4));
        assert!(!can_prepare_source(true, false, false, 4));
        assert!(!can_prepare_source(true, true, true, 4));
        assert!(!can_prepare_source(true, true, false, 0));
        assert!(layout_valid(true, false));
        assert!(layout_valid(false, true));
        assert!(!layout_valid(false, false));
        assert!(sync_enabled(true, true));
        assert!(!sync_enabled(false, true));
        assert!(!sync_enabled(true, false));

        assert_eq!(bank_core(b"libretro", b"genesisplusgx"), b"genesis_plus_gx");
        assert_eq!(bank_core(b"libretro", b"snes9x"), b"snes9x");
        assert_eq!(bank_core(b"libretro", b""), b"libretro");
        assert_eq!(bank_core(b"duckstation", b"swanstation"), b"duckstation");
        assert_eq!(bank_alias(b"libretro", b"genesisplusgx"), b"genesisplusgx");
        assert_eq!(bank_alias(b"libretro", b"snes9x"), b"");
        assert_eq!(bank_alias(b"duckstation", b"core"), b"");
        assert_eq!(
            emulator_of(b"libretro", b"genesis_plus_gx"),
            b"genesis_plus_gx"
        );
        assert_eq!(emulator_of(b"libretro", b""), b"libretro");
    }

    #[test]
    fn local_files_hashes_and_states() {
        let folder = std::env::temp_dir().join(format!("es-local-save-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&folder);
        std::fs::create_dir_all(folder.join("save/Game")).unwrap();
        std::fs::create_dir_all(folder.join("states")).unwrap();
        std::fs::write(folder.join("save/Game/a.srm"), b"hello").unwrap();
        std::fs::write(folder.join("save/Game/b.tmp"), b"x").unwrap();
        std::fs::write(folder.join("save/Game/c.sync-conflict-1"), b"x").unwrap();
        std::fs::create_dir_all(folder.join("save/Game/sub")).unwrap();
        std::fs::write(folder.join("states/Game.state1"), b"state").unwrap();
        std::fs::write(folder.join("states/Game.state1.png"), b"png").unwrap();
        std::fs::write(folder.join("states/Game.auto"), b"auto").unwrap();
        std::fs::write(folder.join("states/Game.state2"), b"").unwrap();
        std::fs::write(folder.join("states/Other.state1"), b"other").unwrap();
        std::fs::write(folder.join("save/Game/empty.srm"), b"").unwrap();
        let path = |name: &str| {
            let joined = folder.join(name).into_os_string().into_encoded_bytes();
            crate::path::generic(&joined).into_owned()
        };
        let a = path("save/Game/a.srm");
        let sub = path("save/Game/sub");
        let b = path("save/Game/b.tmp");
        let entries = [
            LocalFile {
                path: &b,
                is_folder: false,
                is_file: true,
                size: 1,
            },
            LocalFile {
                path: &sub,
                is_folder: true,
                is_file: false,
                size: 0,
            },
            LocalFile {
                path: &a,
                is_folder: false,
                is_file: true,
                size: 5,
            },
        ];
        assert_eq!(local_files(true, &entries), [a.clone()]);
        let missing = path("save/Game/missing.srm");
        let empty = path("save/Game/empty.srm");
        let files = [
            LocalFile {
                path: &b,
                is_folder: false,
                is_file: true,
                size: 1,
            },
            LocalFile {
                path: &empty,
                is_folder: false,
                is_file: true,
                size: 0,
            },
            LocalFile {
                path: &a,
                is_folder: false,
                is_file: true,
                size: 5,
            },
            LocalFile {
                path: &missing,
                is_folder: false,
                is_file: false,
                size: 0,
            },
        ];
        assert_eq!(local_files(false, &files), [a.clone(), b.clone()]);
        let save_dir = path("save");
        assert_eq!(local_hash(&save_dir, b"Game", false, &[]), "");
        assert_eq!(
            local_hash(&save_dir, b"Game", false, &[a.as_slice()]),
            md5_file(&a)
        );
        assert_eq!(
            local_hash(&save_dir, b"Game", true, &[a.as_slice()]),
            zip_hash(vec![(&b"a.srm"[..], a.as_slice())])
        );

        let state1 = path("states/Game.state1");
        let auto = path("states/Game.auto");
        let state2 = path("states/Game.state2");
        let other = path("states/Other.state1");
        let hidden = path("states/.Game.state1");
        let entries = [
            LocalStateEntry {
                path: &state1,
                hidden: false,
                directory: false,
            },
            LocalStateEntry {
                path: &hidden,
                hidden: true,
                directory: false,
            },
            LocalStateEntry {
                path: &auto,
                hidden: false,
                directory: false,
            },
            LocalStateEntry {
                path: &state2,
                hidden: false,
                directory: false,
            },
            LocalStateEntry {
                path: &other,
                hidden: false,
                directory: false,
            },
        ];
        let patterns = StatePatterns {
            directory: &path("states"),
            image: b"",
            auto_image: b"",
            file: b"{{romfilename}}.state{{slot}}",
            auto: b"{{romfilename}}.auto",
            rom_name: b"Game",
        };
        let states = local_states(
            &patterns,
            &entries,
            |name| {
                if name == b"Game.state1" {
                    Some((1, b"Game".to_vec()))
                } else if name == b"Other.state1" {
                    Some((1, b"Other".to_vec()))
                } else if name == b"Game.state2" {
                    Some((2, b"Game".to_vec()))
                } else {
                    None
                }
            },
            |name| (name == b"Game.auto").then(|| b"Game".to_vec()),
            |path| {
                std::fs::metadata(std::ffi::OsStr::from_bytes(path)).map_or(0, |info| info.len())
            },
            |path| std::path::Path::new(std::ffi::OsStr::from_bytes(path)).exists(),
        );
        assert_eq!(states.len(), 2);
        assert_eq!(states[0].slot, b"1");
        assert_eq!(states[0].screenshot, [state1.as_slice(), b".png"].concat());
        assert_eq!(states[0].hash, md5_file(&state1));
        assert_eq!(states[1].slot, b"auto");
        assert_eq!(states[1].screenshot, b"");
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
