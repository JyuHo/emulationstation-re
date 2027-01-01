//! The default version of a parent/clone group, its versions and their names, and the parent of their media.
//! The objects, metadata and files stay in C++: the rules ask them through [`Host`].

use crate::game_flags;
use crate::game_name;
use crate::game_versions::{self, Listed};
use crate::language;
use crate::metadata::Id;
use crate::path;
use std::collections::HashMap;

pub const TYPE_GAME: u8 = 1;

pub trait Host {
    type Node: Copy + Eq + std::hash::Hash;
    type Environment: Copy;

    fn grouping_enabled(&self) -> bool;
    fn source_file(&self, file: Self::Node) -> Option<Self::Node>;
    fn system(&self, file: Self::Node) -> Option<Self::Node>;
    fn root_folder(&self, system: Self::Node) -> Option<Self::Node>;
    fn find_parent_game(&self, root: Self::Node, game: Self::Node) -> Option<Self::Node>;
    fn find_child_games(&self, root: Self::Node, game: Self::Node) -> Vec<Self::Node>;
    fn file_type(&self, file: Self::Node) -> u8;
    fn file_path(&self, file: Self::Node) -> Vec<u8>;
    fn display_name(&self, file: Self::Node) -> Vec<u8>;
    fn metadata(&self, file: Self::Node, id: Id) -> Vec<u8>;
    fn set_metadata(&self, file: Self::Node, id: Id, value: &[u8]);
    fn has_platform_arcade(&self, system: Self::Node) -> bool;
    fn has_platform_neogeo(&self, system: Self::Node) -> bool;
    fn mame_clone_of(&self, stem: &[u8]) -> Vec<u8>;
    fn environment(&self, file: Self::Node) -> Option<Self::Environment>;
    fn system_environment(&self, system: Self::Node) -> Option<Self::Environment>;
    fn env_start_path(&self, env: Self::Environment) -> Vec<u8>;
    fn env_extension_count(&self, env: Self::Environment) -> usize;
    fn env_extension_at(&self, env: Self::Environment, index: usize) -> Vec<u8>;
    fn bool_setting(&self, system: Self::Node, name: &[u8]) -> bool;
    fn detect_language_and_region(&self, file: Self::Node, overwrite: bool);
    fn locale(&self) -> Vec<u8>;
    fn save_state_enabled(&self, file: Self::Node) -> bool;
    fn save_state_exists(&self, file: Self::Node, system: Self::Node) -> bool;
    fn system_cheevos_supported(&self, system: Self::Node) -> bool;
    fn node_number(&self, node: Self::Node) -> usize;
}

/// The parent of a game in its system, as the index of the folder of the system finds it. `None` when the
/// grouping is disabled or the game has no parent.
pub fn parent_game<H: Host>(host: &H, game: H::Node) -> Option<H::Node> {
    if !host.grouping_enabled() {
        return None;
    }
    let system = host.system(game)?;
    let root = host.root_folder(system)?;
    host.find_parent_game(root, game)
}

/// The versions of a game that have it as their parent, in the order of the index.
pub fn child_games<H: Host>(host: &H, game: H::Node) -> Vec<H::Node> {
    if !host.grouping_enabled() {
        return Vec::new();
    }
    let Some(system) = host.system(game) else {
        return Vec::new();
    };
    let Some(root) = host.root_folder(system) else {
        return Vec::new();
    };
    host.find_child_games(root, game)
}

/// The parent version of the media of a game: the parent of its source, or `None` for a folder/placeholder.
pub fn media_parent<H: Host>(host: &H, file: H::Node) -> Option<H::Node> {
    if host.file_type(file) != TYPE_GAME {
        return None;
    }
    let source = host.source_file(file)?;
    parent_game(host, source)
}

/// The parent of the group of a game, or its source when it has no parent.
pub fn version_group_parent<H: Host>(host: &H, file: H::Node) -> H::Node {
    // A null source is not expected; guard it instead of dereferencing null as the old code did.
    let source = host.source_file(file).unwrap_or(file);
    parent_game(host, source).unwrap_or(source)
}

