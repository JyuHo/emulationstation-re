//! The names of arcade games, and the games that are played with a gun, a wheel, a trackball or a spinner.

use crate::xml::{self, Document, Node};
use crate::{case, text};
use std::collections::HashMap;
use std::path::Path;

pub const VERTICAL: u8 = 1;
pub const GUN: u8 = 2;
pub const WHEEL: u8 = 4;
pub const BIOS: u8 = 8;
pub const DEVICE: u8 = 16;
pub const TRACKBALL: u8 = 32;
pub const SPINNER: u8 = 64;

const CONTROLS: [(&[u8], u8); 4] = [
    (b"gun", GUN),
    (b"wheel", WHEEL),
    (b"trackball", TRACKBALL),
    (b"spinner", SPINNER),
];

#[derive(Default)]
struct Rom {
    name: Box<[u8]>,
    clone_of: Box<[u8]>,
    flags: u8,
}

/// The flags of games.
type Flags = HashMap<Box<[u8]>, u8>;

#[derive(Default)]
pub struct Arcade {
    roms: HashMap<Box<[u8]>, Rom>,
    /// The games of the other systems.
    systems: HashMap<Box<[u8]>, Flags>,
}

/// Reads a file, and gives its element `name` to `read`.
fn read(path: &Path, name: &str, read: impl FnOnce(Node)) -> Result<(), String> {
    let data = std::fs::read(path).map_err(|_| xml::Error::Read.to_string())?;
    let text = xml::to_utf8(&data);
    let document = Document::parse(&text).map_err(|error| error.to_string())?;
    let root = document.root().element(name.as_bytes());
    read(root.ok_or_else(|| format!("<{name}> root is missing !"))?);
    Ok(())
}

impl Arcade {
    /// Reads `arcaderoms.xml`.
    pub fn read_roms(&mut self, path: &Path) -> Result<(), String> {
        read(path, "roms", |roms| {
            self.roms.reserve(roms.children().count());
            for node in roms.elements(b"rom") {
                if let (Some(id), Some(rom)) = (node.attribute(b"id"), Rom::new(node)) {
                    self.roms.insert(id.into(), rom);
                }
            }
        })
    }

    /// Reads `gamesdb.xml`, after `arcaderoms.xml`.
    pub fn read_games(&mut self, path: &Path) -> Result<(), String> {
        read(path, "systems", |systems| {
            for system in systems.elements(b"system") {
                let ids = system.attribute(b"id").unwrap_or_default();
                text::split(ids, b',', false, |id| match text::trim(id) {
                    b"arcade" => self.add_arcade_games(system),
                    id => self.add_games(id, system),
                });
            }
        })
    }

    fn add_arcade_games(&mut self, system: Node) {
        let mut added = HashMap::new();
        for (id, flags, game) in games(system) {
            let name = game.attribute(b"name").unwrap_or_default();
            if let Some(rom) = self.roms.get_mut(id) {
                rom.flags |= flags;
                continue;
            }
            // an id can be there twice
            let rom: &mut Rom = added.entry(id).or_default();
            rom.name = name.into();
            rom.flags |= flags;
        }
        let added = added.into_iter().map(|(id, rom)| (id.into(), rom));
        self.roms.extend(added);
    }

    fn add_games(&mut self, system_id: &[u8], system: Node) {
        let flags_of = self.systems.entry(system_id.into()).or_default();
        for (id, flags, _) in games(system) {
            *flags_of.entry(id.into()).or_default() |= flags;
        }
    }

    /// The name of a rom, or the rom itself if it has none.
    pub fn name<'a>(&'a self, rom: &'a [u8]) -> &'a [u8] {
        let name = self.roms.get(rom).map(|rom| &*rom.name);
        name.filter(|name| !name.is_empty()).unwrap_or(rom)
    }

    /// The rom that this one is a variant of, or nothing.
    pub fn clone_of(&self, rom: &[u8]) -> &[u8] {
        self.roms.get(rom).map_or(b"", |rom| &rom.clone_of)
    }

    /// Whether the rom has one of the flags. Nothing if it is unknown.
    pub fn has(&self, rom: &[u8], flags: u8) -> Option<bool> {
        self.roms.get(rom).map(|rom| rom.flags & flags != 0)
    }

