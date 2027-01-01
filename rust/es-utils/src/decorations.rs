//! Finds the picture around a game. A set of decorations gives the picture of the game, then of its system, then its
//! `default.png`, in the folders of Batocera or of The Bezel Project. Names are found whatever their case.

use crate::os::OsStrExt;
use crate::{case, text};
use std::ffi::OsStr;
use std::fs;
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    /// The `.cfg` that `RetroArch` uses, or a `.png` alone
    Overlay,
    /// A `.png`, for the emulators that ES surrounds with a window
    Image,
}

pub struct Search<'a> {
    /// The folders that contain sets, the first ones win
    pub roots: Vec<&'a Path>,
    pub system: &'a [u8],
    /// The name of the game file, without its extension
    pub game: &'a [u8],
    pub kind: Kind,
}

fn trim(text: &[u8]) -> &[u8] {
    let is_text = |byte: &u8| !b" \t\r\n\x0C\x0B".contains(byte);
    let start = text.iter().position(is_text).unwrap_or(text.len());
    let end = text
        .iter()
        .rposition(is_text)
        .map_or(start, |last| last + 1);
    &text[start..end]
}

/// The child of a folder called `name`, whatever the case of its letters
pub fn child(folder: &Path, name: &[u8]) -> Option<PathBuf> {
    let exact = folder.join(OsStr::from_bytes(name));
    if exact.exists() {
        return Some(exact);
    }
    let mut files = fs::read_dir(folder).ok()?.map_while(Result::ok);
    let found = files.find(|file| file.file_name().as_bytes().eq_ignore_ascii_case(name));
    found.map(|file| file.path())
}

/// The picture that a line of a `.cfg` names, without its quotes
fn picture_name(line: &[u8]) -> Option<&[u8]> {
    let equal = line.iter().position(|&byte| byte == b'=')?;
    if trim(&line[..equal]) != b"overlay0_overlay" {
        return None;
    }
    let value = match trim(&line[equal + 1..]) {
        [b'"', inside @ .., b'"'] => inside,
        value => value,
    };
    (!value.is_empty()).then_some(value)
}

fn picture_of_config(config: &Path) -> Option<PathBuf> {
    let text = fs::read(config).ok()?;
    let folder = config.parent()?;
    let names = text.split(|&byte| byte == b'\n').filter_map(picture_name);
    let mut pictures = names.map(|name| folder.join(OsStr::from_bytes(name)));
    pictures.find(|picture| picture.exists())
}

/// The decoration called `name` in a folder
pub fn overlay(folder: &Path, name: &[u8], kind: Kind) -> Option<PathBuf> {
    let file = |extension: &[u8]| child(folder, &[name, extension].concat());
    match kind {
        Kind::Overlay => file(b".cfg").or_else(|| file(b".png")),
        Kind::Image => file(b".png").or_else(|| picture_of_config(&file(b".cfg")?)),
    }
}

