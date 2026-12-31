//! The systems: what `es_systems.cfg` says of each of them, and their order in the menu.

use crate::case::{lower, make_upper};
use crate::numbers::to_integer;
use crate::platforms::{self, Platform};
use crate::text::split_any;
use crate::xml_tree::{children, elements, Tree, ROOT};
use std::cmp::Ordering;
use std::collections::BTreeSet;

/// A `<system>`.
pub struct System<'a> {
    pub name: &'a [u8],
    pub full_name: &'a [u8],
    pub manufacturer: &'a [u8],
    pub year: i32,
    pub hardware: &'a [u8],
    /// The folder in the theme.
    pub theme: &'a [u8],
    /// The folder of the games.
    pub path: &'a [u8],
    pub command: &'a [u8],
    /// The system that shows its games.
    pub group: &'a [u8],
    /// In lower case.
    pub extensions: BTreeSet<Vec<u8>>,
    pub platforms: BTreeSet<u32>,
    pub unknown_platforms: Vec<&'a [u8]>,
}

pub struct Emulator<'a> {
    pub name: &'a [u8],
    pub command: &'a [u8],
    /// In lower case.
    pub incompatible_extensions: Vec<Vec<u8>>,
    /// The number of its element.
    pub node: u32,
}

pub struct Core<'a> {
    pub name: &'a [u8],
    pub command: &'a [u8],
    /// In lower case.
    pub incompatible_extensions: Vec<Vec<u8>>,
    pub has_netplay: bool,
    pub is_default: bool,
}

fn words(list: &[u8], found: impl FnMut(&[u8])) {
    split_any(list, b" \t\r\n,", true, found);
}

/// Without those that are twice in the list.
fn extensions(list: &[u8]) -> Vec<Vec<u8>> {
    let mut found = Vec::new();
    words(list, |extension| {
        let extension = lower(extension);
        if !found.contains(&extension) {
            found.push(extension);
        }
    });
    found
}

/// Its text, or nothing.
fn child<'a>(tree: &'a Tree, node: u32, name: &str) -> &'a [u8] {
    match tree.child(node, name.as_bytes()) {
        ROOT => b"",
        child => tree.text(child),
    }
}

fn attribute<'a>(tree: &'a Tree, node: u32, name: &str) -> &'a [u8] {
    tree.attribute(node, name.as_bytes()).unwrap_or_default()
}

impl<'a> System<'a> {
    pub fn read(tree: &'a Tree, node: u32) -> Self {
        let text = |name| child(tree, node, name);
        let name = text("name");
        let (platforms, unknown_platforms) = read_platforms(text("platform"), name);
        System {
            name,
            full_name: text("fullname"),
            manufacturer: text("manufacturer"),
            year: to_integer(text("release")),
            hardware: text("hardware"),
            theme: match text("theme") {
                b"" => name,
                theme => theme,
            },
            path: text("path"),
            command: text("command"),
            group: text("group"),
            extensions: extensions(text("extension")).into_iter().collect(),
            platforms,
            unknown_platforms,
        }
    }
}

/// The numbers of the platforms, and the names that are not known.
fn read_platforms<'a>(list: &'a [u8], system: &[u8]) -> (BTreeSet<u32>, Vec<&'a [u8]>) {
    let (mut found, mut unknown) = (BTreeSet::new(), Vec::new());
    let is_separator = |byte: &u8| b" \t\r\n,".contains(byte);
    for name in list.split(is_separator).filter(|name| !name.is_empty()) {
        let platform = platforms::from_name(name);
        if platform == Platform::Ignore as u32 {
            // no other platform is allowed
            let only = match system {
                b"imageviewer" => Platform::Imageviewer,
                _ => Platform::Ignore,
            };
            return (BTreeSet::from([only as u32]), unknown);
        }
        if platform == Platform::Unknown as u32 {
            unknown.push(name);
        } else {
            found.insert(platform);
        }
    }
    (found, unknown)
}

/// The element that lists others, or `node` itself if it lists them without it.
fn list(tree: &Tree, node: u32, name: &str) -> u32 {
    match tree.child(node, name.as_bytes()) {
        ROOT => node,
        list => list,
    }
}

pub fn emulators(tree: &Tree, system: u32) -> impl Iterator<Item = Emulator<'_>> {
    let nodes = elements(tree, list(tree, system, "emulators"));
    let nodes = nodes.filter(|node| tree.name(*node) == b"emulator");
    nodes.map(|node| Emulator {
        name: attribute(tree, node, "name"),
        command: attribute(tree, node, "command"),
        incompatible_extensions: extensions(attribute(tree, node, "incompatible_extensions")),
        node,
    })
}

