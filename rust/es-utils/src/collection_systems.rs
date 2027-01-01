//! The collections as systems: which ones there are, where they are shown, and what changes in them with a game.

use crate::case::lower;
use crate::collections::name_of_file;
use crate::disk::{self, to_path, Cache};
use crate::files::{lines, read_text};
use crate::path::generic;
use crate::path::{extension, file_name};
use crate::text::split;
use crate::xml;
use std::collections::HashSet;

fn exists(path: &[u8], cache: Option<&Cache>) -> bool {
    cache
        .map_or_else(|| disk::state(path), |cache| cache.state(path))
        .exists
}

fn visible(folder: &[u8], cache: Option<&Cache>) -> impl Iterator<Item = disk::Item> {
    let items = disk::list(folder, cache).into_iter();
    items.filter(|item| !disk::is_hidden(&item.path))
}

/// The theme folders of the declarations whose `is_custom` is `custom` (all of them when `None`), in their order.
pub fn theme_folders(decls: &[(bool, &[u8])], custom: Option<bool>) -> Vec<Vec<u8>> {
    decls
        .iter()
        .filter(|(is_custom, _)| match custom {
            Some(wanted) => *is_custom == wanted,
            None => true,
        })
        .map(|(_, folder)| folder.to_vec())
        .collect()
}

/// The folders of the theme that no system or collection uses, in the order of the theme.
pub fn unused_theme_folders(theme: &[&[u8]], used: &[&[u8]]) -> Vec<Vec<u8>> {
    let used: HashSet<&[u8]> = used.iter().copied().collect();
    theme
        .iter()
        .filter(|name| !used.contains(**name))
        .map(|name| name.to_vec())
        .collect()
}

/// Whether the theme has this folder.
pub fn theme_folder_exists(folders: &[&[u8]], folder: &[u8]) -> bool {
    folders.iter().any(|other| *other == folder)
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

fn joined(folder: &[u8], name: &[u8], suffix: &[u8]) -> Vec<u8> {
    let mut path = folder.to_vec();
    path.extend_from_slice(name);
    path.extend_from_slice(suffix);
    path
}

/// The folder of the collections of the user.
pub fn collections_folder(data_path: &[u8]) -> Vec<u8> {
    generic(&[data_path, b"/collections"].concat()).into_owned()
}

/// The file of a dynamic collection.
pub fn filtered_path(data_path: &[u8], name: &[u8]) -> Vec<u8> {
    joined(
        &[collections_folder(data_path), b"/".to_vec()].concat(),
        name,
        b".xcc",
    )
}

/// The file of the games of a custom collection.
pub fn custom_config_path(data_path: &[u8], name: &[u8]) -> Vec<u8> {
    joined(
        &[collections_folder(data_path), b"/custom-".to_vec()].concat(),
        name,
        b".cfg",
    )
}

/// The name of a dynamic collection, from the attribute of its root or the name of its file.
pub fn filter_name<'a>(attribute: Option<&'a [u8]>, file: &'a [u8]) -> &'a [u8] {
    match attribute {
        Some(name) => name,
        None => crate::path::stem(file),
    }
}

/// Whether a new dynamic collection made from a system keeps only that system.
pub fn selects_system(name: &[u8], is_collection: bool, is_game_system: bool) -> bool {
    !is_collection && is_game_system && name != b"all"
}

/// Whether a file of a system goes in the automatic collections.
pub fn in_auto_collections(name: &[u8], is_game_system: bool, platform_ignore: bool) -> bool {
    name != b"kodi" && is_game_system && !platform_ignore
}

/// Whether a system is hidden in the automatic collections.
pub fn hidden_system(hidden_setting: &[u8], show_hidden: bool, name: &[u8]) -> bool {
    if show_hidden {
        return false;
    }
    let mut is_hidden = false;
    split(hidden_setting, b';', false, |item| {
        is_hidden |= item == name
    });
    is_hidden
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
    fn theme_folders_and_unused() {
        let decls = [
            (true, &b"custom-collections"[..]),
            (false, &b"auto-allgames"[..]),
            (true, &b"Mine"[..]),
        ];
        assert_eq!(
            theme_folders(&decls, Some(true)),
            [b"custom-collections".to_vec(), b"Mine".to_vec()]
        );
        assert_eq!(
            theme_folders(&decls, Some(false)),
            [b"auto-allgames".to_vec()]
        );
        assert_eq!(theme_folders(&decls, None).len(), 3);
        let theme = [&b"snes"[..], b"nes", b"snes", b"unused"];
        let used = [&b"nes"[..], b"custom-collections"];
        assert_eq!(
            unused_theme_folders(&theme, &used),
            [b"snes".to_vec(), b"snes".to_vec(), b"unused".to_vec()]
        );
        assert!(theme_folder_exists(&theme, b"nes"));
        assert!(!theme_folder_exists(&theme, b"gb"));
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
    #[test]
    fn paths_and_collection_rules() {
        assert_eq!(collections_folder(b"/data/"), b"/data/collections");
        assert_eq!(
            filtered_path(b"/data", b"mine"),
            b"/data/collections/mine.xcc"
        );
        assert_eq!(
            custom_config_path(b"/data/", b"mine"),
            b"/data/collections/custom-mine.cfg"
        );
        assert_eq!(filter_name(Some(b"Named"), b"/x/file.xcc"), b"Named");
        assert_eq!(filter_name(None, b"/x/file.xcc"), b"file");
        assert!(selects_system(b"snes", false, true));
        assert!(!selects_system(b"all", false, true));
        assert!(!selects_system(b"snes", true, true));
        assert!(!selects_system(b"snes", false, false));
        assert!(in_auto_collections(b"Mario", true, false));
        assert!(!in_auto_collections(b"kodi", true, false));
        assert!(!in_auto_collections(b"Mario", true, true));
        assert!(hidden_system(b"nes;snes", false, b"snes"));
        assert!(!hidden_system(b"nes;snes", true, b"snes"));
        assert!(!hidden_system(b"nes", false, b"snes2"));
        assert!(!hidden_system(b"", false, b""));
    }
}