impl Search<'_> {
    /// The copies of a set: the player and the system can both have one
    fn folders(&self, set: &[u8]) -> Vec<PathBuf> {
        self.roots
            .iter()
            .filter_map(|root| child(root, set))
            .collect()
    }

    /// The Bezel Project gives the Mega Drive the name of the Genesis
    fn systems(&self) -> impl Iterator<Item = &[u8]> {
        let other = (self.system == b"megadrive").then_some(&b"genesis"[..]);
        std::iter::once(self.system).chain(other)
    }

    /// The game: in a folder of its system, or directly in `games/`, that Batocera reads too
    fn of_game(&self, set: &Path) -> Option<PathBuf> {
        let parents = [set.to_path_buf(), set.join("games"), set.join("GameBezels")];
        let mut folders = self.systems().flat_map(|system| {
            parents
                .iter()
                .filter_map(move |parent| child(parent, system))
        });
        folders
            .find_map(|folder| overlay(&folder, self.game, self.kind))
            .or_else(|| overlay(&parents[1], self.game, self.kind))
    }

    fn of_system(&self, set: &Path) -> Option<PathBuf> {
        let parents = [set.to_path_buf(), set.join("systems")];
        self.systems().find_map(|system| {
            parents
                .iter()
                .find_map(|parent| overlay(parent, system, self.kind))
        })
    }

    /// The first decoration of these sets. The `default.png` of a set never hides the real decoration of a later one.
    pub fn first(&self, sets: &[&[u8]]) -> Option<PathBuf> {
        let sets: Vec<_> = sets.iter().map(|set| self.folders(set)).collect();
        let specific = |copies: &Vec<PathBuf>| {
            let mut games = copies.iter().map(|set| self.of_game(set));
            let mut systems = copies.iter().map(|set| self.of_system(set));
            games
                .find_map(|found| found)
                .or_else(|| systems.find_map(|found| found))
        };
        let default = |set: &PathBuf| overlay(set, b"default", self.kind);
        sets.iter()
            .find_map(specific)
            .or_else(|| sets.iter().flatten().find_map(default))
    }

    /// The decoration that the player's choice gives: the name of a set, `none`, or nothing for an automatic choice
    pub fn find(&self, choice: &[u8], is_standalone: bool) -> Option<PathBuf> {
        if choice.eq_ignore_ascii_case(b"none") {
            return None;
        }
        if choice.is_empty() || choice.eq_ignore_ascii_case(b"auto") {
            return if is_standalone {
                self.first(&[
                    b"default_standalone",
                    b"thebezelproject",
                    b"default",
                    b"default_unglazed",
                ])
            } else {
                self.first(&[b"default", b"default_unglazed", b"thebezelproject"])
            };
        }
        // a set may not have every system: The Bezel Project has the GameCube but not the Wii
        let others: [&[u8]; 4] = [
            b"default_standalone",
            b"default",
            b"default_unglazed",
            b"thebezelproject",
        ];
        self.first(&[choice])
            .or_else(|| self.first(&others).filter(|_| is_standalone))
    }
}

/// The name of a choice of the list of decorations: AUTO and NONE have their translated names, a set replaces
/// underscores by spaces and is in capitals.
pub fn choice_label(data: &[u8], auto: &[u8], none: &[u8]) -> Vec<u8> {
    if data.is_empty() {
        return auto.to_vec();
    }
    if data == b"none" {
        return none.to_vec();
    }
    let mut label = Vec::new();
    text::replace(data, b"_", b" ", |piece| label.extend_from_slice(piece));
    case::upper(&label)
}

/// Whether a choice is the one that the setting `bezel` names.
pub fn choice_selected(bezel: &[u8], item: &[u8], auto: &[u8], none: &[u8]) -> bool {
    bezel == item || (bezel == b"none" && item == none) || (bezel.is_empty() && item == auto)
}

/// The value that the setting keeps for the chosen name.
pub fn saved_value<'a>(selected: &'a [u8], auto: &[u8], none: &[u8]) -> &'a [u8] {
    if selected == none {
        b"none"
    } else if selected == auto {
        b""
    } else {
        selected
    }
}

/// The places of the sets by name, keeping the first of two sets that have the same name. The sort is stable, so
/// a set of the player that comes before the one of the system keeps its place.
pub fn order(names: &[&[u8]]) -> Vec<usize> {
    let mut places: Vec<usize> = (0..names.len()).collect();
    places.sort_by(|&left, &right| names[left].cmp(names[right]));
    let mut unique: Vec<usize> = Vec::with_capacity(places.len());
    for place in places {
        let same = unique
            .last()
            .is_some_and(|&last| names[last] == names[place]);
        if !same {
            unique.push(place);
        }
    }
    unique
}

/// A set of decorations found in a folder.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DecorationSet {
    pub name: Vec<u8>,
    pub path: Vec<u8>,
    pub image: Vec<u8>,
}

/// The name of a set: what follows the root and its separator in the path of its folder.
pub fn set_name<'a>(folder: &'a [u8], root: &[u8]) -> &'a [u8] {
    let start = root.len().saturating_add(1);
    folder.get(start..).unwrap_or(&[])
}

/// The sets whose name starts with "default" may have a picture for each system.
pub fn is_default_set(name: &[u8]) -> bool {
    name.starts_with(b"default")
}

