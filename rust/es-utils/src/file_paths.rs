//! The paths and names that `FileData` derives from the tree (`FileData.cpp`).
//!
//! A breadcrumb walks the parent chain, a configuration name is made from the file name and a
//! system name, and the other rules only pick and transform texts that the host gives. Bytes are
//! kept as they are: a name can be empty, hold a NUL or not be UTF-8.

use crate::path;

/// What `FileData` and its tree are, as the rules see them. A handle is the one of the host: a
/// `FileData*`, a `SystemData*` or whatever the host uses for them.
pub trait Host {
    type Node: Copy + Eq;

    // The links of the tree. `None` is a null pointer.
    fn parent(&self, file: Self::Node) -> Option<Self::Node>;
    fn system(&self, file: Self::Node) -> Option<Self::Node>;
    fn source_system(&self, file: Self::Node) -> Option<Self::Node>;
    fn root_folder(&self, system: Self::Node) -> Option<Self::Node>;
    fn parent_group(&self, system: Self::Node) -> Option<Self::Node>;

    // Texts. The host gives a fresh value for each call.
    fn name(&self, file: Self::Node) -> Vec<u8>;
    fn path(&self, file: Self::Node) -> Vec<u8>;
    fn own_path(&self, file: Self::Node) -> Vec<u8>;
    fn start_path(&self, file: Self::Node) -> Vec<u8>;
    fn system_name(&self, system: Self::Node) -> Vec<u8>;
    fn collection_bundle_name(&self) -> Vec<u8>;
    fn metadata_name(&self, file: Self::Node) -> Vec<u8>;
    fn display_name(&self, file: Self::Node) -> Vec<u8>;
    fn mame_real_name(&self, stem: &[u8]) -> Vec<u8>;

    // What a file or a system is.
    fn is_game(&self, file: Self::Node) -> bool;
    fn is_collection(&self, system: Self::Node) -> bool;
    fn is_group_child(&self, system: Self::Node) -> bool;
    fn is_arcade_or_neogeo(&self, system: Self::Node) -> bool;
    fn show_filenames(&self, system: Self::Node) -> bool;
}

/// `Utils::String::join` of C++, which adds the separator only when what it has is not empty. An
/// empty name at the start or in the middle of the list therefore gives a different text than
/// inserting the separator between every pair.
fn join(items: &[Vec<u8>], separator: &[u8]) -> Vec<u8> {
    let mut data = Vec::new();
    for line in items {
        if !data.is_empty() {
            data.extend_from_slice(separator);
        }
        data.extend_from_slice(line);
    }
    data
}

/// `FileData::getBreadCrumbPath`: the names from the top folder down to the file, joined by ` > `.
///
/// A game starts at its parent and a folder (or a placeholder) at itself. The walk stops before a
/// root folder of a system that is not a collection, before a system named like the custom
/// collections bundle, and before a folder that is a direct child of its parent group's root
/// unless the system is `windows_installers`. The name of the stopping element is not included.
///
/// A missing system, which the old C++ code dereferenced, stops the walk.
pub fn breadcrumb<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    // `root` of the old code, then `root->getSystem()->getRootFolder()` of its first test.
    let root_root = host
        .system(file)
        .and_then(|system| match host.parent_group(system) {
            Some(group) => host.root_folder(group),
            None => host.root_folder(system),
        })
        .and_then(|root| host.system(root))
        .and_then(|system| host.root_folder(system));

    let mut paths: Vec<Vec<u8>> = Vec::new();
    let mut parent = if host.is_game(file) {
        host.parent(file)
    } else {
        Some(file)
    };

    while let Some(current) = parent {
        let Some(system) = host.system(current) else {
            break;
        };

        if Some(current) == root_root && !host.is_collection(system) {
            break;
        }

        if host.system_name(system) == host.collection_bundle_name() {
            break;
        }

        if host.is_group_child(system) {
            if let Some(group) = host.parent_group(system) {
                if host.parent(current) == host.root_folder(group)
                    && host.system_name(system) != b"windows_installers"
                {
                    break;
                }
            }
        }

        paths.push(host.name(current));
        parent = host.parent(current);
    }

    paths.reverse();
    join(&paths, b" > ")
}