pub fn cores(tree: &Tree, emulator: u32) -> impl Iterator<Item = Core<'_>> {
    let nodes = elements(tree, list(tree, emulator, "cores"));
    let nodes = nodes.filter(|node| tree.name(*node) == b"core");
    nodes.map(|node| Core {
        name: match attribute(tree, node, "name") {
            b"" => tree.text(node),
            name => name,
        },
        command: attribute(tree, node, "command"),
        incompatible_extensions: extensions(attribute(tree, node, "incompatible_extensions")),
        has_netplay: attribute(tree, node, "netplay") == b"true",
        is_default: attribute(tree, node, "default") == b"true",
    })
}

/// What the order of the menu looks at.
#[derive(Clone, Copy)]
pub struct Sorted<'a> {
    pub name: &'a [u8],
    pub full_name: &'a [u8],
    pub manufacturer: &'a [u8],
    pub hardware: &'a [u8],
    pub year: i32,
    pub is_collection: bool,
}

/// `Alphabetic` is before the automatic collections are added, so that they stay at the end. The others are after.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Sort {
    /// The one of the file.
    None,
    Alphabetic,
    Manufacturer,
    Hardware,
    HardwareYear,
    Year,
    Subgroup,
}

impl Sort {
    /// Without manufacturers in the file, only the alphabetic order is possible.
    fn from_name(name: &[u8], has_manufacturers: bool) -> Self {
        match name {
            b"" => Sort::None,
            _ if !has_manufacturers => Sort::Alphabetic,
            b"manufacturer" => Sort::Manufacturer,
            b"hardware" => Sort::Hardware,
            b"hardware-year" => Sort::HardwareYear,
            b"releaseDate" => Sort::Year,
            b"subgroup" => Sort::Subgroup,
            _ => Sort::Alphabetic,
        }
    }
}

/// In upper case.
struct Keys {
    name: Vec<u8>,
    full_name: Vec<u8>,
    manufacturer: Vec<u8>,
    hardware: Vec<u8>,
    year: i32,
    is_collection: bool,
}

fn upper(text: &[u8]) -> Vec<u8> {
    let mut text = text.to_vec();
    let length = make_upper(&mut text);
    text.truncate(length);
    text
}

impl Keys {
    fn new(system: &Sorted) -> Self {
        Keys {
            name: upper(system.name),
            full_name: upper(system.full_name),
            manufacturer: upper(system.manufacturer),
            hardware: upper(system.hardware),
            year: system.year,
            is_collection: system.is_collection,
        }
    }

    fn compare(&self, other: &Self, sort: Sort) -> Ordering {
        let name = || self.name.cmp(&other.name);
        let year = || self.year.cmp(&other.year);
        let hardware = || self.hardware.cmp(&other.hardware);
        let manufacturer = || self.manufacturer.cmp(&other.manufacturer);
        let collections_last = self.is_collection.cmp(&other.is_collection);
        // those of the user are before the automatic ones
        let kind = || match self.is_collection {
            true => hardware().reverse(),
            false => Ordering::Equal,
        };
        match sort {
            Sort::None => Ordering::Equal,
            Sort::Alphabetic => self.full_name.cmp(&other.full_name),
            Sort::Manufacturer => collections_last
                .then_with(kind)
                .then_with(manufacturer)
                .then_with(year)
                .then_with(name),
            Sort::Subgroup => collections_last
                .then_with(kind)
                .then_with(manufacturer)
                .then_with(hardware)
                .then_with(year)
                .then_with(name),
            Sort::Hardware => collections_last.then_with(hardware).then_with(name),
            Sort::HardwareYear => collections_last.then_with(hardware).then_with(year),
            Sort::Year => year().then(collections_last.reverse()).then_with(name),
        }
    }
}

/// The places of the systems once they are sorted. `sort` is the name of the order in the settings. Two calls are
/// needed: without the automatic collections, then with all the systems.
pub fn order(
    systems: &[Sorted],
    sort: &[u8],
    has_manufacturers: bool,
    has_all_systems: bool,
) -> Vec<u32> {
    let sort = Sort::from_name(sort, has_manufacturers);
    let mut places: Vec<u32> = (0..).take(systems.len()).collect();
    if has_all_systems != (sort == Sort::Alphabetic) {
        let keys: Vec<Keys> = systems.iter().map(Keys::new).collect();
        places.sort_by(|a, b| keys[*a as usize].compare(&keys[*b as usize], sort));
    }
    if has_all_systems && sort != Sort::None {
        // the one of the settings of the device
        let name = |place: &u32| systems[*place as usize].name;
        let last = places
            .iter()
            .position(|place| matches!(name(place), b"retropie" | b"retrobat"));
        if let Some(last) = last {
            places[last..].rotate_left(1);
        }
    }
    places
}