fn find_group_default_version<H: Host>(host: &H, parent: H::Node) -> Option<H::Node> {
    let children = child_games(host, parent);
    if children.is_empty() {
        return None;
    }

    let default_path = host.metadata(parent, Id::DefaultVersion);
    for child in children {
        if !default_path.is_empty() && host.file_path(child) == default_path {
            return Some(child);
        }
    }
    Some(parent)
}

/// Whether the game is the entry that shows its group: the parent or its default version.
pub fn has_versions<H: Host>(host: &H, file: H::Node) -> bool {
    if host.file_type(file) != TYPE_GAME {
        return false;
    }

    let source = host.source_file(file);
    let parent = version_group_parent(host, file);
    let default_version = find_group_default_version(host, parent);
    match default_version {
        Some(default) => source == Some(parent) || source == Some(default),
        None => false,
    }
}

/// The version that represents the group of a game, or the game itself when it has no other versions.
pub fn default_version<H: Host>(host: &H, file: H::Node) -> H::Node {
    let found = if has_versions(host, file) {
        find_group_default_version(host, version_group_parent(host, file))
    } else {
        None
    };

    match found {
        None => file,
        Some(default) => {
            if host.source_file(file) == Some(default) {
                file
            } else {
                default
            }
        }
    }
}

/// Makes a version the default one of its group. `None` selects the parent.
pub fn set_default_version<H: Host>(host: &H, file: H::Node, version: Option<H::Node>) {
    let parent = version_group_parent(host, file);
    let source = version.and_then(|version| host.source_file(version));

    let value: Vec<u8> = match source {
        None => Vec::new(),
        Some(source) if source == parent => Vec::new(),
        Some(source) => host.file_path(source),
    };

    if host.metadata(parent, Id::DefaultVersion) != value {
        host.set_metadata(parent, Id::DefaultVersion, &value);
    }
}

/// Whether the version selector is shown at launch for the system of the game.
pub fn ask_version_at_launch<H: Host>(host: &H, file: H::Node) -> bool {
    let system = host
        .source_file(file)
        .and_then(|source| host.system(source));
    match system {
        Some(system) => host.bool_setting(system, b"ShowVersionSelectorOnLaunch"),
        None => false,
    }
}

struct VersionData {
    path: Vec<u8>,
    parent: Vec<u8>,
    clone_of: Vec<u8>,
    folder: Vec<u8>,
    extensions: Vec<Vec<u8>>,
}

fn version_data<H: Host>(host: &H, game: H::Node) -> VersionData {
    let path = host.file_path(game);
    let parent = host.metadata(game, Id::ParentGame);
    let system = host.system(game);

    let mut clone_of = Vec::new();
    let mut folder = Vec::new();
    let mut extensions = Vec::new();

    let needs_clone_of = if !parent.is_empty() {
        false
    } else {
        match system {
            None => false,
            Some(system) => host.has_platform_arcade(system) || host.has_platform_neogeo(system),
        }
    };

    if needs_clone_of {
        // Arcade systems: the parent of a MAME clone is the cloneof set of arcaderoms.xml.
        clone_of = host.mame_clone_of(path::stem(&path));
        if !clone_of.is_empty() {
            match host.environment(game) {
                None => clone_of.clear(),
                Some(env) => {
                    folder = host.env_start_path(env);
                    let count = host.env_extension_count(env);
                    extensions.reserve(count);
                    for index in 0..count {
                        extensions.push(host.env_extension_at(env, index));
                    }
                }
            }
        }
    }

    VersionData {
        path,
        parent,
        clone_of,
        folder,
        extensions,
    }
}

/// The place of the parent of each game, or `None`. The `VersionTexts` preparation of the old C++ is done here:
/// explicit `<parent>` paths, arcade clone names and the folder/extensions of the system.
pub fn versions_parents<H: Host>(host: &H, games: &[H::Node]) -> Vec<Option<usize>> {
    let data: Vec<VersionData> = games.iter().map(|game| version_data(host, *game)).collect();
    let views: Vec<game_versions::Game<'_>> = data
        .iter()
        .map(|version| game_versions::Game {
            path: &version.path,
            parent: &version.parent,
            clone_of: &version.clone_of,
            folder: &version.folder,
            extensions: version.extensions.iter().map(Vec::as_slice).collect(),
        })
        .collect();
    game_versions::parents(&views)
}

