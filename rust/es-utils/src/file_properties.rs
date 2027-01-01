//! The bindable properties of games and folders, and the parent that bindings follow
//! (`FileData::getProperty` and `FileData::getBindableParent`).

use crate::game_properties::{extra_place, players, stars, Players};
use crate::numbers::{to_float, to_integer};
use crate::path;

/// Values of `FileType`.
pub const TYPE_GAME: u8 = 1;
pub const TYPE_FOLDER: u8 = 2;
pub const TYPE_PLACEHOLDER: u8 = 3;

/// Values of `MetaDataType`.
const MD_INT: u8 = 1;
const MD_BOOL: u8 = 3;
const MD_PATH: u8 = 5;
const MD_RATING: u8 = 6;
const MD_DATE: u8 = 7;
const MD_TIME: u8 = 8;

/// The stars that `getProperty("stars")` repeats (U+F005).
const RATING_STAR: &[u8] = b"\xef\x80\x85";

/// Which media path the host gives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Media {
    Image = 0,
    Thumbnail = 1,
    Video = 2,
    Marquee = 3,
}

/// Which boolean property the host gives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Flag {
    Favorite = 0,
    Hidden = 1,
    KidGame = 2,
    LightGun = 3,
    Wheel = 4,
    Trackball = 5,
    Spinner = 6,
    Cheevos = 7,
    Remote = 8,
    KeyboardMapping = 9,
}

/// Which display name `GameNameFormatter` gives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum DisplayName {
    /// `getDisplayName(file)`
    Full = 0,
    /// `getDisplayName(file, false, false)`
    NoFavorite = 1,
    /// `getDisplayName(file, false, false, false)`
    NoTags = 2,
}

/// What a property is worth, with the kinds of `BindableProperty`.
#[derive(Debug, PartialEq)]
pub enum Property<Node> {
    String(Vec<u8>),
    Path(Vec<u8>),
    Int(i32),
    /// A `float` of C++, kept as the `double` that `BindableProperty` stores.
    Float(f64),
    Bool(bool),
    /// The system that the binding follows; `None` is a null `IBindable*`.
    Bindable(Option<Node>),
    Null,
}

/// What the rules need of a `FileData`, its `SystemData`, its `FolderData` and the rest of ES.
///
/// `Node` is a handle of the host: a `FileData*`, a `SystemData*` or whatever the host uses for them.
/// A missing system (`None`) is treated as an empty one where the old C++ code dereferenced it, which was
/// undefined; a null `Bindable` is still a `Bindable` property whose pointer is null, as `BindableProperty` did.
pub trait Host {
    type Node: Copy + Eq;

    // Values of a file
    fn name(&self, file: Self::Node) -> Vec<u8>;
    fn path(&self, file: Self::Node) -> Vec<u8>;
    fn genre(&self, file: Self::Node) -> Vec<u8>;
    fn media_path(&self, file: Self::Node, media: Media) -> Vec<u8>;
    fn display_name(&self, file: Self::Node, name: DisplayName) -> Vec<u8>;
    fn system_full_name(&self, system: Self::Node) -> Vec<u8>;
    fn flag(&self, file: Self::Node, flag: Flag) -> bool;

    // MetaDataList of a file
    fn metadata_exists(&self, file: Self::Node, key: &[u8]) -> bool;
    fn metadata_value(&self, file: Self::Node, key: &[u8]) -> Vec<u8>;
    fn metadata_type(&self, file: Self::Node, key: &[u8]) -> u8;

    // Settings, disk, dates and save states
    fn preload_medias(&self) -> bool;
    fn exists(&self, path: &[u8]) -> bool;
    /// `Utils::Time::DateTime(text).getTime()`
    fn to_time(&self, text: &[u8]) -> i64;
    /// `Utils::Time::timeToString(time, format)`
    fn format_time(&self, time: i64, format: &[u8]) -> Vec<u8>;
    fn save_state_enabled(&self, file: Self::Node) -> bool;
    fn save_state_exists(&self, file: Self::Node) -> bool;

    // Tree, folders and systems
    fn file_type(&self, file: Self::Node) -> u8;
    fn parent(&self, file: Self::Node) -> Option<Self::Node>;
    fn system(&self, file: Self::Node) -> Option<Self::Node>;
    fn source_system(&self, file: Self::Node) -> Option<Self::Node>;
    fn is_collection(&self, system: Self::Node) -> bool;
    fn is_group_child(&self, system: Self::Node) -> bool;
    fn is_group(&self, system: Self::Node) -> bool;
    fn parent_group(&self, system: Self::Node) -> Option<Self::Node>;
    fn folder_view_mode(&self, system: Self::Node) -> Vec<u8>;
    fn root_folder(&self, system: Self::Node) -> Option<Self::Node>;
    fn folder_child_count(&self, folder: Self::Node) -> usize;
    fn folder_children(&self, folder: Self::Node) -> Vec<Self::Node>;
    fn folder_unique_game(&self, folder: Self::Node) -> bool;
    fn folder_virtual_display(&self, folder: Self::Node) -> bool;
    fn breadcrumb(&self, folder: Self::Node) -> Vec<u8>;
}

