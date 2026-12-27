//! A match with a friend: the host gives a short code. Through the server, it gives the room (`versus_tunnel.rs`). On the
//! same network, its first half is in the name of the host, that everybody can see there, and the whole code is the password
//! of the match.

use crate::crc32;
use crate::md5::Md5;
use crate::zip::Archive;
use std::fs::File;
use std::io::{self, Read};
use std::path::Path;

/// The letters that look like a digit are not used, nor U
const LETTERS: &[u8; 32] = b"0123456789ABCDEFGHJKMNPQRSTVWXYZ";
const HALF: usize = 4;
/// What `RetroArch` keeps of the name of a player
const NICK: usize = 31;

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Code([u8; 2 * HALF]);

/// Letters taken at random by the system
pub(crate) fn random_letters<const N: usize>() -> io::Result<[u8; N]> {
    let mut bytes = [0; N];
    File::open("/dev/urandom")?.read_exact(&mut bytes)?;
    Ok(to_letters(bytes))
}

pub(crate) fn to_letters<const N: usize>(bytes: [u8; N]) -> [u8; N] {
    bytes.map(|byte| LETTERS[usize::from(byte) % LETTERS.len()])
}

/// What a player typed: spaces, dashes and small letters are accepted, and O, I and L are the digits they look like.
pub(crate) fn read_letters<const N: usize>(text: &[u8]) -> Option<[u8; N]> {
    let letters = text.iter().filter(|byte| !matches!(byte, b' ' | b'-'));
    let letters: Vec<u8> = letters
        .map(|byte| match byte.to_ascii_uppercase() {
            b'O' => b'0',
            b'I' | b'L' => b'1',
            other => other,
        })
        .collect();
    let right = letters.iter().all(|letter| LETTERS.contains(letter));
    letters.try_into().ok().filter(|_| right)
}

impl Code {
    pub fn random() -> io::Result<Self> {
        random_letters().map(Code)
    }

    pub fn read(text: &[u8]) -> Option<Self> {
        read_letters(text).map(Code)
    }

    /// As it is shown: `7K3F-9QMT`
    pub fn text(&self) -> Vec<u8> {
        [&self.0[..HALF], b"-", &self.0[HALF..]].concat()
    }

    pub fn password(&self) -> &[u8] {
        &self.0
    }

    fn room(&self) -> &[u8] {
        &self.0[..HALF]
    }
}

/// Short sums, to see that both players have the same files before the game starts
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Prints {
    pub game: u16,
    pub core: u16,
}

pub(crate) fn short(sum: [u8; 16]) -> u16 {
    u16::from_be_bytes([sum[0], sum[1]])
}

impl Prints {
    pub fn of_files(game: &Path, core: &Path) -> io::Result<Self> {
        let (game, core) = file_sums(game, core)?;
        Ok(Prints {
            game: short(game),
            core: short(core),
        })
    }
}

/// The whole sums of the game and of the core
pub fn file_sums(game: &Path, core: &Path) -> io::Result<([u8; 16], [u8; 16])> {
    Ok((game_sum(game)?, Md5::of_file(core)?))
}

/// What the file has inside: the same files can be compressed in another way, be in another order, or not be in an archive.
fn game_sum(path: &Path) -> io::Result<[u8; 16]> {
    let Ok(archive) = Archive::open(path) else {
        return Ok(content_sum(&mut [crc32::of_file(path)?]));
    };
    let files = archive.entries().iter().filter(|entry| entry.size > 0);
    let mut files: Vec<(u32, u64)> = files.map(|entry| (entry.crc, entry.size)).collect();
    Ok(content_sum(&mut files))
}

/// The CRC and the size of each file
pub(crate) fn content_sum(files: &mut [(u32, u64)]) -> [u8; 16] {
    files.sort_unstable();
    let mut sum = Md5::default();
    for (crc, size) in files {
        sum.update(&crc.to_be_bytes());
        sum.update(&size.to_be_bytes());
    }
    sum.digest()
}

/// The name of the host on the local network: `Player #7K3F1a2b3c4d`
pub fn host_name(player: &[u8], code: &Code, prints: Prints) -> Vec<u8> {
    let end = format!("{:04x}{:04x}", prints.game, prints.core);
    let end = [b" #", code.room(), end.as_bytes()].concat();
    let mut name = player_name(player, NICK - end.len());
    name.extend(end);
    name
}