/// `FileData::getConfigurationName`: `<system>["<name>"]`, where `<name>` is the file name of the
/// path without `=` and `#`.
///
/// `Utils::FileSystem::getFileName` is the Rust [`path::file_name`] that C++ already calls, and
/// `Utils::String::replace` removes every occurrence of its one-byte match without touching the
/// rest of the text. A missing source system, which the old code dereferenced, gives an empty
/// system name.
pub fn configuration_name<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    let path = host.path(file);
    let file_name = path::file_name(&path);
    let mut cleaned = Vec::with_capacity(file_name.len());
    for byte in file_name {
        if *byte != b'=' && *byte != b'#' {
            cleaned.push(*byte);
        }
    }

    let system_name = match host.source_system(file) {
        Some(system) => host.system_name(system),
        None => Vec::new(),
    };

    let mut result = Vec::with_capacity(system_name.len() + cleaned.len() + 4);
    result.extend_from_slice(&system_name);
    result.extend_from_slice(b"[\"");
    result.extend_from_slice(&cleaned);
    result.extend_from_slice(b"\"]");
    result
}

/// `FileData::getPath`: its own path, or the start path of its system environment when it has none.
pub fn path<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    let own = host.own_path(file);
    if own.is_empty() {
        host.start_path(file)
    } else {
        own
    }
}

/// `FileData::getDisplayName`: the stem of the path, translated for arcade and Neo Geo names.
pub fn display_name<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    let path = host.path(file);
    let stem = path::stem(&path);
    match host.system(file) {
        Some(system) if host.is_arcade_or_neogeo(system) => host.mame_real_name(stem),
        _ => stem.to_vec(),
    }
}