/// The full names of the systems of a `<systemList>`.
pub fn full_names(tree: &Tree, list: u32) -> Vec<&[u8]> {
    children(tree, Some(list), "system")
        .into_iter()
        .map(|system| child_text(tree, system, "fullname"))
        .collect()
}

fn child_text<'a>(tree: &'a Tree, node: u32, name: &str) -> &'a [u8] {
    match tree.child(node, name.as_bytes()) {
        ROOT => b"",
        child => tree.text(child),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tree(text: &str) -> Tree {
        let (tree, error) = Tree::parse(text.into(), false);
        assert!(error.is_none());
        tree
    }

    #[test]
    fn one_system() {
        let tree = tree(
            "<system><name>snes</name><fullname>Super Nintendo</fullname><release>1990</release>\
             <extension>.SFC .smc, .sfc</extension><platform>snes other</platform>\
             <emulators><emulator name=\"libretro\"><cores><core default=\"true\">snes9x</core>\
             <core name=\"bsnes\" netplay=\"true\" incompatible_extensions=\".SMC .smc\"/></cores></emulator>\
             <emulator name=\"mesen\" command=\"run\"/></emulators></system>",
        );
        let node = tree.first_child(ROOT);
        let system = System::read(&tree, node);
        assert_eq!((system.name, system.theme), (&b"snes"[..], &b"snes"[..]));
        assert_eq!(system.year, 1990);
        assert!(system.extensions.iter().eq([b".sfc", b".smc"]));
        assert_eq!(system.platforms, [platforms::from_name(b"snes")].into());
        assert_eq!(system.unknown_platforms, [b"other"]);

        let emulators: Vec<_> = emulators(&tree, node).collect();
        assert_eq!(emulators.len(), 2);
        assert_eq!(emulators[1].command, b"run");
        let found: Vec<_> = cores(&tree, emulators[0].node).collect();
        assert!(found[0].name == b"snes9x" && found[0].is_default && !found[0].has_netplay);
        assert!(found[1].name == b"bsnes" && found[1].has_netplay);
        assert_eq!(found[1].incompatible_extensions, [b".smc"]);
        assert_eq!(cores(&tree, emulators[1].node).count(), 0);
    }

    #[test]
    fn ignored_platform() {
        let only = |system: &[u8]| read_platforms(b"snes,ignore,nes", system).0;
        assert_eq!(only(b"tools"), [Platform::Ignore as u32].into());
        assert_eq!(only(b"imageviewer"), [Platform::Imageviewer as u32].into());
    }

    fn sorted(name: &'static str, manufacturer: &'static str, year: i32) -> Sorted<'static> {
        Sorted {
            name: name.as_bytes(),
            full_name: name.as_bytes(),
            manufacturer: manufacturer.as_bytes(),
            hardware: b"console",
            year,
            is_collection: false,
        }
    }

    #[test]
    fn order_of_the_menu() {
        let mut all = sorted("all", "", 0);
        (all.hardware, all.is_collection) = (b"auto collection", true);
        let mut mine = Sorted {
            name: b"mine",
            ..all
        };
        mine.hardware = b"custom collection";
        let systems = [
            all,
            sorted("retrobat", "", 0),
            sorted("snes", "Nintendo", 1990),
            sorted("nes", "nintendo", 1983),
            sorted("saturn", "Sega", 1994),
            mine,
        ];
        let find = |sort: &str, has_all| order(&systems, sort.as_bytes(), true, has_all);
        assert_eq!(find("manufacturer", true), [3, 2, 4, 5, 0, 1]);
        assert_eq!(find("manufacturer", false), [0, 1, 2, 3, 4, 5]);
        assert_eq!(find("releaseDate", true), [0, 5, 3, 2, 4, 1]);
        assert_eq!(find("", true), [0, 1, 2, 3, 4, 5]);
        assert_eq!(find("alpha", false), [0, 5, 3, 1, 4, 2]);
        assert_eq!(find("alpha", true), [0, 2, 3, 4, 5, 1]);
        assert_eq!(
            order(&systems, b"hardware", false, false),
            [0, 5, 3, 1, 4, 2]
        );
    }
    #[test]
    fn names_of_the_systems() {
        let tree = tree("<systemList><system><name>a</name><fullname>First</fullname></system><system><name>b</name></system></systemList>");
        let list = tree.first_child(ROOT);
        assert_eq!(full_names(&tree, list), [&b"First"[..], b""]);
    }
}