/// Without what a configuration file or `RetroArch` would not keep, and not cut inside a letter
pub fn player_name(player: &[u8], length: usize) -> Vec<u8> {
    let text = String::from_utf8_lossy(player);
    let mut name = String::new();
    for letter in text
        .trim()
        .chars()
        .filter(|letter| !letter.is_control() && *letter != '"')
    {
        if name.len() + letter.len_utf8() > length {
            break;
        }
        name.push(letter);
    }
    if name.is_empty() {
        name.push_str("Player");
    }
    name.into_bytes()
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Room {
    pub host: Vec<u8>,
    /// The name of its file, without extension
    pub game: Vec<u8>,
    pub address: Vec<u8>,
    pub port: u16,
    pub prints: Prints,
}

/// The parts of `Player #7K3F1a2b3c4d`
fn read_host(name: &[u8]) -> Option<(&[u8], &[u8], Prints)> {
    let mark = name.iter().rposition(|byte| *byte == b'#')?;
    let (room, prints) = name[mark + 1..].split_at_checked(HALF)?;
    let prints = std::str::from_utf8(prints)
        .ok()
        .filter(|text| text.len() == 8)?;
    let number = |text: Option<&str>| u16::from_str_radix(text?, 16).ok();
    let prints = Prints {
        game: number(prints.get(..4))?,
        core: number(prints.get(4..))?,
    };
    Some((name[..mark].trim_ascii_end(), room, prints))
}

/// These go to the command line: they must not be an option, nor anything else
fn is_plain(text: &[u8], others: &[u8]) -> bool {
    let right = |byte: &u8| byte.is_ascii_alphanumeric() || others.contains(byte);
    text.first().is_some_and(|first| *first != b'-') && text.iter().all(right)
}

impl Room {
    /// Nothing when it is not the match of this code, or when a part is wrong
    pub fn read(name: &[u8], game: &[u8], address: &[u8], port: u16, code: &Code) -> Option<Self> {
        let (host, room, prints) = read_host(name)?;
        let right = room == code.room() && port != 0 && is_plain(address, b".:-");
        right.then(|| Room {
            host: host.to_vec(),
            game: game.to_vec(),
            address: address.to_vec(),
            port,
            prints,
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const PRINTS: Prints = Prints {
        game: 0x0a2b,
        core: 0xfffe,
    };

    fn code() -> Code {
        Code::read(b"7K3F-9QMT").unwrap()
    }

    fn look(name: &str, address: &str, port: u16) -> Option<Room> {
        Room::read(
            name.as_bytes(),
            b"sfiii3",
            address.as_bytes(),
            port,
            &code(),
        )
    }

    #[test]
    fn codes() {
        assert_eq!(code().text(), b"7K3F-9QMT");
        assert_eq!(Code::read(b" 7k3f 9qmt "), Some(code()));
        assert_eq!(Code::read(b"OIL0-1111"), Code::read(b"0110-1111"));
        for wrong in ["", "7K3F", "7K3F-9QMT1", "7K3F-9QMU", "7K3F-9QM\u{e9}"] {
            assert_eq!(Code::read(wrong.as_bytes()), None, "{wrong}");
        }
        let (one, other) = (Code::random().unwrap(), Code::random().unwrap());
        assert_eq!(Code::read(&one.text()), Some(one.clone()));
        assert_ne!(one, other);
    }

    #[test]
    fn names() {
        let name = |player: &str| {
            String::from_utf8(host_name(player.as_bytes(), &code(), PRINTS)).unwrap()
        };
        assert_eq!(name("Ken #1"), "Ken #1 #7K3F0a2bfffe");
        assert_eq!(name(" \n\"\" "), "Player #7K3F0a2bfffe");
        // never longer than what RetroArch keeps, nor cut inside a letter
        assert_eq!(name(&"a".repeat(40)).len(), NICK);
        assert_eq!(
            name(&"\u{e9}".repeat(40)),
            format!("{} #7K3F0a2bfffe", "\u{e9}".repeat(8))
        );
        // only the first half of the code can be seen
        assert!(!name("Ken").contains("9QMT"));
    }

    #[test]
    fn rooms() {
        let name = String::from_utf8(host_name(b"Ken", &code(), PRINTS)).unwrap();
        let room = Room {
            host: b"Ken".to_vec(),
            game: b"sfiii3".to_vec(),
            address: b"192.0.2.7".to_vec(),
            port: 55435,
            prints: PRINTS,
        };
        assert_eq!(look(&name, "192.0.2.7", 55435), Some(room));
        for wrong in [
            "Ryu",
            "Ryu #ABCD00000000",
            "Ryu #7K3F",
            "Ryu #7K3F0a2bff\u{e9}",
        ] {
            assert_eq!(look(wrong, "192.0.2.7", 55435), None, "{wrong}");
        }
        for (address, port) in [("192.0.2.7", 0), ("--menu", 1), ("a b", 1), ("", 1)] {
            assert_eq!(look(&name, address, port), None, "{address}");
        }
    }

    #[test]
    fn files() {
        let folder = std::env::temp_dir().join(format!("es-versus-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let (game, core) = (folder.join("game.zip"), folder.join("core.so"));
        std::fs::write(&game, b"not an archive").unwrap();
        std::fs::write(&core, b"core").unwrap();
        let first = Prints::of_files(&game, &core).unwrap();
        assert_eq!(first, Prints::of_files(&game, &core).unwrap());
        std::fs::write(&core, b"other").unwrap();
        let second = Prints::of_files(&game, &core).unwrap();
        assert_eq!(first.game, second.game);
        assert_ne!(first.core, second.core);
        std::fs::remove_dir_all(&folder).unwrap();
        assert!(Prints::of_files(&game, &core).is_err());
    }
}