/// What `FileData::getProperty(name)` answers.
pub fn property<H: Host>(host: &H, file: H::Node, name: &[u8]) -> Property<H::Node> {
    match name {
        b"name" => Property::String(host.name(file)),
        b"rom" => {
            let path = host.path(file);
            Property::String(path::file_name(&path).to_vec())
        }
        b"stem" => {
            let path = host.path(file);
            Property::String(path::stem(&path).to_vec())
        }
        b"path" => Property::Path(host.path(file)),
        b"image" => Property::Path(host.media_path(file, Media::Image)),
        b"thumbnail" => Property::Path(host.media_path(file, Media::Thumbnail)),
        b"video" => Property::Path(host.media_path(file, Media::Video)),
        b"marquee" => Property::Path(host.media_path(file, Media::Marquee)),
        b"favorite" => Property::Bool(host.flag(file, Flag::Favorite)),
        b"hidden" => Property::Bool(host.flag(file, Flag::Hidden)),
        b"kidGame" => Property::Bool(host.flag(file, Flag::KidGame)),
        b"gunGame" => Property::Bool(host.flag(file, Flag::LightGun)),
        b"wheelGame" => Property::Bool(host.flag(file, Flag::Wheel)),
        b"trackballGame" => Property::Bool(host.flag(file, Flag::Trackball)),
        b"spinnerGame" => Property::Bool(host.flag(file, Flag::Spinner)),
        b"cheevos" => Property::Bool(host.flag(file, Flag::Cheevos)),
        b"remote" => Property::Bool(host.flag(file, Flag::Remote)),
        b"genre" => Property::String(host.genre(file)),
        b"hasKeyboardMapping" => Property::Bool(host.flag(file, Flag::KeyboardMapping)),
        b"systemName" => match host.source_system(file) {
            Some(system) => Property::String(host.system_full_name(system)),
            None => Property::String(Vec::new()),
        },
        b"fullName" => Property::String(host.display_name(file, DisplayName::Full)),
        b"fullNameNoFavorite" => Property::String(host.display_name(file, DisplayName::NoFavorite)),
        b"fullNameNoTags" => Property::String(host.display_name(file, DisplayName::NoTags)),
        _ => special(host, file, name),
    }
}

fn special<H: Host>(host: &H, file: H::Node, name: &[u8]) -> Property<H::Node> {
    if name == b"nameShort" || name == b"nameExtra" {
        let game_name = host.name(file);
        let place = extra_place(&game_name);
        let text = if name == b"nameShort" {
            game_name[..place].to_vec()
        } else {
            game_name[place..].to_vec()
        };
        return Property::String(text);
    }

    if name == b"collection" {
        return collection(host, file);
    }

    if name == b"system" {
        let mut sys = host.source_system(file);
        if host.path(file) == b".." {
            if let Some(current) = sys {
                if host.is_group_child(current) {
                    if let Some(group) = host.parent_group(current) {
                        sys = Some(group);
                    }
                }
            }
        }
        return Property::Bindable(sys);
    }

    if name == b"directory" {
        return directory(host, file);
    }

    if name == b"type" {
        let name: &[u8] = match host.file_type(file) {
            TYPE_FOLDER => b"folder",
            TYPE_PLACEHOLDER => b"placeholder",
            _ => b"game",
        };
        return Property::String(name.to_vec());
    }

    if name == b"stars" {
        let rating = host.metadata_value(file, b"rating");
        let count = stars(&rating);
        let mut text = Vec::with_capacity(usize::from(count) * RATING_STAR.len());
        for _ in 0..count {
            text.extend_from_slice(RATING_STAR);
        }
        return Property::String(text);
    }

    if name == b"folder" || name == b"isFolder" {
        return Property::Bool(host.file_type(file) == TYPE_FOLDER);
    }

    if name == b"virtualfolder" {
        return Property::Bool(
            host.file_type(file) == TYPE_FOLDER
                && (host.path(file) == b".." || host.folder_virtual_display(file)),
        );
    }

    if name == b"placeHolder" || name == b"isPlaceHolder" || name == b"placeholder" {
        return Property::Bool(host.file_type(file) == TYPE_PLACEHOLDER);
    }

    if name == b"playerCount" || name == b"playercount" {
        let text = host.metadata_value(file, b"players");
        return match players(&text) {
            Players::Text(part) => Property::String(part.to_vec()),
            Players::Count(count) => Property::Int(count),
        };
    }

    if name == b"hasManual" || name == b"hasmanual" {
        if host.preload_medias() {
            if !host.metadata_value(file, b"manual").is_empty() {
                return Property::Bool(true);
            }
            return Property::Bool(!host.metadata_value(file, b"magazine").is_empty());
        }
        if host.exists(&host.metadata_value(file, b"manual")) {
            return Property::Bool(true);
        }
        return Property::Bool(host.exists(&host.metadata_value(file, b"magazine")));
    }

    if name == b"hasSaveState" || name == b"hassavestate" || name == b"savestate" {
        return Property::Bool(host.save_state_enabled(file) && host.save_state_exists(file));
    }

    if name == b"releaseyear" || name == b"releaseYear" {
        let release = host.metadata_value(file, b"releasedate");
        if release.is_empty() {
            return Property::String(Vec::new());
        }
        let time = host.to_time(&release);
        if time == 0 {
            return Property::String(Vec::new());
        }
        return Property::String(host.format_time(time, b"%Y"));
    }

    metadata(host, file, name)
}

