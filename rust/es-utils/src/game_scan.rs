//! The games that are in the folder of a system: its files, and the folders below that have some.

use crate::case::lower;
use crate::disk::{self, Cache};
use crate::path::{extension, file_name};

/// Folders of medias, where ES never looks for games
const NOT_GAMES: [&[u8]; 11] = [
    b"media",
    b"medias",
    b"images",
    b"manuals",
    b"videos",
    b"assets",
    b"html_arrm",
    b"bezels",
    b"fonts",
    b"logs",
    b"screenshots",
];

pub struct Rules<'a> {
    pub system: &'a [u8],
    pub shows_hidden: bool,
    /// Reads the folders of medias too, so that the disk answers faster later
    pub reads_medias: bool,
    /// Zero: no limit
    pub max_depth: usize,
    pub cache: Option<&'a Cache>,
}

/// A game, or a folder that has some
#[derive(Debug, PartialEq, Eq)]
pub struct Found {
    pub path: Vec<u8>,
    /// The place of its folder in the list, that is before it. Nothing: the folder of the system
    pub parent: Option<usize>,
    pub is_folder: bool,
}

impl Rules<'_> {
    /// Whether a folder has nothing to give. `name` is in lower case.
    fn is_left_out(&self, path: &[u8], name: &[u8]) -> bool {
        // the pictures of the arcade games
        if name == b"artwork" {
            return true;
        }
        let is_downloaded = name.starts_with(b"downloaded_");
        if self.reads_medias {
            match name {
                b"media" | b"medias" => disk::walk(path, false, self.cache, &mut |_| {}),
                b"manuals" | b"images" | b"videos" => drop(disk::list(path, self.cache)),
                _ if is_downloaded => drop(disk::list(path, self.cache)),
                _ => {}
            }
        }
        is_downloaded
            || name.starts_with(b".")
            || NOT_GAMES.contains(&name)
            // too many files, that are not games
            || self.system == b"wiiu" && matches!(name, b"content" | b"meta")
            || self.system == b"vpinball" && name == b"roms"
    }

    fn add(
        &self,
        folder: &[u8],
        parent: Option<usize>,
        depth: usize,
        is_game: &mut dyn FnMut(&[u8], &[u8]) -> bool,
        found: &mut Vec<Found>,
    ) {
        for item in disk::list(folder, self.cache) {
            if !self.shows_hidden && disk::is_hidden(&item.path) {
                continue;
            }
            // a folder can be a game too
            let is_folder = !is_game(&item.path, &lower(extension(&item.path, true)));
            if is_folder {
                let is_too_deep = self.max_depth > 0 && depth >= self.max_depth;
                if !item.is_folder
                    || self.is_left_out(&item.path, &lower(file_name(&item.path)))
                    || is_too_deep
                {
                    continue;
                }
            }
            let place = found.len();
            found.push(Found {
                path: item.path.clone(),
                parent,
                is_folder,
            });
            if is_folder {
                self.add(&item.path, Some(place), depth + 1, is_game, found);
                if found.len() == place + 1 {
                    found.pop();
                }
            }
        }
    }

    /// `is_game`: whether a path is the one of a game, from the path and its extension in lower case.
    pub fn scan(&self, folder: &[u8], is_game: &mut dyn FnMut(&[u8], &[u8]) -> bool) -> Vec<Found> {
        let mut found = Vec::new();
        let state = self
            .cache
            .map_or_else(|| disk::state(folder), |cache| cache.state(folder));
        if state.is_folder {
            self.add(folder, None, 0, is_game, &mut found);
        }
        found
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::os;
    use std::fs;

    #[test]
    fn games_and_folders() {
        let root = std::env::temp_dir().join(format!("es-scan-{}", std::process::id()));
        for path in [
            "a.ZIP",
            "text.txt",
            ".hidden.zip",
            "one/b.zip",
            "one/two/c.zip",
            "empty/none.txt",
            "Images/d.zip",
            "downloaded_x/e.zip",
            "folder.zip/f.zip",
            "content/g.zip",
        ] {
            let path = root.join(path);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(path, b"").unwrap();
        }
        let folder = os::path_bytes(&root).into_owned();
        let scan = |system: &str, shows_hidden, max_depth| {
            let rules = Rules {
                system: system.as_bytes(),
                shows_hidden,
                reads_medias: max_depth == 1,
                max_depth,
                cache: None,
            };
            let found = rules.scan(&folder, &mut |_, extension| extension == b".zip");
            for (place, item) in found.iter().enumerate() {
                let parent = item.parent.map_or(&folder, |parent| &found[parent].path);
                assert!(item.parent < Some(place) && item.path.starts_with(parent));
            }
            let name =
                |item: &Found| String::from_utf8_lossy(&item.path[folder.len() + 1..]).into();
            let mut names: Vec<String> = found.iter().map(name).collect();
            names.sort();
            names.join(" ")
        };
        let all = "a.ZIP content content/g.zip folder.zip one one/b.zip one/two one/two/c.zip";
        assert_eq!(scan("nes", false, 0), all);
        assert_eq!(scan("nes", true, 0), format!(".hidden.zip {all}"));
        assert_eq!(
            scan("nes", false, 1),
            "a.ZIP content content/g.zip folder.zip one one/b.zip"
        );
        assert_eq!(scan("wiiu", false, 1), "a.ZIP folder.zip one one/b.zip");
        fs::remove_dir_all(root).unwrap();
    }
}