    /// Whether a game that is not an arcade rom has the flag. If the system does not know its name, it is
    /// enough that the name contains the one of a game that has it.
    pub fn game_has(&self, name: &[u8], system: &[u8], flag: u8) -> bool {
        let Some(games) = self.systems.get(system) else {
            return false;
        };
        let name = simple_name(name);
        if let Some(flags) = games.get(&*name) {
            return flags & flag != 0;
        }
        let mut ids = games.iter().filter(|(_, flags)| **flags & flag != 0);
        ids.any(|(id, _)| name.windows(id.len()).any(|part| *part == **id))
    }
}

impl Rom {
    /// Nothing if the rom has no name.
    fn new(node: Node) -> Option<Self> {
        let is = |name: &[u8]| node.attribute(name) == Some(b"true");
        if is(b"device") || is(b"bios") {
            return Some(Rom {
                flags: if is(b"device") { DEVICE } else { BIOS },
                ..Rom::default()
            });
        }
        Some(Rom {
            name: node.attribute(b"name")?.into(),
            clone_of: node.attribute(b"cloneof").unwrap_or_default().into(),
            flags: if is(b"vert") { VERTICAL } else { 0 },
        })
    }
}

/// The games of a system: their ids and flags.
fn games(system: Node<'_>) -> impl Iterator<Item = (&[u8], u8, Node<'_>)> {
    system.elements(b"game").filter_map(|game| {
        let id = game.attribute(b"id")?;
        let has = |(name, _): &&(&[u8], u8)| game.element(name).is_some();
        let flags = CONTROLS.iter().filter(has).map(|(_, flag)| flag).sum();
        (!id.is_empty() && id != b"default").then_some((id, flags, game))
    })
}

/// The name as in `gamesdb.xml`: only small letters and digits, without what is in `()` and `[]`, but its
/// digits. "Time Crisis (US, 1998)" is `timecrisis1998`.
fn simple_name(name: &[u8]) -> Vec<u8> {
    let mut name = name.to_vec();
    let length = case::make_lower(&mut name);
    name.truncate(length);
    let (mut in_parenthesis, mut in_bracket) = (false, false);
    name.retain(|byte| {
        match byte {
            b'(' | b')' => in_parenthesis = *byte == b'(',
            b'[' | b']' => in_bracket = *byte == b'[',
            _ => {}
        }
        byte.is_ascii_digit() || byte.is_ascii_lowercase() && !in_parenthesis && !in_bracket
    });
    name
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn games() {
        let folder = std::env::temp_dir().join(format!("es-arcade-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let (roms, games) = (folder.join("roms"), folder.join("games"));
        std::fs::write(
            &roms,
            "<roms><rom id='puckman' name='Puck &amp; Man' vert='true'/><rom id='pacman' name='Pac' cloneof='puckman'/>
            <rom id='z80' device='true'/><rom id='neogeo' bios='true' name='x'/><rom id='none'/></roms>",
        )
        .unwrap();
        std::fs::write(
            &games,
            "<systems><system id='arcade'><game id='pacman' name='x'><gun/></game><game id='new' name='New'><wheel/></game></system>
            <system id='nes, snes'><game id='duckhunt'><gun/></game><game id='duckhunt2'/><game id='default'><gun/></game></system></systems>",
        )
        .unwrap();

        let mut arcade = Arcade::default();
        arcade.read_roms(&roms).unwrap();
        arcade.read_games(&games).unwrap();
        assert_eq!(arcade.name(b"puckman"), b"Puck & Man");
        assert_eq!(arcade.name(b"neogeo"), b"neogeo");
        assert_eq!(arcade.name(b"new"), b"New");
        assert_eq!(arcade.clone_of(b"pacman"), b"puckman");
        assert_eq!(arcade.has(b"pacman", GUN), Some(true));
        assert_eq!(arcade.has(b"new", GUN), Some(false));
        assert_eq!(arcade.has(b"z80", BIOS | DEVICE), Some(true));
        assert_eq!(arcade.has(b"none", GUN), None);
        assert!(arcade.game_has(b"Duck Hunt (World)", b"snes", GUN));
        assert!(arcade.game_has(b"Super Duck Hunt", b"nes", GUN));
        assert!(!arcade.game_has(b"Duck Hunt 2", b"nes", GUN));
        assert!(!arcade.game_has(b"Duck Hunt", b"nes", WHEEL));
        assert!(!arcade.game_has(b"Duck Hunt", b"gb", GUN));

        assert!(arcade.read_games(&roms).unwrap_err().contains("<systems>"));
        assert!(arcade.read_roms(&folder).is_err());
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
