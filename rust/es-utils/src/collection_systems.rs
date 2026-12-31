//! The collections as systems: which ones there are, where they are shown, and what changes in them with a game.

use crate::case::lower;
use crate::collections::name_of_file;
use crate::disk::{self, to_path, Cache};
use crate::files::{lines, read_text};
use crate::path::{extension, file_name};
use crate::text::split;
use crate::xml;

fn exists(path: &[u8], cache: Option<&Cache>) -> bool {
    cache
        .map_or_else(|| disk::state(path), |cache| cache.state(path))
        .exists
}

fn visible(folder: &[u8], cache: Option<&Cache>) -> impl Iterator<Item = disk::Item> {
    let items = disk::list(folder, cache).into_iter();
    items.filter(|item| !disk::is_hidden(&item.path))
}

/// The names of the systems and of the collections that a theme draws, sorted: those of its `collections.info`, and the
/// ones of its folders.
pub fn of_theme(theme: &[u8], cache: Option<&Cache>) -> Vec<Vec<u8>> {
    let info = read_text(to_path(&[theme, b"/collections.info"].concat()));
    let named = lines(&info).filter(|line| !matches!(line, [] | [b'#' | b';' | b'/', ..]));
    let mut names: Vec<_> = named.map(<[u8]>::to_vec).collect();
    for item in visible(theme, cache).filter(|item| item.is_folder) {
        let name = file_name(&item.path);
        if exists(&[theme, b"/", name, b"/theme.xml"].concat(), cache) {
            names.push(name.to_vec());
        }
    }
    names.sort_unstable();
    names
}

/// The folders of the theme that the systems of an `es_systems.cfg` use.
pub fn themes_of_systems(file: &[u8]) -> Vec<Vec<u8>> {
    let mut themes = Vec::new();
    // without this file, there is no system
    let _ = xml::read_file(to_path(file), "systemList", |list| {
        let theme = |system: xml::Node| system.element(b"theme").map(|theme| theme.text().to_vec());
        themes.extend(
            list.elements(b"system")
                .map(|system| theme(system).unwrap_or_default()),
        );
    });
    themes
}

/// What is in the folder of the collections of the user: the name of each file, and the one of its collection.
pub fn of_user(folder: &[u8], cache: Option<&Cache>, mut add: impl FnMut(&[u8], Option<&[u8]>)) {
    for item in visible(folder, cache).filter(|item| !item.is_folder) {
        let is_file = match cache {
            Some(cache) => cache.state(&item.path),
            None => disk::state(&item.path),
        }
        .is_file;
        if is_file {
            let file = file_name(&item.path);
            add(file, name_of_file(file));
        }
    }
}

/// Whether the setting `HiddenExt` of a system, `zip;iso`, hides a file.
pub fn is_extension_hidden(setting: &[u8], file: &[u8]) -> bool {
    let wanted = lower(extension(file, true));
    let mut is_hidden = false;
    split(setting, b';', false, |hidden| {
        is_hidden |= wanted.strip_prefix(b".") == Some(&lower(hidden)[..]);
    });
    is_hidden
}

/// What decides where an enabled collection is shown.
#[derive(Clone, Copy)]
pub struct Shown<'a> {
    pub is_custom: bool,
    /// For a genre or an arcade system
    pub is_part: bool,
    /// The theme has a folder for it
    pub has_theme: bool,
    /// The theme has a logo for it
    pub has_logo: bool,
    /// Even without a game
    pub shows_empty: bool,
    pub is_empty: bool,
    /// `UseCustomCollectionsSystemEx`: `true`, `false`, or empty
    pub grouping: &'a [u8],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Place {
    Nowhere,
    /// Beside the systems
    Alone,
    /// In the one that has all the collections
    Together,
}

impl Shown<'_> {
    pub fn place(&self) -> Place {
        let can_be_grouped = self.is_custom || self.is_part && !self.has_theme && !self.has_logo;
        let is_alone = match self.grouping {
            b"false" => true,
            b"true" => false,
            _ => self.has_theme,
        };
        match can_be_grouped && !is_alone {
            true => Place::Together,
            false if self.is_empty && !self.shows_empty => Place::Nowhere,
            false => Place::Alone,
        }
    }
}

/// What a collection does when a game changed.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Change {
    Nothing,
    /// The game stays there: it is only described again
    Update,
    Add,
    Remove,
}

/// `can_be_added`: whether the automatic collections take this game.
pub fn follow(
    collection: &[u8],
    is_there: bool,
    is_favorite: bool,
    play_count: &[u8],
    can_be_added: bool,
) -> Change {
    match (collection, is_there) {
        (b"favorites", true) if !is_favorite => Change::Remove,
        (_, true) => Change::Update,
        (b"favorites", false) if is_favorite => Change::Add,
        // as a text, like in the lists
        (b"recent", false) if play_count > &b"0"[..] && can_be_added => Change::Add,
        _ => Change::Nothing,
    }
}