/// Whether the cursor entry stands for this game: the same game, or the entry of its group.
pub fn is_entry_of<H: Host>(host: &H, cursor: H::Node, game: H::Node) -> bool {
    if host.source_file(cursor) == host.source_file(game) {
        return true;
    }

    has_versions(host, cursor)
        && version_group_parent(host, cursor) == version_group_parent(host, game)
}

/// The parent and its versions, the default version first so that a single press picks it.
pub fn versions_of<H: Host>(host: &H, game: H::Node) -> Vec<H::Node> {
    let parent = version_group_parent(host, game);
    let mut versions = vec![parent];
    versions.extend(child_games(host, parent));

    let default = default_version(host, parent);
    if let Some(default_source) = host.source_file(default) {
        if let Some(index) = versions
            .iter()
            .position(|version| *version == default_source)
        {
            if index > 0 {
                let chosen = versions.remove(index);
                versions.insert(0, chosen);
            }
        }
    }

    versions
}

/// The extensions of the games a `<parent>` can point to: those of the system of the source.
pub fn parent_extensions<H: Host>(host: &H, game: Option<H::Node>) -> Vec<Vec<u8>> {
    let Some(game) = game else {
        return Vec::new();
    };
    let Some(source) = host.source_file(game) else {
        return Vec::new();
    };
    let Some(system) = host.system(source) else {
        return Vec::new();
    };
    let Some(env) = host.system_environment(system) else {
        return Vec::new();
    };
    let count = host.env_extension_count(env);
    (0..count)
        .map(|index| host.env_extension_at(env, index))
        .collect()
}

/// The name of a version: its metadata name, or its display name when it has none.
pub fn label<H: Host>(host: &H, version: H::Node) -> Vec<u8> {
    let name = host.metadata(version, Id::Name);
    if name.is_empty() {
        host.display_name(version)
    } else {
        name
    }
}

/// The badges of a version: favorite, region flag, save states and achievements, joined by two spaces.
pub fn badges<H: Host>(host: &H, version: H::Node) -> Vec<u8> {
    let mut badges: Vec<Vec<u8>> = Vec::new();

    if game_flags::is_favorite(&host.metadata(version, Id::Favorite)) {
        badges.push("\u{F006}".as_bytes().to_vec());
    }

    host.detect_language_and_region(version, false);
    let language = host.metadata(version, Id::Language);
    let region = host.metadata(version, Id::Region);
    let locale = host.locale();
    let flag_language = language::flag(&language, &region, &locale);
    let flag = game_name::flag(&flag_language);
    if !flag.is_empty() {
        badges.push(flag.into_bytes());
    }

    let system = host
        .source_file(version)
        .and_then(|source| host.system(source));
    if host.save_state_enabled(version)
        && system.is_some_and(|system| host.save_state_exists(version, system))
    {
        badges.push("\u{F0C7}".as_bytes().to_vec());
    }

    let cheevos_id = host.metadata(version, Id::CheevosId);
    if game_flags::has_cheevos(&cheevos_id) {
        let has_cheevos = host
            .source_file(version)
            .and_then(|source| host.system(source))
            .is_some_and(|system| host.system_cheevos_supported(system));
        if has_cheevos {
            badges.push("\u{F091}".as_bytes().to_vec());
        }
    }

    let mut text = Vec::new();
    for badge in badges {
        if !text.is_empty() {
            text.extend_from_slice(b"  ");
        }
        text.extend_from_slice(&badge);
    }
    text
}

