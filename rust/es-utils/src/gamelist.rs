//! What ES changes in `gamelist.xml`: the games that changed, those that are gone, and their medias.

use crate::metadata::{Host, Id, Kind, Metadata, FIELDS};
use crate::path::{create_relative, extension, file_name, parent};
use crate::xml_tree::Tree;
use std::collections::{BTreeMap, HashMap, HashSet};

/// The files and the log.
pub trait Files: Host {
    /// The whole path of what a gamelist of `folder` writes, without `.` nor `..`.
    fn canonical(&self, path: &[u8], folder: &[u8]) -> Vec<u8>;
    fn log(&self, line: &[u8]);
}

/// A game or a folder that ES knows.
pub struct Game<'a> {
    pub fields: &'a Metadata,
    pub path: &'a [u8],
    /// The same path without `.` nor `..`.
    pub canonical: &'a [u8],
    /// The one that it has when the list gives none.
    pub name: &'a [u8],
    pub is_folder: bool,
}

/// The elements in another. Each one can be removed before the next one is asked.
fn elements(tree: &Tree, parent: u32) -> Vec<u32> {
    let mut found = Vec::new();
    let mut node = tree.first_child(parent);
    while node != 0 {
        found.push(node);
        node = tree.next(node);
    }
    found
}

/// Adds a game to the list, unless there is only its usual name to write. With `whole`, the paths are not
/// relative to the folder of the system.
pub fn add(
    tree: &mut Tree,
    list: u32,
    game: &Game,
    folder: &[u8],
    whole: Option<&[u8]>,
    host: &impl Host,
) -> bool {
    let tag: &[u8] = if game.is_folder { b"folder" } else { b"game" };
    let node = tree.append(list, tag);
    game.fields.save(tree, node, false, folder, whole, host);

    let first = tree.first_child(node);
    let is_alone = first != 0 && tree.next(first) == 0;
    if is_alone && tree.name(first) == b"name" && tree.text(first) == game.name {
        tree.remove(node);
        return false;
    }

    let written = if whole.is_some() {
        game.path.into()
    } else {
        create_relative(game.path, folder, b"")
    };
    let is_root = written.is_empty() && game.is_folder && whole.is_none();
    let path = tree.prepend(node, b"path");
    tree.set_text(path, if is_root { b"." } else { &written });
    true
}

/// Writes the games again in the list, and returns how many of them changed it.
pub fn update(
    tree: &mut Tree,
    list: u32,
    games: &[Game],
    folder: &[u8],
    host: &impl Files,
) -> usize {
    let mut nodes = HashMap::new();
    for node in elements(tree, list) {
        let path = tree.child(node, b"path");
        if path != 0 {
            nodes.insert(host.canonical(tree.text(path), folder), node);
        }
    }

    let mut count = 0;
    for game in games {
        let old = nodes.remove(game.canonical);
        if let Some(node) = old {
            tree.remove(node);
        }
        let is_added = add(tree, list, game, folder, None, host);
        count += usize::from(is_added || old.is_some());
    }
    count
}

/// Removes what has no file any more. `files` are those of the folder of the system. True if the list changed.
pub fn pack(
    tree: &mut Tree,
    list: u32,
    files: &HashSet<Vec<u8>>,
    folder: &[u8],
    host: &impl Files,
) -> bool {
    let mut is_changed = false;
    for node in elements(tree, list) {
        let path = tree.child(node, b"path");
        if path == 0 || !files.contains(&host.canonical(tree.text(path), folder)) {
            tree.remove(node);
            is_changed = true;
            continue;
        }

        for field in elements(tree, node) {
            let name = tree.name(field);
            let is_media = |known: &crate::metadata::Field| {
                known.kind == Kind::Path && known.key.as_bytes() == name
            };
            if !FIELDS.iter().any(is_media) {
                continue;
            }
            let media = host.canonical(tree.text(field), folder);
            if media.is_empty() || !(files.contains(&media) || host.exists(&media)) {
                tree.remove(field);
                is_changed = true;
            }
        }
    }
    is_changed
}