/// Where a collection is shown in the view: itself, or the bundle of custom collections, or the group of its system.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum View {
    System = 0,
    Bundle = 1,
    ParentGroup = 2,
}

/// Which system shows a collection's list (`CollectionSystemManager::getSystemToView`).
pub fn system_to_view(is_in_bundle: bool, is_collection: bool, is_group_child: bool) -> View {
    if is_in_bundle && is_collection {
        View::Bundle
    } else if is_group_child {
        View::ParentGroup
    } else {
        View::System
    }
}

/// A setting like `a,b,c` without this name, sorted. `None` if it is not there.
pub fn without(setting: &[u8], name: &[u8]) -> Option<Vec<u8>> {
    let mut names = Vec::new();
    split(setting, b',', true, |name| names.push(name.to_vec()));
    let place = names.iter().position(|other| other == name)?;
    names.remove(place);
    names.sort_unstable();
    Some(names.join(&b','))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::os::OsStrExt;
    use std::fs;

    #[test]
    fn files() {
        let folder = std::env::temp_dir().join(format!("es-collections-{}", std::process::id()));
        for name in ["nes", "snes", ".git", "art"] {
            fs::create_dir_all(folder.join(name)).unwrap();
        }
        for name in ["nes/theme.xml", "snes/theme.xml", ".git/theme.xml"] {
            fs::write(folder.join(name), "").unwrap();
        }
        fs::write(folder.join("collections.info"), "# one\n\nracing\n;a\n/b\n").unwrap();
        fs::write(folder.join("custom-mine.cfg"), "").unwrap();
        let systems = "<systemList><system><theme>nes</theme></system><system/></systemList>";
        fs::write(folder.join("es_systems.cfg"), systems).unwrap();
        let path = folder.as_os_str().as_bytes();
        for cache in [None, Some(&Cache::default())] {
            assert_eq!(of_theme(path, cache), [&b"nes"[..], b"racing", b"snes"]);
            let mut found = Vec::new();
            of_user(path, cache, |file, name| {
                found.push((file.to_vec(), name.map(<[u8]>::to_vec)));
            });
            found.sort();
            let mine = (b"custom-mine.cfg".to_vec(), Some(b"mine".to_vec()));
            assert_eq!(found.len(), 3);
            assert_eq!(found[1], mine);
            assert!(found[0].1.is_none() && found[2].1.is_none());
        }
        let used = themes_of_systems(&[path, b"/es_systems.cfg"].concat());
        assert_eq!(used, [&b"nes"[..], b""]);
        assert!(themes_of_systems(b"/none").is_empty() && of_theme(b"/none", None).is_empty());
        fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn places() {
        let part = Shown {
            is_custom: false,
            is_part: true,
            has_theme: false,
            has_logo: false,
            shows_empty: false,
            is_empty: false,
            grouping: b"",
        };
        assert_eq!(part.place(), Place::Together);
        let logo = Shown {
            has_logo: true,
            ..part
        };
        assert_eq!(logo.place(), Place::Alone);
        let empty = Shown {
            is_empty: true,
            ..logo
        };
        assert_eq!(empty.place(), Place::Nowhere);
        let custom = |has_theme, grouping| Shown {
            is_custom: true,
            shows_empty: true,
            has_theme,
            grouping,
            ..part
        };
        assert_eq!(custom(true, b"").place(), Place::Alone);
        assert_eq!(custom(true, b"true").place(), Place::Together);
        assert_eq!(custom(false, b"false").place(), Place::Alone);
    }

    #[test]
    fn changes() {
        assert_eq!(follow(b"favorites", true, false, b"", true), Change::Remove);
        assert_eq!(follow(b"favorites", false, true, b"", false), Change::Add);
        assert_eq!(follow(b"recent", false, false, b"2", true), Change::Add);
        assert_eq!(
            follow(b"recent", false, false, b"2", false),
            Change::Nothing
        );
        assert_eq!(follow(b"recent", true, false, b"0", false), Change::Update);
        assert_eq!(follow(b"mine", false, true, b"2", true), Change::Nothing);
    }

    #[test]
    fn settings() {
        assert_eq!(without(b"c,,b,a", b"b").unwrap(), b"a,c");
        assert_eq!(without(b"a,b", b"c"), None);
        assert_eq!(without(b"a", b"a").unwrap(), b"");
        assert!(is_extension_hidden(b"iso;ZIP", b"/roms/a.Zip"));
        assert!(!is_extension_hidden(b"iso", b"/roms/a.zip"));
        assert!(!is_extension_hidden(b"", b"/roms/a.zip"));
    }

    #[test]
    fn view_of_a_collection() {
        assert_eq!(system_to_view(true, true, true), View::Bundle);
        assert_eq!(system_to_view(true, false, true), View::ParentGroup);
        assert_eq!(system_to_view(false, true, true), View::ParentGroup);
        assert_eq!(system_to_view(false, true, false), View::System);
        assert_eq!(system_to_view(false, false, false), View::System);
    }
}