/// The versions of a listing that its group entry hides. Empty when the grouping is disabled.
pub fn hidden_versions<H: Host>(host: &H, items: &[H::Node], is_collection: bool) -> Vec<H::Node> {
    if !host.grouping_enabled() {
        return Vec::new();
    }

    let mut versions = Vec::new();
    let mut listed = Vec::new();
    let mut defaults: HashMap<H::Node, H::Node> = HashMap::new();

    for item in items {
        let source = if host.file_type(*item) == TYPE_GAME {
            host.source_file(*item)
        } else {
            None
        };
        let Some(source) = source else {
            continue;
        };
        let parent = version_group_parent(host, source);
        if parent == source && child_games(host, source).is_empty() {
            continue;
        }

        let default = match defaults.get(&parent) {
            Some(default) => *default,
            None => {
                let version = default_version(host, parent);
                let default = host.source_file(version).unwrap_or(parent);
                defaults.insert(parent, default);
                default
            }
        };

        versions.push(source);
        listed.push(Listed {
            version: host.node_number(source),
            parent: host.node_number(parent),
            default: host.node_number(default),
        });
    }

    let are_hidden = game_versions::hidden(&listed, is_collection);
    versions
        .into_iter()
        .zip(are_hidden)
        .filter_map(|(version, hidden)| hidden.then_some(version))
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;
    use std::collections::HashSet;

    #[derive(Clone, Default)]
    struct Environment {
        start_path: Vec<u8>,
        extensions: Vec<Vec<u8>>,
    }

    #[derive(Clone, Default)]
    struct File {
        kind: u8,
        path: Vec<u8>,
        display_name: Vec<u8>,
        metadata: HashMap<u8, Vec<u8>>,
        source: Option<usize>,
        system: Option<usize>,
        parent: Option<usize>,
        children: Vec<usize>,
        arcade: bool,
        neogeo: bool,
        clone_of: Vec<u8>,
        env: Option<Environment>,
        detect: bool,
    }

    struct Model {
        grouping: bool,
        files: RefCell<Vec<File>>,
        settings: HashMap<Vec<u8>, bool>,
        save_enabled: HashSet<usize>,
        save_exists: HashSet<usize>,
        cheevos: HashSet<usize>,
        calls: RefCell<Vec<String>>,
    }

    impl Host for Model {
        type Node = usize;
        type Environment = usize;

        fn grouping_enabled(&self) -> bool {
            self.grouping
        }
        fn source_file(&self, file: usize) -> Option<usize> {
            Some(self.files.borrow()[file].source.unwrap_or(file))
        }
        fn system(&self, file: usize) -> Option<usize> {
            self.files.borrow()[file].system
        }
        fn root_folder(&self, system: usize) -> Option<usize> {
            Some(system + 1000)
        }
        fn find_parent_game(&self, _root: usize, game: usize) -> Option<usize> {
            self.files.borrow()[game].parent
        }
        fn find_child_games(&self, _root: usize, game: usize) -> Vec<usize> {
            self.files.borrow()[game].children.clone()
        }
        fn file_type(&self, file: usize) -> u8 {
            self.files.borrow()[file].kind
        }
        fn file_path(&self, file: usize) -> Vec<u8> {
            self.files.borrow()[file].path.clone()
        }
        fn display_name(&self, file: usize) -> Vec<u8> {
            self.files.borrow()[file].display_name.clone()
        }
        fn metadata(&self, file: usize, id: Id) -> Vec<u8> {
            self.files.borrow()[file]
                .metadata
                .get(&(id as u8))
                .cloned()
                .unwrap_or_default()
        }
        fn set_metadata(&self, file: usize, id: Id, value: &[u8]) {
            self.calls.borrow_mut().push(format!("set:{id:?}"));
            self.files.borrow_mut()[file]
                .metadata
                .insert(id as u8, value.to_vec());
        }
        fn has_platform_arcade(&self, system: usize) -> bool {
            self.files.borrow()[system].arcade
        }
        fn has_platform_neogeo(&self, system: usize) -> bool {
            self.files.borrow()[system].neogeo
        }
        fn mame_clone_of(&self, stem: &[u8]) -> Vec<u8> {
            let files = self.files.borrow();
            files
                .iter()
                .find(|file| path::stem(&file.path) == stem)
                .map_or_else(Vec::new, |file| file.clone_of.clone())
        }
        fn environment(&self, file: usize) -> Option<usize> {
            if self.files.borrow()[file].env.is_some() {
                Some(file)
            } else {
                None
            }
        }
        fn system_environment(&self, system: usize) -> Option<usize> {
            if self.files.borrow()[system].env.is_some() {
                Some(system)
            } else {
                None
            }
        }
        fn env_start_path(&self, env: usize) -> Vec<u8> {
            self.files.borrow()[env]
                .env
                .as_ref()
                .map_or_else(Vec::new, |env| env.start_path.clone())
        }
        fn env_extension_count(&self, env: usize) -> usize {
            self.files.borrow()[env]
                .env
                .as_ref()
                .map_or(0, |env| env.extensions.len())
        }
        fn env_extension_at(&self, env: usize, index: usize) -> Vec<u8> {
            self.files.borrow()[env]
                .env
                .as_ref()
                .and_then(|env| env.extensions.get(index).cloned())
                .unwrap_or_default()
        }
        fn bool_setting(&self, system: usize, name: &[u8]) -> bool {
            let files = self.files.borrow();
            let mut key = files[system].path.clone();
            key.push(b'.');
            key.extend_from_slice(name);
            self.settings.get(&key).copied().unwrap_or(false)
        }
        fn detect_language_and_region(&self, file: usize, overwrite: bool) {
            let mut files = self.files.borrow_mut();
            let entry = &mut files[file];
            let language = entry.metadata.get(&(Id::Language as u8)).cloned();
            let region = entry.metadata.get(&(Id::Region as u8)).cloned();
            if !overwrite
                && (language.is_some_and(|v| !v.is_empty())
                    || region.is_some_and(|v| !v.is_empty()))
            {
                return;
            }
            if entry.detect {
                entry.metadata.insert(Id::Language as u8, b"fr".to_vec());
                entry.metadata.insert(Id::Region as u8, b"eu".to_vec());
            }
        }
        fn locale(&self) -> Vec<u8> {
            b"fr_FR".to_vec()
        }
        fn save_state_enabled(&self, file: usize) -> bool {
            self.save_enabled.contains(&file)
        }
        fn save_state_exists(&self, file: usize, system: usize) -> bool {
            system == self.files.borrow()[file].system.unwrap_or(usize::MAX)
                && self.save_exists.contains(&file)
        }
        fn system_cheevos_supported(&self, _system: usize) -> bool {
            self.cheevos.contains(&_system)
        }
        fn node_number(&self, node: usize) -> usize {
            node
        }
    }

    fn model(grouping: bool, files: Vec<File>) -> Model {
        Model {
            grouping,
            files: RefCell::new(files),
            settings: HashMap::new(),
            save_enabled: HashSet::new(),
            save_exists: HashSet::new(),
            cheevos: HashSet::new(),
            calls: RefCell::new(Vec::new()),
        }
    }

    #[test]
    fn default_version_and_versions_of() {
        let mut files = vec![
            File {
                kind: TYPE_GAME,
                path: b"/r/parent.zip".to_vec(),
                system: Some(0),
                children: vec![1, 2],
                env: Some(Environment {
                    start_path: b"/r".to_vec(),
                    extensions: vec![b".zip".to_vec(), b".7z".to_vec()],
                }),
                ..File::default()
            },
            File {
                kind: TYPE_GAME,
                path: b"/r/child.zip".to_vec(),
                system: Some(0),
                parent: Some(0),
                ..File::default()
            },
            File {
                kind: TYPE_GAME,
                path: b"/r/other.zip".to_vec(),
                system: Some(0),
                parent: Some(0),
                ..File::default()
            },
        ];
        files[1].metadata.insert(1, b"Child".to_vec());
        let host = model(true, files);
        assert!(has_versions(&host, 0));
        assert!(!has_versions(&host, 1));
        assert_eq!(default_version(&host, 1), 1);
        assert_eq!(versions_of(&host, 1), vec![0, 1, 2]);

        host.files.borrow_mut()[0]
            .metadata
            .insert(Id::DefaultVersion as u8, b"/r/other.zip".to_vec());
        assert_eq!(default_version(&host, 0), 2);
        assert_eq!(versions_of(&host, 1), vec![2, 0, 1]);
        assert!(!has_versions(&host, 1));
        assert!(has_versions(&host, 2));

        set_default_version(&host, 1, Some(1));
        assert_eq!(
            host.metadata(0, Id::DefaultVersion).as_slice(),
            b"/r/child.zip"
        );
        set_default_version(&host, 1, Some(0));
        assert!(host.metadata(0, Id::DefaultVersion).is_empty());
        set_default_version(&host, 1, None);
        assert!(host.metadata(0, Id::DefaultVersion).is_empty());

        assert!(is_entry_of(&host, 0, 1));
        assert!(is_entry_of(&host, 1, 1));
        assert!(!is_entry_of(&host, 2, 1));
    }

    #[test]
    fn labels_badges_and_extensions() {
        let files = vec![
            File {
                kind: TYPE_GAME,
                path: b"/r/game.zip".to_vec(),
                display_name: b"Game".to_vec(),
                system: Some(0),
                env: Some(Environment {
                    start_path: b"/r".to_vec(),
                    extensions: vec![b".zip".to_vec(), b".7z".to_vec()],
                }),
                ..File::default()
            },
            File {
                kind: TYPE_GAME,
                path: b"/r/child.zip".to_vec(),
                display_name: b"Child".to_vec(),
                metadata: {
                    let mut map = HashMap::new();
                    map.insert(Id::Name as u8, b"Child name".to_vec());
                    map.insert(Id::Favorite as u8, b"true".to_vec());
                    map.insert(Id::Language as u8, b"fr".to_vec());
                    map.insert(Id::Region as u8, b"eu".to_vec());
                    map.insert(Id::CheevosId as u8, b"42".to_vec());
                    map
                },
                system: Some(0),
                ..File::default()
            },
        ];
        let mut host = model(true, files);
        host.save_enabled.insert(1);
        host.save_exists.insert(1);
        host.cheevos.insert(0);

        assert_eq!(label(&host, 0).as_slice(), b"Game");
        assert_eq!(label(&host, 1).as_slice(), b"Child name");
        let badges = String::from_utf8(badges(&host, 1)).unwrap();
        assert_eq!(badges, "\u{F006}  \u{F307}  \u{F0C7}  \u{F091}");
        assert_eq!(
            parent_extensions(&host, Some(0)),
            vec![b".zip".to_vec(), b".7z".to_vec()]
        );
        assert!(parent_extensions(&host, None).is_empty());
    }

    #[test]
    fn clone_version_data_and_hidden_versions() {
        let files = vec![
            File {
                kind: TYPE_GAME,
                path: b"/r/sf2.7z".to_vec(),
                system: Some(0),
                arcade: true,
                env: Some(Environment {
                    start_path: b"/r".to_vec(),
                    extensions: vec![b".zip".to_vec(), b".7z".to_vec()],
                }),
                ..File::default()
            },
            File {
                kind: TYPE_GAME,
                path: b"/r/sf2ce.zip".to_vec(),
                system: Some(0),
                arcade: true,
                clone_of: b"sf2".to_vec(),
                env: Some(Environment {
                    start_path: b"/r".to_vec(),
                    extensions: vec![b".zip".to_vec(), b".7z".to_vec()],
                }),
                ..File::default()
            },
            File {
                kind: TYPE_GAME,
                path: b"/r/other.zip".to_vec(),
                system: Some(0),
                ..File::default()
            },
        ];
        let host = model(true, files);
        let places = versions_parents(&host, &[0, 1, 2]);
        assert_eq!(places, vec![None, Some(0), None]);

        let host = model(
            true,
            vec![
                File {
                    kind: TYPE_GAME,
                    path: b"/r/p.zip".to_vec(),
                    system: Some(0),
                    children: vec![1],
                    ..File::default()
                },
                File {
                    kind: TYPE_GAME,
                    path: b"/r/c.zip".to_vec(),
                    system: Some(0),
                    parent: Some(0),
                    ..File::default()
                },
            ],
        );
        assert_eq!(hidden_versions(&host, &[0, 1], false), vec![1]);
        assert_eq!(hidden_versions(&host, &[0, 1], true), vec![1]);
        assert!(hidden_versions(&host, &[0], false).is_empty());
    }
}