/// The folder of a media, the end of its name, and the extensions to try after it, then without it.
type Usual = (
    &'static str,
    &'static str,
    &'static [&'static str],
    &'static [&'static str],
);

fn usual(id: Id) -> Option<Usual> {
    const PICTURES: &[&str] = &[".jpg", ".png"];
    let picture = |suffix| Some(("images", suffix, PICTURES, &[][..]));
    match id {
        Id::Image => Some(("images", "image", PICTURES, PICTURES)),
        Id::Thumbnail => picture("thumb"),
        Id::Marquee => picture("marquee"),
        Id::FanArt => picture("fanart"),
        Id::BoxBack => picture("boxback"),
        Id::BoxArt => picture("box"),
        Id::Wheel => picture("wheel"),
        Id::TitleShot => picture("titleshot"),
        Id::Map => picture("map"),
        Id::Cartridge => picture("cartridge"),
        Id::Video => Some(("videos", "video", &[".mp4"], &[".mp4"])),
        Id::Manual => Some(("manuals", "manual", &[".pdf"], &[".pdf", ".cbz"])),
        Id::Magazine => Some(("magazines", "magazine", &[".pdf"], &[".pdf", ".cbz"])),
        _ => None,
    }
}

/// A media of the game with one of the names that the scrapers give.
fn find_media(id: Id, name: &[u8], folder: &[u8], host: &impl Host) -> Option<Vec<u8>> {
    let (kind, suffix, with_suffix, alone) = usual(id)?;
    let path = |end: &[&str]| {
        let end = end.concat();
        [folder, b"/", kind.as_bytes(), b"/", name, end.as_bytes()].concat()
    };
    let with_suffix = with_suffix.iter().map(|end| path(&["-", suffix, end]));
    let alone = alone.iter().map(|end| path(&[end]));
    with_suffix.chain(alone).find(|path| host.exists(path))
}

/// Removes the games that are gone from the list, adds the new ones, and looks for the medias that are gone.
/// Gives to `keep` the path of each game and of each media in use. True if the list changed.
pub fn clean(
    tree: &mut Tree,
    list: u32,
    games: &[Game],
    folder: &[u8],
    host: &impl Files,
    mut keep: impl FnMut(&[u8]),
) -> bool {
    let mut left: BTreeMap<&[u8], &Game> =
        games.iter().map(|game| (game.canonical, game)).collect();
    let known = left.clone();
    let log = |start: &str, what: &[u8]| {
        host.log(&[b"CleanupGamelist : ", start.as_bytes(), what].concat());
    };

    let mut is_changed = false;
    for node in elements(tree, list) {
        let path = match tree.child(node, b"path") {
            0 => Vec::new(),
            path => host.canonical(tree.text(path), folder),
        };
        let Some(game) = known.get(&path[..]) else {
            tree.remove(node);
            is_changed = true;
            continue;
        };
        left.remove(&path[..]);

        for field in FIELDS.iter().filter(|field| field.kind == Kind::Path) {
            let written = tree.child(node, field.key.as_bytes());
            if written != 0 {
                let media = host.canonical(tree.text(written), folder);
                if host.exists(&media) {
                    keep(&media);
                    continue;
                }
            }
            if let Some(media) = find_media(field.id, game.name, folder, host) {
                let element = match written {
                    0 => tree.append(node, field.key.as_bytes()),
                    _ => written,
                };
                tree.set_text(element, &create_relative(&media, folder, host.home()));
                keep(&host.canonical(&media, folder));
                log("Add ", &media);
            } else if written != 0 {
                tree.remove(written);
                log(&format!("Remove the {} of ", field.key), &path);
            } else {
                continue;
            }
            is_changed = true;
        }
    }

    for (path, game) in left {
        if add(tree, list, game, folder, None, host) {
            log("Add ", path);
            is_changed = true;
        }
    }

    // The list does not have yet the medias found since ES started
    for (path, game) in known {
        keep(path);
        for field in FIELDS.iter().filter(|field| field.kind == Kind::Path) {
            let media = game.fields.get(field.id);
            if !media.is_empty() {
                keep(&host.canonical(media, folder));
            }
        }
    }
    is_changed
}

