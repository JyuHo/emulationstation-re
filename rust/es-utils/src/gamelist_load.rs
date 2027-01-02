//! Finds the games that `gamelist.xml` describes, and adds the ones that were not read on the disk.

use crate::case::lower;
use crate::path::{combine, extension, names, remove_common};
use crate::xml_tree::Tree;

/// The games of a system that are known, by their paths, and what ES does with them
pub trait Games {
    type Item: Copy;

    /// With whether it is a folder
    fn find(&self, path: &[u8]) -> Option<(Self::Item, bool)>;
    /// Adds a game or a folder, that is known by `key` from now on. Nothing if it is not a game: the BIOS of an arcade machine.
    fn add(
        &mut self,
        folder: Self::Item,
        path: &[u8],
        key: &[u8],
        is_folder: bool,
    ) -> Option<Self::Item>;
    /// The extension is in lower case.
    fn has_extension(&self, extension: &[u8]) -> bool;
    fn exists(&self, path: &[u8]) -> bool;
    /// The whole path of what the list has
    fn resolve(&self, path: &[u8]) -> Vec<u8>;
    /// Reads the fields of a game.
    fn load(&mut self, item: Self::Item, found: &Found);
    fn log(&self, is_error: bool, line: &[u8]);
}

/// A game in a list
pub struct Found<'a> {
    pub tree: &'a Tree,
    pub node: u32,
    /// The whole path that the list gives
    pub path: &'a [u8],
    pub is_folder: bool,
    /// From a recovery file: it is not yet in the list of the system.
    pub is_recovered: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Refusal {
    /// It has no place in the system, and the log says why.
    NoPlace,
    NotAGame,
}

/// Finds a game, or adds it with the folders that lead to it. A folder is only found. `root`: the folder of the system
pub fn place<G: Games>(
    games: &mut G,
    root: (G::Item, &[u8]),
    path: &[u8],
    is_folder: bool,
) -> Result<G::Item, Refusal> {
    if let Some((item, _)) = games.find(path) {
        return Ok(item);
    }
    let refuse = |games: &G, line: &[u8]| {
        games.log(false, line);
        Err(Refusal::NoPlace)
    };
    let Some(inside) = remove_common(path, root.1) else {
        let line = [
            b"File path \"",
            path,
            b"\" is outside system path \"",
            root.1,
            b"\"",
        ];
        return refuse(games, &line.concat());
    };

    let (mut folder, mut folder_path) = (root.0, root.1.to_vec());
    let mut names = names(inside).peekable();
    while let Some(name) = names.next() {
        let key = combine(&folder_path, name);
        let known = games.find(&key);
        match known {
            Some((item, false)) => return Ok(item),
            Some((item, true)) => folder = item,
            None => {}
        }
        let is_last = names.peek().is_none();
        if is_folder && (is_last || known.is_none()) {
            return refuse(
                games,
                b"gameList: folder doesn't already exist, won't create",
            );
        }
        if is_last {
            if !games.has_extension(&lower(extension(path, true))) {
                return refuse(
                    games,
                    b"gameList: file extension is not known by systemlist",
                );
            }
            return games
                .add(folder, path, &key, false)
                .ok_or(Refusal::NotAGame);
        }
        if known.is_none() {
            folder = games
                .add(folder, &key, &key, true)
                .ok_or(Refusal::NoPlace)?;
        }
        folder_path = key;
    }
    Err(Refusal::NoPlace)
}

/// Where the games that are not known yet can come from
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Source {
    /// The list has all the games: the disk was not read.
    List,
    /// The disk was read, up to this number of folders below the one of the system. Zero: no limit
    Disk(usize),
    /// The list comes from another program, with games that are new.
    Request,
}

fn is_there(games: &impl Games, path: &[u8]) -> bool {
    games.has_extension(&lower(extension(path, true))) && games.exists(path)
}