fn collection<H: Host>(host: &H, file: H::Node) -> Property<H::Node> {
    let Some(sys) = host.system(file) else {
        return Property::Null;
    };
    if !(host.is_collection(sys) || host.is_group_child(sys)) {
        return Property::Null;
    }

    let parent = host.parent(file);
    if host.file_type(file) == TYPE_FOLDER {
        if let Some(parent) = parent {
            let parent_system = host.system(parent);
            let parent_is_collection =
                parent_system.is_some_and(|system| host.is_collection(system));
            if parent_is_collection || host.is_group_child(sys) || host.is_group(sys) {
                return Property::Bindable(parent_system);
            }
        }
    }

    if host.is_group_child(sys) && parent.is_some() {
        if let Some(group) = host.parent_group(sys) {
            let mode = host.folder_view_mode(group);
            let follows_parent = mode == b"never"
                || (mode == b"having multiple games"
                    && parent.is_some_and(|parent| host.folder_unique_game(parent)));
            if follows_parent {
                return Property::Bindable(bindable_parent(host, file));
            }
        }
    }

    if host.is_collection(sys) || host.is_group_child(sys) || host.is_group(sys) {
        return Property::Bindable(Some(sys));
    }
    Property::Null
}

fn directory<H: Host>(host: &H, file: H::Node) -> Property<H::Node> {
    let Some(sys) = host.system(file) else {
        return Property::String(Vec::new());
    };
    if !host.is_collection(sys) && host.is_group_child(sys) && host.parent_group(sys).is_some() {
        return Property::String(Vec::new());
    }

    let mode = host.folder_view_mode(sys);
    if mode == b"never" {
        return Property::String(Vec::new());
    }

    if let Some(parent) = host.parent(file) {
        if mode == b"having multiple games" && host.folder_unique_game(parent) {
            return Property::String(Vec::new());
        }
        if host.is_collection(sys) && host.root_folder(sys) == Some(parent) {
            return Property::String(Vec::new());
        }
        if !host.folder_virtual_display(parent) {
            return Property::String(host.breadcrumb(parent));
        }
    }
    Property::String(Vec::new())
}

fn metadata<H: Host>(host: &H, file: H::Node, name: &[u8]) -> Property<H::Node> {
    if !host.metadata_exists(file, name) {
        return Property::Null;
    }

    let value = host.metadata_value(file, name);
    let kind = host.metadata_type(file, name);
    match kind {
        MD_PATH => Property::Path(value),
        MD_INT => Property::Int(to_integer(&value)),
        MD_RATING => Property::Float(f64::from(to_float(&value))),
        MD_BOOL => Property::Bool(value == b"1" || value == b"true"),
        MD_TIME | MD_DATE => {
            if value.is_empty() || value == b"0" {
                Property::String(Vec::new())
            } else {
                let time = host.to_time(&value);
                let format: &[u8] = if kind == MD_TIME {
                    b"%Y%m%dT%H%M%S"
                } else {
                    b"%Y%m%d"
                };
                Property::String(host.format_time(time, format))
            }
        }
        _ => Property::String(value),
    }
}