/// Whether a file of the folder of a system is where the scrapers put their medias: ES removes it if no game
/// has it.
pub fn is_media(path: &[u8], folder: &[u8]) -> bool {
    const FOLDERS: [&str; 5] = [
        "images",
        "videos",
        "manuals",
        "downloaded_images",
        "downloaded_videos",
    ];
    const KEPT: [&str; 3] = [".txt", ".xml", ".old"];

    let is_one = |name: &[u8], list: &[&str]| {
        list.iter()
            .any(|known| name.eq_ignore_ascii_case(known.as_bytes()))
    };
    let medias = parent(path);
    is_one(file_name(medias), &FOLDERS)
        && (parent(medias) == folder || file_name(parent(medias)) == b"media")
        && !is_one(extension(path, true), &KEPT)
}

/// What a remote game writes in the list, unless it points to another file of the cache of the server.
pub fn media_is_cached(current: &[u8], cache_root: &[u8]) -> bool {
    let prefix = [cache_root, b"/"].concat();
    current.starts_with(&prefix)
}

pub fn restored_media(current: &[u8], saved: &[u8], cache_root: &[u8]) -> Option<Vec<u8>> {
    media_is_cached(current, cache_root).then(|| saved.to_vec())
}

/// The folder of the recovery files of a system.
pub fn recovery_folder(data_path: &[u8], system_name: &[u8]) -> Vec<u8> {
    let path = [data_path, b"/recovery/", system_name].concat();
    crate::path::generic(&path).into_owned()
}

/// The recovery file of a game, relative to the recovery folder of its system.
pub fn recovery_relative(path: &[u8], root: &[u8], home: &[u8]) -> Vec<u8> {
    let relative = create_relative(path, root, home);
    let parent = parent(&relative);
    let stem = crate::path::stem(&relative);
    [parent, b"/", stem, b".xml"].concat()
}