/// `FileData::getName`: the display name when the system shows file names, else the metadata name.
pub fn name<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    match host.system(file) {
        Some(system) if host.show_filenames(system) => host.display_name(file),
        _ => host.metadata_name(file),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;

    #[derive(Default)]
    struct TestFile {
        parent: Option<usize>,
        system: Option<usize>,
        source_system: Option<usize>,
        name: Vec<u8>,
        path: Vec<u8>,
        own_path: Vec<u8>,
        start_path: Vec<u8>,
        metadata_name: Vec<u8>,
        display_name: Vec<u8>,
        is_game: bool,
    }

    #[derive(Default)]
    struct TestSystem {
        name: Vec<u8>,
        root: Option<usize>,
        parent_group: Option<usize>,
        is_collection: bool,
        is_group_child: bool,
        is_arcade_or_neogeo: bool,
        show_filenames: bool,
    }

    #[derive(Default)]
    struct TestHost {
        files: HashMap<usize, TestFile>,
        systems: HashMap<usize, TestSystem>,
        bundle_name: Vec<u8>,
    }

    impl TestHost {
        fn add_file(
            &mut self,
            id: usize,
            parent: Option<usize>,
            system: Option<usize>,
        ) -> &mut TestFile {
            self.files.insert(
                id,
                TestFile {
                    parent,
                    system,
                    ..TestFile::default()
                },
            );
            self.files.get_mut(&id).unwrap()
        }

        fn add_system(&mut self, id: usize, name: &[u8], root: usize) -> &mut TestSystem {
            self.systems.insert(
                id,
                TestSystem {
                    name: name.to_vec(),
                    root: Some(root),
                    ..TestSystem::default()
                },
            );
            self.systems.get_mut(&id).unwrap()
        }
    }

    impl Host for TestHost {
        type Node = usize;

        fn parent(&self, file: Self::Node) -> Option<Self::Node> {
            self.files[&file].parent
        }

        fn system(&self, file: Self::Node) -> Option<Self::Node> {
            self.files[&file].system
        }

        fn source_system(&self, file: Self::Node) -> Option<Self::Node> {
            self.files[&file].source_system
        }

        fn root_folder(&self, system: Self::Node) -> Option<Self::Node> {
            self.systems[&system].root
        }

        fn parent_group(&self, system: Self::Node) -> Option<Self::Node> {
            self.systems[&system].parent_group
        }

        fn name(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].name.clone()
        }

        fn path(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].path.clone()
        }

        fn own_path(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].own_path.clone()
        }

        fn start_path(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].start_path.clone()
        }

        fn system_name(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].name.clone()
        }

        fn collection_bundle_name(&self) -> Vec<u8> {
            self.bundle_name.clone()
        }

        fn metadata_name(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].metadata_name.clone()
        }

        fn display_name(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].display_name.clone()
        }

        fn mame_real_name(&self, stem: &[u8]) -> Vec<u8> {
            [b"MAME:".as_slice(), stem].concat()
        }

        fn is_game(&self, file: Self::Node) -> bool {
            self.files[&file].is_game
        }

        fn is_collection(&self, system: Self::Node) -> bool {
            self.systems[&system].is_collection
        }

        fn is_group_child(&self, system: Self::Node) -> bool {
            self.systems[&system].is_group_child
        }

        fn is_arcade_or_neogeo(&self, system: Self::Node) -> bool {
            self.systems[&system].is_arcade_or_neogeo
        }

        fn show_filenames(&self, system: Self::Node) -> bool {
            self.systems[&system].show_filenames
        }
    }

    fn chain_host() -> TestHost {
        let mut host = TestHost::default();
        host.add_system(10, b"snes", 1);
        host.add_file(1, None, Some(10)).name = b"root".to_vec();
        host.add_file(2, Some(1), Some(10)).name = b"Games".to_vec();
        host.add_file(3, Some(2), Some(10)).name = b"SNES".to_vec();
        host.add_file(4, Some(3), Some(10)).name = b"Game.sfc".to_vec();
        host.files.get_mut(&4).unwrap().is_game = true;
        host.add_file(5, Some(3), Some(10)).name = b"Placeholder".to_vec();
        host
    }

    #[test]
    fn breadcrumb_starts_at_parent_for_games_and_self_for_folders() {
        let host = chain_host();
        assert_eq!(breadcrumb(&host, 1), b"");
        assert_eq!(breadcrumb(&host, 2), b"Games");
        assert_eq!(breadcrumb(&host, 3), b"Games > SNES");
        assert_eq!(breadcrumb(&host, 4), b"Games > SNES");
        assert_eq!(breadcrumb(&host, 5), b"Games > SNES > Placeholder");
    }

    #[test]
    fn breadcrumb_stops_at_group_root_except_windows_installers() {
        let mut host = TestHost::default();
        host.add_system(20, b"group", 1);
        host.add_system(21, b"child", 2);
        host.add_file(1, None, Some(20)).name = b"group-root".to_vec();
        host.add_file(2, Some(1), Some(21)).name = b"child-root".to_vec();
        host.add_file(3, Some(2), Some(21)).name = b"sub".to_vec();
        host.systems.get_mut(&21).unwrap().is_group_child = true;
        host.systems.get_mut(&21).unwrap().parent_group = Some(20);

        assert_eq!(breadcrumb(&host, 2), b"");
        assert_eq!(breadcrumb(&host, 3), b"sub");

        host.add_system(22, b"windows_installers", 4);
        host.add_file(4, Some(1), Some(22)).name = b"win".to_vec();
        host.add_file(5, Some(4), Some(22)).name = b"folder".to_vec();
        host.systems.get_mut(&22).unwrap().is_group_child = true;
        host.systems.get_mut(&22).unwrap().parent_group = Some(20);
        assert_eq!(breadcrumb(&host, 4), b"win");
        assert_eq!(breadcrumb(&host, 5), b"win > folder");
    }

    #[test]
    fn breadcrumb_collection_bundle_and_collection_root() {
        let mut host = TestHost::default();
        host.add_system(30, b"col", 1);
        host.add_file(1, None, Some(30)).name = b"col-root".to_vec();
        host.add_file(2, Some(1), Some(30)).name = b"Folder".to_vec();
        host.systems.get_mut(&30).unwrap().is_collection = true;
        assert_eq!(breadcrumb(&host, 2), b"col-root > Folder");

        host.bundle_name = b"custom-bundle".to_vec();
        host.add_system(31, b"custom-bundle", 3);
        host.add_file(3, Some(2), Some(31)).name = b"bundle-root".to_vec();
        host.add_file(4, Some(3), Some(10)).name = b"below".to_vec();
        host.add_system(10, b"other", 6);
        host.add_file(6, Some(4), Some(10)).name = b"other-root".to_vec();
        host.systems.get_mut(&10).unwrap().is_group_child = false;
        assert_eq!(breadcrumb(&host, 3), b"");
        assert_eq!(breadcrumb(&host, 4), b"below");
    }

    #[test]
    fn breadcrumb_uses_join_rule_with_empty_names() {
        let mut host = TestHost::default();
        host.add_system(10, b"sys", 1);
        host.add_file(1, None, Some(10)).name = b"root".to_vec();
        host.add_file(2, Some(1), Some(10)).name = Vec::new();
        host.add_file(3, Some(2), Some(10)).name = b"b".to_vec();
        host.add_file(4, Some(3), Some(10)).name = Vec::new();
        assert_eq!(breadcrumb(&host, 4), b"b > ");
    }

    #[test]
    fn breadcrumb_uses_root_system_root_and_odd_bytes() {
        let mut host = TestHost::default();
        host.add_system(10, b"sys", 1);
        host.add_system(11, b"other", 2);
        host.add_file(1, None, Some(11)).name = b"root".to_vec();
        host.add_file(2, None, Some(11)).name = b"other-root".to_vec();
        host.add_file(5, Some(2), Some(10)).name = b"a\0b\xff".to_vec();
        host.add_file(6, Some(5), Some(10)).name = b"game".to_vec();
        host.files.get_mut(&6).unwrap().is_game = true;
        assert_eq!(breadcrumb(&host, 6), b"a\0b\xff");

        let mut host = TestHost::default();
        host.add_system(10, b"suite", 1);
        host.add_file(1, None, Some(10)).name = b"root".to_vec();
        host.add_file(2, None, Some(10)).name = b"".to_vec();
        host.files.get_mut(&2).unwrap().parent = Some(1);
        let mut parent = 2;
        let mut last = 2;
        for i in 3..=1002 {
            host.add_file(i, Some(parent), Some(10)).name = format!("f{i}").into_bytes();
            parent = i;
            last = i;
        }
        let text = String::from_utf8(breadcrumb(&host, last)).unwrap();
        assert!(text.starts_with("f3 > f4"));
        assert!(text.ends_with(" > f1002"));
    }

    #[test]
    fn configuration_name_removes_equals_and_hash() {
        let mut host = TestHost::default();
        host.add_system(100, b"snes", 1);
        host.add_file(1, None, Some(11)).source_system = Some(100);

        for (path, expected) in [
            (
                &b"/roms/snes/Game (USA) [!].sfc"[..],
                &b"snes[\"Game (USA) [!].sfc\"]"[..],
            ),
            (b"/roms/snes/a=b#c#=.zip", b"snes[\"abc.zip\"]"),
            (b"C:\\roms\\foo=bar#baz", b"snes[\"foobarbaz\"]"),
            (b"/roms/", b"snes[\"\"]"),
            (b"/a", b"snes[\"/a\"]"),
            (b"a=b#c", b"snes[\"abc\"]"),
            (b"/roms/x=y#z\0tail", b"snes[\"xyz\0tail\"]"),
        ] {
            host.files.get_mut(&1).unwrap().path = path.to_vec();
            assert_eq!(configuration_name(&host, 1), expected);
        }

        host.systems.get_mut(&100).unwrap().name = b"sy=st#em\0".to_vec();
        host.files.get_mut(&1).unwrap().path = b"/a=b".to_vec();
        assert_eq!(configuration_name(&host, 1), b"sy=st#em\0[\"/ab\"]");

        host.files.get_mut(&1).unwrap().source_system = None;
        assert_eq!(configuration_name(&host, 1), b"[\"/ab\"]");
    }

    #[test]
    fn path_falls_back_to_start_path() {
        let mut host = TestHost::default();
        host.add_file(1, None, None).own_path = b"/roms/a=b".to_vec();
        host.files.get_mut(&1).unwrap().start_path = b"/start".to_vec();
        assert_eq!(path(&host, 1), b"/roms/a=b");

        host.files.get_mut(&1).unwrap().own_path = Vec::new();
        assert_eq!(path(&host, 1), b"/start");

        host.files.get_mut(&1).unwrap().start_path = b"\xff\0".to_vec();
        assert_eq!(path(&host, 1), b"\xff\0");

        host.files.get_mut(&1).unwrap().start_path = Vec::new();
        assert_eq!(path(&host, 1), b"");
    }

    #[test]
    fn display_name_and_name_decisions() {
        let mut host = TestHost::default();
        host.add_system(10, b"snes", 1);
        host.add_file(1, None, Some(10)).path = b"/roms/snes/Game (USA).sfc".to_vec();
        host.files.get_mut(&1).unwrap().metadata_name = b"Meta\0Name".to_vec();
        host.files.get_mut(&1).unwrap().display_name = b"Shown".to_vec();

        assert_eq!(display_name(&host, 1), b"Game (USA)");
        host.systems.get_mut(&10).unwrap().is_arcade_or_neogeo = true;
        assert_eq!(display_name(&host, 1), b"MAME:Game (USA)");

        host.files.get_mut(&1).unwrap().path = b"/a.b/c".to_vec();
        assert_eq!(display_name(&host, 1), b"MAME:c");
        host.files.get_mut(&1).unwrap().system = None;
        assert_eq!(display_name(&host, 1), b"c");

        host.files.get_mut(&1).unwrap().system = Some(10);
        host.systems.get_mut(&10).unwrap().show_filenames = true;
        assert_eq!(name(&host, 1), b"Shown");
        host.systems.get_mut(&10).unwrap().show_filenames = false;
        assert_eq!(name(&host, 1), b"Meta\0Name");
        host.files.get_mut(&1).unwrap().system = None;
        assert_eq!(name(&host, 1), b"Meta\0Name");
    }
}