/// Reads the games of a list.
pub fn load<G: Games>(
    tree: &Tree,
    list: u32,
    root: (G::Item, &[u8]),
    source: Source,
    is_recovered: bool,
    games: &mut G,
) {
    let mut next = tree.first_child(list);
    while next != 0 {
        let node = next;
        next = tree.next(node);
        let is_folder = match tree.name(node) {
            b"folder" => true,
            b"game" => false,
            _ => continue,
        };
        let path = games.resolve(tree.text(tree.child(node, b"path")));
        let can_add = match source {
            Source::List => true,
            // the disk was not read as far as there
            Source::Disk(depth) => {
                let inside = remove_common(&path, root.1);
                depth > 0
                    && inside.is_some_and(|inside| names(inside).count() > depth + 1)
                    && is_there(games, &path)
            }
            Source::Request => is_there(games, &path),
        };

        let known = games.find(&path).map(|(item, _)| item);
        let item = match known {
            Some(item) => Ok(item),
            None if can_add => place(games, root, &path, is_folder),
            None => {
                let line = [
                    b"File \"",
                    &path[..],
                    b"\" does not exist or is arcade asset ! Ignoring.",
                ];
                games.log(false, &line.concat());
                continue;
            }
        };
        match item {
            Ok(item) => {
                let path = &path;
                let found = Found {
                    tree,
                    node,
                    path,
                    is_folder,
                    is_recovered,
                };
                games.load(item, &found);
            }
            Err(Refusal::NoPlace) => {
                let line = [
                    b"Error finding/creating FileData for \"",
                    &path[..],
                    b"\", skipping.",
                ];
                games.log(true, &line.concat());
            }
            Err(Refusal::NotAGame) => {}
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;
    use std::collections::HashMap;

    #[derive(Default)]
    struct Known {
        items: HashMap<Vec<u8>, (usize, bool)>,
        parents: Vec<usize>,
        loaded: Vec<usize>,
        log: RefCell<Vec<String>>,
    }

    impl Known {
        fn new(paths: &[(&str, bool)]) -> Self {
            let mut known = Self::default();
            for (path, is_folder) in paths {
                known.add(0, path.as_bytes(), path.as_bytes(), *is_folder);
            }
            known
        }
    }

    impl Games for Known {
        type Item = usize;

        fn find(&self, path: &[u8]) -> Option<(usize, bool)> {
            self.items.get(path).copied()
        }

        fn add(
            &mut self,
            folder: usize,
            path: &[u8],
            key: &[u8],
            is_folder: bool,
        ) -> Option<usize> {
            if path.ends_with(b"bios.zip") {
                return None;
            }
            let item = self.parents.len();
            self.parents.push(folder);
            self.items.insert(key.into(), (item, is_folder));
            Some(item)
        }

        fn has_extension(&self, extension: &[u8]) -> bool {
            extension == b".zip"
        }

        fn exists(&self, path: &[u8]) -> bool {
            !path.ends_with(b"gone.zip")
        }

        fn resolve(&self, path: &[u8]) -> Vec<u8> {
            path.strip_prefix(b"./")
                .map_or(path.into(), |rest| combine(b"/r", rest))
        }

        fn load(&mut self, item: usize, _: &Found) {
            self.loaded.push(item);
        }

        fn log(&self, _: bool, line: &[u8]) {
            self.log
                .borrow_mut()
                .push(String::from_utf8_lossy(line).into());
        }
    }

    #[test]
    fn places() {
        let mut games = Known::new(&[("/r", true), ("/r/a.zip", false), ("/r/f", true)]);
        let mut place =
            |path: &str, is_folder| place(&mut games, (0, b"/r"), path.as_bytes(), is_folder);
        assert_eq!(place("/r/a.zip", false), Ok(1));
        assert_eq!(place("/r/a.zip/inside.zip", false), Ok(1));
        assert_eq!(place("/r/f", true), Ok(2));
        assert_eq!(place("/r/new/b.ZIP", false), Ok(4));
        assert_eq!(place("/r/new/c.zip", false), Ok(5));
        assert_eq!(place("/r/bios.zip", false), Err(Refusal::NotAGame));
        for (path, is_folder) in [
            ("/r/x", true),
            ("/r/f/x", true),
            ("/r/b.txt", false),
            ("/other/a.zip", false),
            ("/r", true),
        ] {
            assert_eq!(place(path, is_folder).is_ok(), path == "/r", "{path}");
        }
        assert_eq!(games.parents, [0, 0, 0, 0, 3, 3]);
        assert_eq!(games.log.borrow().len(), 4);
    }

    #[test]
    fn lists() {
        let text = "<gameList><game><path>./a.zip</path></game><other/><folder><path>./f</path></folder>\
            <game><path>./n.zip</path></game><game><path>./f/g/n.zip</path></game><game><path>./gone.zip</path></game>\
            <game><path>./bios.zip</path></game><game/></gameList>";
        let load = |source| {
            let mut games = Known::new(&[("/r", true), ("/r/a.zip", false), ("/r/f", true)]);
            let tree = Tree::parse(text.into(), false).0;
            let list = tree.child(0, b"gameList");
            super::load(&tree, list, (0, b"/r"), source, false, &mut games);
            (games.loaded, games.log.into_inner().len())
        };
        assert_eq!(load(Source::Disk(0)), (vec![1, 2], 5));
        assert_eq!(load(Source::Disk(1)), (vec![1, 2, 4], 4));
        assert_eq!(load(Source::Request), (vec![1, 2, 3, 5], 2));
        assert_eq!(load(Source::List), (vec![1, 2, 3, 5, 6], 2));
    }
}