/// The name of the copy that keeps a damaged gamelist.
pub fn damaged_path(path: &[u8]) -> Vec<u8> {
    [path, b".damaged"].concat()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::path::{normalize, resolve};

    const FOLDER: &[u8] = b"/roms/snes";

    struct Disk(&'static [&'static str]);

    impl Host for Disk {
        fn home(&self) -> &[u8] {
            b"/home/me"
        }
        fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            resolve(path, folder, self.home()).0
        }
        fn exists(&self, path: &[u8]) -> bool {
            self.0.iter().any(|file| file.as_bytes() == path)
        }
        fn time(&self, _: &[u8]) -> i64 {
            0
        }
        fn date(&self, _: i64) -> Vec<u8> {
            Vec::new()
        }
    }

    impl Files for Disk {
        fn canonical(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            normalize(&self.resolve(path, folder)).into_owned()
        }
        fn log(&self, _: &[u8]) {}
    }

    fn game<'a>(fields: &'a Metadata, path: &'a str) -> Game<'a> {
        Game {
            fields,
            path: path.as_bytes(),
            canonical: path.as_bytes(),
            name: b"New",
            is_folder: false,
        }
    }

    fn list(xml: &str) -> (Tree, u32) {
        let (tree, error) = Tree::parse(xml.as_bytes().to_vec(), false);
        assert!(error.is_none());
        let list = tree.first_child(0);
        (tree, list)
    }

    #[test]
    fn a_media_that_is_not_yet_in_the_list_is_kept() {
        let mut fields = Metadata::default();
        fields.set(Id::Name, b"New game", Some(FOLDER), b"");
        fields.set(
            Id::Image,
            b"/roms/snes/images/chosen.png",
            Some(FOLDER),
            b"",
        );
        let games = [game(&fields, "/roms/snes/New.zip")];
        for xml in [
            "<gameList/>",
            "<gameList><game><path>./New.zip</path></game></gameList>",
        ] {
            let (mut tree, root) = list(xml);
            let mut kept = Vec::new();
            clean(&mut tree, root, &games, FOLDER, &Disk(&[]), |path| {
                kept.push(path.to_vec());
            });
            assert!(kept.contains(&b"/roms/snes/images/chosen.png".to_vec()));
            assert!(kept.contains(&b"/roms/snes/New.zip".to_vec()));
        }
    }

    #[test]
    fn the_folder_can_be_written_with_dots() {
        let mut fields = Metadata::default();
        fields.set(Id::Desc, b"text", None, b"");
        let games = [game(&fields, "/roms/snes/New.zip")];
        let disk = Disk(&["/roms/../roms/snes/images/New-thumb.png"]);
        let (mut tree, root) = list("<gameList><game><path>./New.zip</path></game></gameList>");
        let mut kept = Vec::new();
        let folder = b"/roms/../roms/snes";
        assert!(clean(&mut tree, root, &games, folder, &disk, |path| {
            kept.push(path.to_vec());
        }));
        assert!(kept.contains(&b"/roms/snes/images/New-thumb.png".to_vec()));
    }

    #[test]
    fn the_medias_with_a_suffix_come_first() {
        let find = |id, disk| find_media(id, b"a", b"/r", &Disk(disk)).unwrap_or_default();
        let pictures = &["/r/images/a.jpg", "/r/images/a-image.png"];
        assert_eq!(find(Id::Image, pictures), b"/r/images/a-image.png");
        assert_eq!(find(Id::Image, &pictures[..1]), b"/r/images/a.jpg");
        assert_eq!(find(Id::Thumbnail, pictures), b"");
        let manuals = &["/r/manuals/a.cbz", "/r/manuals/a.pdf"];
        assert_eq!(find(Id::Manual, manuals), b"/r/manuals/a.pdf");
    }

    #[test]
    fn a_game_is_replaced_once() {
        let mut fields = Metadata::default();
        fields.set(Id::Desc, b"text", None, b"");
        let games = [
            game(&fields, "/roms/snes/a.zip"),
            game(&fields, "/roms/snes/a.zip"),
        ];
        let (mut tree, root) = list(
            "<gameList><game><path>a.zip</path></game><game><path>./a.zip</path></game></gameList>",
        );
        assert_eq!(update(&mut tree, root, &games, FOLDER, &Disk(&[])), 2);
        assert_eq!(elements(&tree, root).len(), 3);
    }

    #[test]
    fn only_the_folders_of_medias_are_cleaned() {
        for (path, expected) in [
            ("/roms/snes/images/a.png", true),
            ("/roms/snes/Videos/a.mp4", true),
            ("/roms/snes/media/images/a.png", true),
            ("/roms/snes/disc/images/a.bin", false),
            ("/roms/snes/images/list.XML", false),
            ("/roms/snes/a.png", false),
            ("/roms/images/a.png", false),
        ] {
            assert_eq!(is_media(path.as_bytes(), FOLDER), expected, "{path}");
        }
    }
    #[test]
    fn remote_media_and_recovery_paths() {
        assert_eq!(
            restored_media(b"/cache/romm/a.png", b"/old/a.png", b"/cache/romm"),
            Some(b"/old/a.png".to_vec())
        );
        assert_eq!(
            restored_media(b"/other/a.png", b"/old/a.png", b"/cache/romm"),
            None
        );
        assert_eq!(
            restored_media(b"/cache/romm2/a.png", b"/old/a.png", b"/cache/romm"),
            None
        );
        assert_eq!(recovery_folder(b"/data/", b"nes"), b"/data/recovery/nes");
        assert_eq!(
            recovery_relative(b"/roms/nes/folder/game.zip", b"/roms/nes", b"/home/me"),
            b"./folder/game.xml"
        );
        assert_eq!(
            recovery_relative(b"/roms/nes/game.zip", b"/roms/nes", b"/home/me"),
            b"./game.xml"
        );
        assert_eq!(damaged_path(b"/g/gamelist.xml"), b"/g/gamelist.xml.damaged");
    }
}