/// `FileData::getBindableParent()`.
pub fn bindable_parent<H: Host>(host: &H, file: H::Node) -> Option<H::Node> {
    let sys = host.system(file)?;
    let group = host.parent_group(sys);

    if let Some(group) = group {
        if host.is_group_child(sys) {
            return Some(group);
        }
    }

    if let Some(group) = group {
        if group != sys {
            let mode = host.folder_view_mode(group);
            if mode == b"never" {
                return Some(group);
            }
            if mode == b"having multiple games" {
                if let Some(root) = host.root_folder(group) {
                    for child in host.folder_children(root) {
                        if host.file_type(child) == TYPE_FOLDER
                            && host.folder_child_count(child) == 1
                        {
                            let children = host.folder_children(child);
                            if children.first() == Some(&file) {
                                return Some(group);
                            }
                        }
                    }
                }
            }
        }
    }

    let mut parent = host.parent(file);
    if host.path(file) == b".." {
        if host.is_collection(sys) {
            parent = host.root_folder(sys).and_then(|root| host.parent(root));
            if let Some(parent) = parent {
                return host.system(parent);
            }
        }
        if group.is_some() && host.is_group_child(sys) {
            return group;
        }
    }

    let mut result = Some(sys);
    while let Some(parent_node) = parent {
        result = host.system(parent_node);
        parent = host.parent(parent_node);
    }
    result
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;

    #[derive(Clone, Default)]
    struct TestSystem {
        collection: bool,
        group_child: bool,
        group: bool,
        parent_group: Option<usize>,
        folder_view_mode: Vec<u8>,
        full_name: Vec<u8>,
        root: Option<usize>,
    }

    #[derive(Clone, Default)]
    struct TestFile {
        name: Vec<u8>,
        path: Vec<u8>,
        genre: Vec<u8>,
        media: Vec<Vec<u8>>,
        display: Vec<Vec<u8>>,
        flags: Vec<bool>,
        metadata: HashMap<Vec<u8>, (Vec<u8>, u8)>,
        exists: Vec<Vec<u8>>,
        file_type: u8,
        parent: Option<usize>,
        system: Option<usize>,
        source_system: Option<usize>,
        children: Vec<usize>,
        unique_game: bool,
        virtual_display: bool,
        breadcrumb: Vec<u8>,
        save_state_enabled: bool,
        save_state_exists: bool,
        times: HashMap<Vec<u8>, i64>,
    }

    struct TestHost {
        preload_medias: bool,
        files: HashMap<usize, TestFile>,
        systems: HashMap<usize, TestSystem>,
    }

    impl Default for TestHost {
        fn default() -> Self {
            let mut files = HashMap::new();
            files.insert(
                1,
                TestFile {
                    media: vec![Vec::new(); 4],
                    display: vec![Vec::new(); 3],
                    flags: vec![false; 10],
                    ..TestFile::default()
                },
            );
            let mut systems = HashMap::new();
            systems.insert(100, TestSystem::default());
            Self {
                preload_medias: false,
                files,
                systems,
            }
        }
    }

    impl TestHost {
        fn file(&mut self, id: usize) -> &mut TestFile {
            self.files.entry(id).or_insert_with(|| TestFile {
                media: vec![Vec::new(); 4],
                display: vec![Vec::new(); 3],
                flags: vec![false; 10],
                ..TestFile::default()
            })
        }

        fn sys(&mut self, id: usize) -> &mut TestSystem {
            self.systems.entry(id).or_default()
        }

        fn value(&self, file: usize, name: &str) -> Property<usize> {
            property(self, file, name.as_bytes())
        }

        fn meta(&mut self, file: usize, key: &str, value: &[u8], kind: u8) {
            self.file(file)
                .metadata
                .insert(key.as_bytes().to_vec(), (value.to_vec(), kind));
        }
    }

    fn bytes<T: AsRef<[u8]>>(value: T) -> Vec<u8> {
        value.as_ref().to_vec()
    }

    impl Host for TestHost {
        type Node = usize;

        fn name(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].name.clone()
        }

        fn path(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].path.clone()
        }

        fn genre(&self, file: Self::Node) -> Vec<u8> {
            self.files[&file].genre.clone()
        }

        fn media_path(&self, file: Self::Node, media: Media) -> Vec<u8> {
            self.files[&file].media[media as usize].clone()
        }

        fn display_name(&self, file: Self::Node, name: DisplayName) -> Vec<u8> {
            self.files[&file].display[name as usize].clone()
        }

        fn system_full_name(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].full_name.clone()
        }

        fn flag(&self, file: Self::Node, flag: Flag) -> bool {
            self.files[&file].flags[flag as usize]
        }

        fn metadata_exists(&self, file: Self::Node, key: &[u8]) -> bool {
            self.files[&file].metadata.contains_key(key)
        }

        fn metadata_value(&self, file: Self::Node, key: &[u8]) -> Vec<u8> {
            self.files[&file]
                .metadata
                .get(key)
                .map_or_else(Vec::new, |(value, _)| value.clone())
        }

        fn metadata_type(&self, file: Self::Node, key: &[u8]) -> u8 {
            self.files[&file].metadata[key].1
        }

        fn preload_medias(&self) -> bool {
            self.preload_medias
        }

        fn exists(&self, path: &[u8]) -> bool {
            self.files[&1].exists.iter().any(|found| found == path)
        }

        fn to_time(&self, text: &[u8]) -> i64 {
            self.files[&1].times.get(text).copied().unwrap_or(0)
        }

        fn format_time(&self, time: i64, format: &[u8]) -> Vec<u8> {
            [format, b":", time.to_string().as_bytes()].concat()
        }

        fn save_state_enabled(&self, file: Self::Node) -> bool {
            self.files[&file].save_state_enabled
        }

        fn save_state_exists(&self, file: Self::Node) -> bool {
            self.files[&file].save_state_exists
        }

        fn file_type(&self, file: Self::Node) -> u8 {
            self.files[&file].file_type
        }

        fn parent(&self, file: Self::Node) -> Option<Self::Node> {
            self.files[&file].parent
        }

        fn system(&self, file: Self::Node) -> Option<Self::Node> {
            self.files[&file].system
        }

        fn source_system(&self, file: Self::Node) -> Option<Self::Node> {
            self.files[&file].source_system
        }

        fn is_collection(&self, system: Self::Node) -> bool {
            self.systems[&system].collection
        }

        fn is_group_child(&self, system: Self::Node) -> bool {
            self.systems[&system].group_child
        }

        fn is_group(&self, system: Self::Node) -> bool {
            self.systems[&system].group
        }

        fn parent_group(&self, system: Self::Node) -> Option<Self::Node> {
            self.systems[&system].parent_group
        }

        fn folder_view_mode(&self, system: Self::Node) -> Vec<u8> {
            self.systems[&system].folder_view_mode.clone()
        }

        fn root_folder(&self, system: Self::Node) -> Option<Self::Node> {
            self.systems[&system].root
        }

        fn folder_child_count(&self, folder: Self::Node) -> usize {
            self.files[&folder].children.len()
        }

        fn folder_children(&self, folder: Self::Node) -> Vec<Self::Node> {
            self.files[&folder].children.clone()
        }

        fn folder_unique_game(&self, folder: Self::Node) -> bool {
            self.files[&folder].unique_game
        }

        fn folder_virtual_display(&self, folder: Self::Node) -> bool {
            self.files[&folder].virtual_display
        }

        fn breadcrumb(&self, folder: Self::Node) -> Vec<u8> {
            self.files[&folder].breadcrumb.clone()
        }
    }

    #[test]
    fn table_and_names() {
        let mut host = TestHost::default();
        {
            let file = host.file(1);
            file.name = "Game (Europe) [!].sfc".into();
            file.path = "/roms/snes/Game (Europe) [!].sfc".into();
            file.genre = "Action".into();
            file.file_type = TYPE_GAME;
            file.media = vec![b"i".to_vec(), b"t".to_vec(), b"v".to_vec(), b"m".to_vec()];
            file.display = vec![b"f".to_vec(), b"nf".to_vec(), b"nt".to_vec()];
            file.flags[0] = true;
            file.flags[9] = true;
        }
        host.file(1).media[1] = b"thumb".to_vec();
        host.file(1).flags[1] = true;
        host.file(1).flags[2] = true;
        host.file(1).flags[3] = true;
        host.file(1).flags[4] = true;
        host.file(1).flags[5] = true;
        host.file(1).flags[6] = true;
        host.file(1).flags[7] = true;
        host.file(1).flags[8] = true;
        host.file(1).source_system = Some(100);
        host.sys(100).full_name = "Super Nintendo".into();

        assert_eq!(
            host.value(1, "name"),
            Property::String(bytes("Game (Europe) [!].sfc"))
        );
        assert_eq!(
            host.value(1, "rom"),
            Property::String(bytes("Game (Europe) [!].sfc"))
        );
        assert_eq!(
            host.value(1, "stem"),
            Property::String(bytes("Game (Europe) [!]"))
        );
        assert_eq!(
            host.value(1, "path"),
            Property::Path(bytes("/roms/snes/Game (Europe) [!].sfc"))
        );
        assert_eq!(host.value(1, "image"), Property::Path(bytes("i")));
        assert_eq!(host.value(1, "thumbnail"), Property::Path(bytes("thumb")));
        assert_eq!(host.value(1, "video"), Property::Path(bytes("v")));
        assert_eq!(host.value(1, "marquee"), Property::Path(bytes("m")));
        for (index, name) in [
            "favorite",
            "hidden",
            "kidGame",
            "gunGame",
            "wheelGame",
            "trackballGame",
            "spinnerGame",
            "cheevos",
            "remote",
            "hasKeyboardMapping",
        ]
        .iter()
        .enumerate()
        {
            assert!(host.file(1).flags[index], "{name}");
            assert!(
                matches!(host.value(1, name), Property::Bool(true)),
                "{name}"
            );
        }
        assert_eq!(host.value(1, "genre"), Property::String(bytes("Action")));
        assert_eq!(
            host.value(1, "systemName"),
            Property::String(bytes("Super Nintendo"))
        );
        assert_eq!(host.value(1, "fullName"), Property::String(bytes("f")));
        assert_eq!(
            host.value(1, "fullNameNoFavorite"),
            Property::String(bytes("nf"))
        );
        assert_eq!(
            host.value(1, "fullNameNoTags"),
            Property::String(bytes("nt"))
        );
        assert_eq!(host.value(1, "nameShort"), Property::String(bytes("Game ")));
        assert_eq!(
            host.value(1, "nameExtra"),
            Property::String(bytes("(Europe) [!].sfc"))
        );
        assert_eq!(host.value(1, "Favorite"), Property::Null);
        assert_eq!(host.value(1, "type"), Property::String(bytes("game")));
        assert_eq!(host.value(1, "folder"), Property::Bool(false));
    }

    #[test]
    fn folder_and_placeholder_properties() {
        let mut host = TestHost::default();
        host.file(1).file_type = TYPE_FOLDER;
        host.file(1).path = b"..".to_vec();
        assert_eq!(host.value(1, "type"), Property::String(bytes("folder")));
        assert_eq!(host.value(1, "folder"), Property::Bool(true));
        assert_eq!(host.value(1, "isFolder"), Property::Bool(true));
        assert_eq!(host.value(1, "virtualfolder"), Property::Bool(true));
        assert_eq!(host.value(1, "placeholder"), Property::Bool(false));

        host.file(1).path = b"/roms".to_vec();
        assert_eq!(host.value(1, "virtualfolder"), Property::Bool(false));
        host.file(1).virtual_display = true;
        assert_eq!(host.value(1, "virtualfolder"), Property::Bool(true));

        host.file(1).file_type = TYPE_PLACEHOLDER;
        assert_eq!(
            host.value(1, "type"),
            Property::String(bytes("placeholder"))
        );
        assert_eq!(host.value(1, "placeHolder"), Property::Bool(true));
        assert_eq!(host.value(1, "isPlaceHolder"), Property::Bool(true));
        assert_eq!(host.value(1, "placeholder"), Property::Bool(true));
        assert_eq!(host.value(1, "folder"), Property::Bool(false));
        assert_eq!(host.value(1, "virtualfolder"), Property::Bool(false));

        host.file(1).file_type = 9;
        assert_eq!(host.value(1, "type"), Property::String(bytes("game")));
    }

    #[test]
    fn stars_players_manual_and_save_states() {
        let mut host = TestHost::default();
        host.meta(1, "rating", b"0.5", MD_RATING);
        assert_eq!(
            host.value(1, "stars"),
            Property::String(bytes("\u{f005}\u{f005}\u{f005}"))
        );
        host.meta(1, "rating", b"", MD_RATING);
        assert_eq!(host.value(1, "stars"), Property::String(Vec::new()));

        host.meta(1, "players", b"1-4", 0);
        assert_eq!(host.value(1, "playerCount"), Property::String(bytes("4")));
        assert_eq!(host.value(1, "playercount"), Property::String(bytes("4")));
        host.meta(1, "players", b"2+", 0);
        assert_eq!(host.value(1, "playerCount"), Property::String(bytes("2")));
        host.meta(1, "players", b"3", 0);
        assert_eq!(host.value(1, "playerCount"), Property::Int(3));

        host.preload_medias = true;
        host.meta(1, "manual", b"/manual.pdf", 0);
        host.meta(1, "magazine", b"", 0);
        assert_eq!(host.value(1, "hasManual"), Property::Bool(true));
        host.meta(1, "manual", b"", 0);
        host.meta(1, "magazine", b"m", 0);
        assert_eq!(host.value(1, "hasmanual"), Property::Bool(true));
        host.meta(1, "magazine", b"", 0);
        assert_eq!(host.value(1, "hasManual"), Property::Bool(false));

        host.preload_medias = false;
        host.file(1).exists = vec![b"/manual.pdf".to_vec()];
        host.meta(1, "manual", b"/manual.pdf", 0);
        host.meta(1, "magazine", b"/magazine.pdf", 0);
        assert_eq!(host.value(1, "hasManual"), Property::Bool(true));
        host.meta(1, "manual", b"/missing.pdf", 0);
        assert_eq!(host.value(1, "hasManual"), Property::Bool(false));
        host.file(1).exists.push(b"/magazine.pdf".to_vec());
        assert_eq!(host.value(1, "hasManual"), Property::Bool(true));

        host.file(1).save_state_enabled = true;
        host.file(1).save_state_exists = false;
        assert_eq!(host.value(1, "hasSaveState"), Property::Bool(false));
        host.file(1).save_state_exists = true;
        assert_eq!(host.value(1, "hasSaveState"), Property::Bool(true));
        assert_eq!(host.value(1, "hassavestate"), Property::Bool(true));
        assert_eq!(host.value(1, "savestate"), Property::Bool(true));
        host.file(1).save_state_enabled = false;
        assert_eq!(host.value(1, "hasSaveState"), Property::Bool(false));
    }

    #[test]
    fn release_year_and_metadata() {
        let mut host = TestHost::default();
        host.meta(1, "releasedate", b"", 0);
        assert_eq!(host.value(1, "releaseyear"), Property::String(Vec::new()));
        host.meta(1, "releasedate", b"bad", 0);
        assert_eq!(host.value(1, "releaseYear"), Property::String(Vec::new()));
        host.meta(1, "releasedate", b"good", 0);
        host.file(1).times.insert(b"good".to_vec(), 42);
        assert_eq!(
            host.value(1, "releaseyear"),
            Property::String(bytes(b"%Y:42"))
        );

        host.meta(1, "pathkey", b"/p", MD_PATH);
        assert_eq!(host.value(1, "pathkey"), Property::Path(bytes("/p")));
        host.meta(1, "intkey", b" -12x", MD_INT);
        assert_eq!(host.value(1, "intkey"), Property::Int(0));
        host.meta(1, "intkey", b"-12", MD_INT);
        assert_eq!(host.value(1, "intkey"), Property::Int(-12));
        host.meta(1, "floatkey", b"1.25", MD_RATING);
        assert_eq!(
            host.value(1, "floatkey"),
            Property::Float(f64::from(1.25f32))
        );
        host.meta(1, "boolkey", b"true", MD_BOOL);
        assert_eq!(host.value(1, "boolkey"), Property::Bool(true));
        host.meta(1, "boolkey", b"1", MD_BOOL);
        assert_eq!(host.value(1, "boolkey"), Property::Bool(true));
        host.meta(1, "boolkey", b"TRUE", MD_BOOL);
        assert_eq!(host.value(1, "boolkey"), Property::Bool(false));
        host.meta(1, "timekey", b"0", MD_TIME);
        host.file(1).times.insert(b"0".to_vec(), 7);
        assert_eq!(host.value(1, "timekey"), Property::String(Vec::new()));
        host.meta(1, "timekey", b"good", MD_TIME);
        assert_eq!(
            host.value(1, "timekey"),
            Property::String(bytes(b"%Y%m%dT%H%M%S:42"))
        );
        host.meta(1, "datekey", b"good", MD_DATE);
        assert_eq!(
            host.value(1, "datekey"),
            Property::String(bytes(b"%Y%m%d:42"))
        );
        host.meta(1, "textkey", b"a\xff\0b", 0);
        assert_eq!(
            host.value(1, "textkey"),
            Property::String(bytes(b"a\xff\0b"))
        );
        host.meta(1, "floattext", b"2.5", 2);
        assert_eq!(host.value(1, "floattext"), Property::String(bytes("2.5")));
        host.meta(1, "weird", b"v", 200);
        assert_eq!(host.value(1, "weird"), Property::String(bytes("v")));
        assert_eq!(host.value(1, "missing"), Property::Null);
    }

    #[test]
    fn collection_property() {
        let mut host = TestHost::default();
        host.file(1).system = Some(100);
        host.file(1).source_system = Some(100);
        host.file(1).file_type = TYPE_GAME;
        assert_eq!(host.value(1, "collection"), Property::Null);

        host.sys(100).collection = true;
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(100)));

        host.file(1).file_type = TYPE_FOLDER;
        host.file(2).system = Some(101);
        host.file(1).parent = Some(2);
        host.sys(101).collection = true;
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(101)));

        host.sys(101).collection = false;
        host.sys(100).collection = false;
        host.sys(100).group_child = true;
        host.file(1).parent = None;
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(100)));

        host.file(1).file_type = TYPE_GAME;
        host.file(1).parent = Some(2);
        host.sys(100).parent_group = Some(102);
        host.sys(102).folder_view_mode = b"never".to_vec();
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(102)));

        host.sys(102).folder_view_mode = b"having multiple games".to_vec();
        host.file(2).unique_game = false;
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(100)));
        host.file(2).unique_game = true;
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(102)));

        host.sys(102).folder_view_mode = b"always".to_vec();
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(100)));

        host.sys(100).group_child = false;
        host.sys(100).group = true;
        assert_eq!(host.value(1, "collection"), Property::Null);
        host.sys(100).collection = true;
        assert_eq!(host.value(1, "collection"), Property::Bindable(Some(100)));
    }

    #[test]
    fn system_and_directory_properties() {
        let mut host = TestHost::default();
        host.file(1).system = Some(100);
        host.file(1).source_system = Some(101);
        host.sys(101).full_name = "Source".into();
        assert_eq!(
            host.value(1, "systemName"),
            Property::String(bytes("Source"))
        );
        assert_eq!(host.value(1, "system"), Property::Bindable(Some(101)));

        host.file(1).path = b"..".to_vec();
        host.sys(101).group_child = true;
        host.sys(101).parent_group = Some(102);
        assert_eq!(host.value(1, "system"), Property::Bindable(Some(102)));

        host.file(1).path = b"/a".to_vec();
        host.sys(100).folder_view_mode = b"never".to_vec();
        assert_eq!(host.value(1, "directory"), Property::String(Vec::new()));

        host.file(1).path = b"..".to_vec();
        host.sys(100).folder_view_mode = b"always".to_vec();
        host.sys(100).group_child = true;
        host.sys(100).collection = false;
        host.sys(100).parent_group = Some(102);
        assert_eq!(host.value(1, "directory"), Property::String(Vec::new()));

        host.sys(100).parent_group = None;
        host.file(2).breadcrumb = b"snes > A".to_vec();
        host.file(1).parent = Some(2);
        host.sys(100).folder_view_mode = b"having multiple games".to_vec();
        host.file(2).unique_game = true;
        assert_eq!(host.value(1, "directory"), Property::String(Vec::new()));
        host.file(2).unique_game = false;
        assert_eq!(
            host.value(1, "directory"),
            Property::String(bytes("snes > A"))
        );
        host.file(2).virtual_display = true;
        assert_eq!(host.value(1, "directory"), Property::String(Vec::new()));
        host.file(2).virtual_display = false;

        host.sys(100).collection = true;
        host.sys(100).root = Some(2);
        host.file(1).parent = Some(2);
        assert_eq!(host.value(1, "directory"), Property::String(Vec::new()));
        host.file(3).breadcrumb = b"other".to_vec();
        host.file(1).parent = Some(3);
        assert_eq!(host.value(1, "directory"), Property::String(bytes("other")));
    }

    #[test]
    fn bindable_parents() {
        let mut host = TestHost::default();
        host.file(1).system = Some(100);
        host.file(1).source_system = Some(100);
        host.file(1).path = b"/a".to_vec();

        host.sys(100).parent_group = Some(100);
        assert_eq!(bindable_parent(&host, 1), Some(100));

        host.sys(100).parent_group = None;
        assert_eq!(bindable_parent(&host, 1), Some(100));

        host.sys(100).parent_group = Some(101);
        host.sys(101).folder_view_mode = b"never".to_vec();
        assert_eq!(bindable_parent(&host, 1), Some(101));

        host.sys(101).folder_view_mode = b"having multiple games".to_vec();
        host.sys(101).root = Some(2);
        host.file(2).children = vec![3, 4];
        host.file(3).file_type = TYPE_FOLDER;
        host.file(3).children = vec![1];
        host.file(4).file_type = TYPE_GAME;
        assert_eq!(bindable_parent(&host, 1), Some(101));

        host.file(3).children = vec![5];
        assert_eq!(bindable_parent(&host, 1), Some(100));

        host.file(1).parent = Some(6);
        host.file(6).system = Some(102);
        host.file(6).parent = Some(7);
        host.file(7).system = Some(103);
        assert_eq!(bindable_parent(&host, 1), Some(103));

        host.file(1).path = b"..".to_vec();
        host.sys(100).collection = true;
        host.sys(100).root = Some(2);
        host.file(2).parent = Some(8);
        host.file(8).system = Some(104);
        assert_eq!(bindable_parent(&host, 1), Some(104));

        host.file(2).parent = None;
        host.sys(100).collection = false;
        host.sys(100).parent_group = Some(101);
        host.sys(100).group_child = true;
        assert_eq!(bindable_parent(&host, 1), Some(101));
    }
}
