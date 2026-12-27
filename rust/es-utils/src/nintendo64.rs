//! The names that Mupen64Plus gives to the saved states of a Nintendo 64 game: they come from the cartridge, and from
//! the list of games of the emulator.

use crate::game_id::{is_space, read_at};
use crate::md5::Md5;
use std::collections::{BTreeMap, HashMap};
use std::fs::{self, File};
use std::io::{self, Read};
use std::path::{Path, PathBuf};
use std::time::SystemTime;

/// How many bytes are in the wrong order together, from the start of the cartridge: 1 when all are right
fn swapped(start: [u8; 4]) -> Option<usize> {
    match start {
        [0x80, 0x37, 0x12, 0x40] => Some(1),
        [0x37, 0x80, 0x40, 0x12] => Some(2),
        [0x40, 0x12, 0x37, 0x80] => Some(4),
        _ => None,
    }
}

/// Puts the bytes in the order of the console
fn set_order(data: &mut [u8], swapped: usize) {
    for group in data.chunks_exact_mut(swapped) {
        group.reverse();
    }
}

struct Header {
    name: Vec<u8>,
    /// Both checksums, as in the list of games
    crc: Vec<u8>,
}

fn read_header(file: &File) -> io::Result<Option<Header>> {
    let mut data: [u8; 0x40] = read_at(file, 0)?;
    let Some(swapped) = swapped([data[0], data[1], data[2], data[3]]) else {
        return Ok(None);
    };
    set_order(&mut data, swapped);
    let name = &data[0x20..0x34];
    let end = name.iter().rposition(|byte| !b" \0".contains(byte));
    let hex = |bytes: &[u8]| crate::hex(bytes).to_ascii_uppercase();
    let crc = format!("{} {}", hex(&data[0x10..0x14]), hex(&data[0x14..0x18]));
    Ok(end.map(|end| Header {
        name: name[..=end].to_vec(),
        crc: crc.into_bytes(),
    }))
}

/// The hash of the cartridge in the order of the console, in uppercase
fn md5(file: &File) -> io::Result<Vec<u8>> {
    let swapped = swapped(read_at(file, 0)?).unwrap_or(1);
    let mut md5 = Md5::new();
    let mut piece = Vec::new();
    loop {
        piece.clear();
        file.take(64 * 1024).read_to_end(&mut piece)?;
        if piece.is_empty() {
            return Ok(crate::hex(&md5.digest()).to_ascii_uppercase().into_bytes());
        }
        set_order(&mut piece, swapped);
        md5.update(&piece);
    }
}

#[derive(Default)]
struct Game {
    name: Vec<u8>,
    crc: Vec<u8>,
    /// The hash of the game that has its name
    reference: Vec<u8>,
}

/// `mupen64plus.ini`, by hash
#[derive(Default)]
struct Games {
    games: BTreeMap<Vec<u8>, Game>,
    /// None when several games have the same
    by_crc: HashMap<Vec<u8>, Option<Vec<u8>>>,
}

fn trim(mut text: &[u8]) -> &[u8] {
    while let [first, rest @ ..] = text {
        if !is_space(*first) {
            break;
        }
        text = rest;
    }
    while let [rest @ .., last] = text {
        if !is_space(*last) {
            break;
        }
        text = rest;
    }
    text
}

impl Games {
    fn parse(text: &[u8]) -> Self {
        let mut games: BTreeMap<Vec<u8>, Game> = BTreeMap::new();
        let mut current = None;
        for line in text.split(|&byte| byte == b'\n').map(trim) {
            match line {
                [] | [b';' | b'#', ..] => {}
                [b'[', md5 @ .., b']'] => {
                    let md5 = trim(md5).to_ascii_uppercase();
                    current = (md5.len() == 32).then_some(md5);
                    if let Some(md5) = &current {
                        games.entry(md5.clone()).or_default();
                    }
                }
                _ => {
                    let equal = line.iter().position(|&byte| byte == b'=');
                    let game = current.as_ref().and_then(|md5| games.get_mut(md5));
                    if let (Some(equal), Some(game)) = (equal, game) {
                        let value = trim(&line[equal + 1..]);
                        match &trim(&line[..equal]).to_ascii_uppercase()[..] {
                            b"GOODNAME" => game.name = value.to_vec(),
                            b"CRC" => game.crc = value.to_ascii_uppercase(),
                            b"REFMD5" => game.reference = value.to_ascii_uppercase(),
                            _ => {}
                        }
                    }
                }
            }
        }
        let mut by_crc = HashMap::new();
        for (md5, game) in games.iter().filter(|(_, game)| !game.crc.is_empty()) {
            by_crc
                .entry(game.crc.clone())
                .and_modify(|other| *other = None)
                .or_insert_with(|| Some(md5.clone()));
        }
        let mut games = Self { games, by_crc };
        games.follow_references();
        games
    }

    /// A reference can go to another one: a few rounds are enough for the list of the emulator
    fn follow_references(&mut self) {
        for _ in 0..3 {
            let unnamed = self.games.iter().filter(|(_, game)| game.name.is_empty());
            let unnamed: Vec<_> = unnamed.map(|(md5, _)| md5.clone()).collect();
            for md5 in unnamed {
                let other = self.games.get(&self.games[&md5].reference);
                let name = other.map(|other| other.name.clone()).unwrap_or_default();
                if let Some(game) = self.games.get_mut(&md5) {
                    game.name = name;
                }
            }
        }
    }