/// The picture of a system in a default set.
pub fn system_image(root: &[u8], name: &[u8], system: &[u8]) -> Vec<u8> {
    let mut path = Vec::with_capacity(root.len() + name.len() + system.len() + 14);
    path.extend_from_slice(root);
    path.push(b'/');
    path.extend_from_slice(name);
    path.extend_from_slice(b"/systems/");
    path.extend_from_slice(system);
    path.extend_from_slice(b".png");
    path
}

/// The picture that every set falls back to.
pub fn default_image(folder: &[u8]) -> Vec<u8> {
    let mut path = folder.to_vec();
    path.extend_from_slice(b"/default.png");
    path
}

/// The picture shown for a set: the one of the system in a default set, else its `default.png`.
pub fn set_image(
    root: &[u8],
    folder: &[u8],
    system: &[u8],
    exists: &mut impl FnMut(&[u8]) -> bool,
) -> Vec<u8> {
    let name = set_name(folder, root);
    if is_default_set(name) {
        let candidate = system_image(root, name, system);
        if exists(&candidate) {
            return candidate;
        }
    }
    let candidate = default_image(folder);
    if exists(&candidate) {
        candidate
    } else {
        Vec::new()
    }
}

/// The decoration sets found in the folders, in the order of the folders and of their content.
pub fn discover_sets(
    roots: &[&[u8]],
    system: &[u8],
    is_dir: &mut impl FnMut(&[u8]) -> bool,
    list: &mut impl FnMut(&[u8]) -> Vec<Vec<u8>>,
    exists: &mut impl FnMut(&[u8]) -> bool,
) -> Vec<DecorationSet> {
    let mut sets = Vec::new();
    for root in roots {
        if !is_dir(root) {
            continue;
        }
        for folder in list(root) {
            if !is_dir(&folder) {
                continue;
            }
            let name = set_name(&folder, root).to_vec();
            let image = set_image(root, &folder, system, &mut *exists);
            sets.push(DecorationSet {
                name,
                path: folder,
                image,
            });
        }
    }
    sets
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_real_decoration_before_a_default_one() {
        let root = std::env::temp_dir().join(format!("es-decorations-{}", std::process::id()));
        let write = |name: &str, text: &str| {
            let path = root.join(name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(path, text).unwrap();
        };
        write("default/default.png", "");
        write(
            "TheBezelProject/Genesis.cfg",
            "x = 1\n overlay0_overlay = \"a.png\"\r\n",
        );
        write("TheBezelProject/a.png", "");
        let search = |kind, system| Search {
            roots: vec![&root],
            system,
            game: b"Game",
            kind,
        };
        let name = |found: Option<PathBuf>| {
            // on Windows, the name that was asked for is given, whatever the case of the file
            let name = found?.strip_prefix(&root).unwrap().to_path_buf();
            Some(PathBuf::from(name.to_str()?.to_lowercase()))
        };
        let found = search(Kind::Image, b"megadrive").find(b"", false);
        assert_eq!(name(found), Some("thebezelproject/a.png".into()));
        let found = search(Kind::Overlay, b"megadrive").find(b"AUTO", true);
        assert_eq!(name(found), Some("thebezelproject/genesis.cfg".into()));
        let found = search(Kind::Overlay, b"nes").find(b"", false);
        assert_eq!(name(found), Some("default/default.png".into()));
        assert_eq!(search(Kind::Overlay, b"nes").find(b"None", true), None);
        assert_eq!(search(Kind::Overlay, b"nes").find(b"other", false), None);
        fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn the_choices_of_the_decorations() {
        assert_eq!(choice_label(b"", b"AUTO", b"AUCUN"), b"AUTO");
        assert_eq!(choice_label(b"none", b"AUTO", b"AUCUN"), b"AUCUN");
        assert_eq!(choice_label(b"my_set", b"AUTO", b"NONE"), b"MY SET");
        assert_eq!(
            choice_label("pokémon_set".as_bytes(), b"AUTO", b"NONE"),
            "POKÉMON SET".as_bytes()
        );

        assert!(choice_selected(b"AUTO", b"AUTO", b"AUTO", b"NONE"));
        assert!(choice_selected(b"", b"AUTO", b"AUTO", b"NONE"));
        assert!(choice_selected(b"none", b"NONE", b"AUTO", b"NONE"));
        assert!(choice_selected(b"none", b"AUCUN", b"AUTO", b"AUCUN"));
        assert!(choice_selected(b"NONE", b"NONE", b"AUTO", b"NONE"));
        assert!(choice_selected(b"set", b"set", b"AUTO", b"NONE"));
        assert!(!choice_selected(b"none", b"AUTO", b"AUTO", b"NONE"));
        assert!(!choice_selected(b"", b"NONE", b"AUTO", b"NONE"));
        assert!(!choice_selected(b"set", b"other", b"AUTO", b"NONE"));

        assert_eq!(saved_value(b"NONE", b"AUTO", b"NONE"), b"none");
        assert_eq!(saved_value(b"AUTO", b"AUTO", b"NONE"), b"");
        assert_eq!(saved_value(b"set", b"AUTO", b"NONE"), b"set");
        assert_eq!(saved_value(b"same", b"same", b"same"), b"none");

        let names: [&[u8]; 5] = [b"b", b"a", b"c", b"a", b"b"];
        assert_eq!(order(&names), [1, 0, 2]);
        let names: [&[u8]; 3] = [b"same", b"other", b"same"];
        assert_eq!(order(&names), [1, 0]);
        assert!(order(&[]).is_empty());
    }

    #[test]
    fn the_sets_and_their_pictures() {
        assert_eq!(set_name(b"/a/root/default", b"/a/root"), b"default");
        assert_eq!(set_name(b"/a/root/mine", b"/a/root"), b"mine");
        assert_eq!(set_name(b"/a", b"/a/root"), b"");
        assert!(is_default_set(b"default"));
        assert!(is_default_set(b"default_standalone"));
        assert!(!is_default_set(b"Default"));
        assert_eq!(
            system_image(b"/root", b"default", b"nes"),
            b"/root/default/systems/nes.png".to_vec()
        );
        assert_eq!(
            default_image(b"/root/set"),
            b"/root/set/default.png".to_vec()
        );

        let mut asked = Vec::new();
        let mut exists = |path: &[u8]| {
            asked.push(path.to_vec());
            path == b"/root/default/systems/nes.png" || path == b"/root/mine/default.png"
        };
        assert_eq!(
            set_image(b"/root", b"/root/default", b"nes", &mut exists),
            b"/root/default/systems/nes.png".to_vec()
        );
        assert_eq!(
            set_image(b"/root", b"/root/mine", b"nes", &mut exists),
            b"/root/mine/default.png".to_vec()
        );
        let mut missing = |_: &[u8]| false;
        assert_eq!(
            set_image(b"/root", b"/root/default", b"nes", &mut missing),
            Vec::<u8>::new()
        );
        // The system picture is only looked for in a default set
        let mut none = |path: &[u8]| {
            assert!(path != b"/root/mine/systems/nes.png" || path == b"/root/mine/default.png");
            path == b"/root/mine/default.png"
        };
        assert_eq!(
            set_image(b"/root", b"/root/mine", b"nes", &mut none),
            b"/root/mine/default.png".to_vec()
        );

        let folders = |root: &[u8]| {
            if root == b"/root" {
                vec![
                    b"/root/mine".to_vec(),
                    b"/root/default".to_vec(),
                    b"/root/file".to_vec(),
                ]
            } else {
                vec![]
            }
        };
        let mut is_dir = |path: &[u8]| path != b"/root/file";
        let mut list = folders;
        let mut exists = |path: &[u8]| path == b"/root/default/systems/nes.png";
        let sets = discover_sets(
            &[b"/root", b"/missing"],
            b"nes",
            &mut is_dir,
            &mut list,
            &mut exists,
        );
        assert_eq!(
            sets,
            [
                DecorationSet {
                    name: b"mine".to_vec(),
                    path: b"/root/mine".to_vec(),
                    image: Vec::new()
                },
                DecorationSet {
                    name: b"default".to_vec(),
                    path: b"/root/default".to_vec(),
                    image: b"/root/default/systems/nes.png".to_vec()
                }
            ]
        );
    }
}