    fn name(&self, md5: &[u8]) -> &[u8] {
        self.games.get(md5).map_or(&[], |game| &game.name)
    }

    fn md5(&self, crc: &[u8]) -> Option<&Vec<u8>> {
        self.by_crc.get(crc)?.as_ref()
    }
}

/// Changes when the file does
type Stamp = (u64, Option<SystemTime>);

fn stamp(path: &Path) -> Stamp {
    let data = fs::metadata(path);
    data.map_or((0, None), |data| (data.len(), data.modified().ok()))
}

/// What the names are made of. Empty when the file is not a cartridge.
#[derive(Clone, Default)]
pub struct Names {
    /// In the cartridge
    pub header: Vec<u8>,
    /// In the list of the emulator
    pub good: Vec<u8>,
    md5: Vec<u8>,
}

impl Names {
    /// The start of the names of the states: the good name, then the start of the hash
    pub fn state_prefix(&self) -> Vec<u8> {
        let good = &self.good[..self.good.len().min(32)];
        let md5 = self.md5.get(..8);
        md5.map_or_else(Vec::new, |md5| [good, md5].join(&b'-'))
    }
}

/// The names of the games that were asked for, and the list of the emulator
#[derive(Default)]
pub struct Library {
    /// Where the list is, usually the folder of the BIOS
    folder: PathBuf,
    games: Games,
    /// The file that `games` comes from
    source: Option<(PathBuf, Stamp)>,
    names: HashMap<PathBuf, (Stamp, Names)>,
}

impl Library {
    pub fn set_folder(&mut self, folder: &Path) {
        if folder != self.folder {
            *self = Self {
                folder: folder.to_path_buf(),
                ..Self::default()
            };
        }
    }

    /// Reads the list again when it has changed
    fn load(&mut self) {
        if self.folder.as_os_str().is_empty() {
            return;
        }
        let files = [
            "Mupen64plus/mupen64plus.ini",
            "mupen64plus/mupen64plus.ini",
            "mupen64plus.ini",
        ];
        let mut files = files.iter().map(|file| self.folder.join(file));
        let Some(file) = files.find(|file| file.is_file()) else {
            return;
        };
        let source = Some((file.clone(), stamp(&file)));
        if source != self.source {
            self.games = Games::parse(&fs::read(file).unwrap_or_default());
            self.source = source;
        }
    }

    fn read(&mut self, path: &Path) -> io::Result<Option<Names>> {
        let file = File::open(path)?;
        let Some(header) = read_header(&file)? else {
            return Ok(None);
        };
        self.load();
        let known = self.games.md5(&header.crc).cloned();
        let md5 = known.or_else(|| md5(&file).ok()).unwrap_or_default();
        let mut good = self.games.name(&md5).to_vec();
        if good.is_empty() {
            good = [&header.name[..], b" (unknown rom)"].concat();
        }
        Ok(Some(Names {
            header: header.name,
            good,
            md5,
        }))
    }

    /// The names of a game. Its file is only read again when it has changed.
    pub fn names(&mut self, path: &Path) -> Names {
        let now = stamp(path);
        if let Some((_, names)) = self.names.get(path).filter(|(then, _)| *then == now) {
            return names.clone();
        }
        let names = self.read(path).ok().flatten().unwrap_or_default();
        self.names.insert(path.to_path_buf(), (now, names.clone()));
        names
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const MD5: &str = "2B3873BAF8ACF06F44B6037A6D6A40C0";
    const COPY: &str = "11111111111111111111111111111111";

    #[test]
    fn list_of_the_games() {
        let text = format!(
            "[{MD5}]\nGoodName=Test Game (U) [!]\nCRC=AABBCCDD 11223344\n\n\
             [{COPY}]\nCRC=01020304 05060708\nRefMD5={MD5}\n\n\
             [99999999999999999999999999999999]\nGoodName=Same checksum\nCRC=AABBCCDD 11223344\n"
        );
        let games = Games::parse(text.as_bytes());
        assert_eq!(games.name(MD5.as_bytes()), b"Test Game (U) [!]");
        assert_eq!(games.name(COPY.as_bytes()), b"Test Game (U) [!]");
        assert_eq!(games.name(b"FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF"), b"");
        assert_eq!(games.md5(b"AABBCCDD 11223344"), None);
        let copy = games.md5(b"01020304 05060708");
        assert_eq!(copy.map(Vec::as_slice), Some(COPY.as_bytes()));
        let lower = Games::parse(format!("[{}]\ngoodname = a", MD5.to_lowercase()).as_bytes());
        assert_eq!(lower.name(MD5.as_bytes()), b"a");
    }

    #[test]
    fn order_of_the_bytes() {
        let mut data = [0x40, 0x12, 0x37, 0x80, 1, 2];
        set_order(&mut data, 4);
        assert_eq!(data, [0x80, 0x37, 0x12, 0x40, 1, 2]);
        assert_eq!(swapped([0x37, 0x80, 0x40, 0x12]), Some(2));
        assert_eq!(swapped([0; 4]), None);
    }
}
