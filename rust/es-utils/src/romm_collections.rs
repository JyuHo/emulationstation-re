//! The collections of the games of `RomM`: what the server tells of them, and their names in ES.

use crate::files::read_text;
use crate::json_view::View;
use crate::os::OsStrExt;
use crate::path;
use crate::replace::{replace, Kind};
use crate::text::{self, trim};
use crate::xml;
use crate::xml_tree::{Tree, ROOT};
use std::borrow::Cow;
use std::collections::{BTreeMap, BTreeSet};
use std::ffi::OsStr;
use std::fs;
use std::path::Path;

pub struct Collection<'a> {
    /// `c` or `s`, then its number: the smart ones have their own numbers
    pub key: String,
    /// The favorite games of the user
    pub is_favorite: bool,
    /// The other users can share theirs
    pub is_mine: bool,
    pub owner: &'a [u8],
    pub name: &'a [u8],
    pub updated: &'a [u8],
    /// The numbers of its games on the server
    pub games: Vec<i32>,
}

fn collection(item: View, is_smart: bool, user: Option<i64>) -> Option<Collection> {
    let id = item.get("id").whole().filter(|id| *id > 0)?;
    let owner = item.get("user_id").whole();
    let is_favorite = !is_smart && item.get("is_favorite").is_true();
    Some(Collection {
        key: format!("{}{id}", if is_smart { 's' } else { 'c' }),
        is_favorite: is_favorite && user.is_some() && owner == user,
        // When the user is not known, nothing is shown as the one of somebody else
        is_mine: user.is_none() || owner.is_none() || owner == user,
        owner: item.field("owner_username"),
        name: item.field("name"),
        updated: item.field("updated_at"),
        games: item
            .get("rom_ids")
            .items()
            .filter_map(View::integer)
            .collect(),
    })
}

/// The collections of an answer of the server. `user`: the number of the one who is connected.
pub fn read(list: View, is_smart: bool, user: Option<i64>) -> impl Iterator<Item = Collection> {
    list.items()
        .filter_map(move |item| collection(item, is_smart, user))
}

/// The name that is shown. The one of another user has the name of its owner: many are called "Favourites".
pub fn label(name: &[u8], owner: &[u8], is_mine: bool) -> Vec<u8> {
    if is_mine {
        return name.to_vec();
    }
    let owner = if owner.is_empty() { b"shared" } else { owner };
    [name, b" (", owner, b")"].concat()
}

/// The name for a file, and for a setting where commas separate the names
pub fn file_name(name: &[u8]) -> Vec<u8> {
    let is_forbidden = |byte: u8| byte < b' ' || b"/\\:*?\"<>|,".contains(&byte);
    let allowed = |byte: &u8| if is_forbidden(*byte) { b'-' } else { *byte };
    let name: Vec<u8> = name.iter().map(allowed).collect();
    let name = trim(&name);
    let start = name.iter().position(|byte| *byte != b'.');
    name[start.unwrap_or(name.len())..].to_vec()
}

/// The first name that is free: a collection of the user is never replaced.
pub fn free_name(name: &[u8], is_taken: impl Fn(&[u8]) -> bool) -> Vec<u8> {
    let name = if name.is_empty() { b"RomM" } else { name };
    let mut free = name.to_vec();
    let mut number = 1;
    while is_taken(&free) {
        let end = match number {
            1 => " (RomM)".to_string(),
            _ => format!(" (RomM {number})"),
        };
        free = [name, end.as_bytes()].concat();
        number += 1;
    }
    free
}

/// A collection as kept in `collections.xml`.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Stored {
    pub key: Vec<u8>,
    pub smart: bool,
    pub favorite: bool,
    pub mine: bool,
    pub owner: Vec<u8>,
    pub name: Vec<u8>,
    pub updated: Vec<u8>,
    pub games: Vec<(Vec<u8>, Vec<u8>)>,
}

fn is_true(value: Option<&[u8]>) -> bool {
    value.is_some_and(|value| value.first().is_some_and(|byte| b"1tTyY".contains(byte)))
}

/// The contents of `collections.xml`.
pub fn snapshot_xml(collections: &[Stored]) -> Vec<u8> {
    let mut tree = Tree::default();
    let root = tree.append(ROOT, b"rommCollections");
    tree.add_attribute(root, b"version", b"1");
    for collection in collections {
        let node = tree.append(root, b"collection");
        tree.add_attribute(node, b"key", &collection.key);
        tree.add_attribute(
            node,
            b"smart",
            if collection.smart { b"true" } else { b"false" },
        );
        if collection.favorite {
            tree.add_attribute(node, b"favorite", b"true");
        }
        if !collection.mine {
            tree.add_attribute(node, b"mine", b"false");
        }
        if !collection.owner.is_empty() {
            tree.add_attribute(node, b"owner", &collection.owner);
        }
        tree.add_attribute(node, b"name", &collection.name);
        tree.add_attribute(node, b"updated", &collection.updated);
        for (system, file) in &collection.games {
            let game = tree.append(node, b"game");
            tree.add_attribute(game, b"system", system);
            tree.add_attribute(game, b"file", file);
        }
    }
    tree.to_xml(b"\t")
}

/// Reads `collections.xml`. None if it cannot be read or is damaged.
pub fn read_snapshot(data: &[u8]) -> Option<Vec<Stored>> {
    let owned;
    let text = match xml::to_utf8(data) {
        Cow::Owned(text) => {
            owned = text;
            &owned[..]
        }
        Cow::Borrowed(text) => text,
    };
    let (tree, error) = Tree::parse(text.to_vec(), false);
    if error.is_some() {
        return None;
    }
    let root = tree.child(ROOT, b"rommCollections");
    let mut collections = Vec::new();
    let mut node = tree.first_child(root);
    while node != ROOT {
        if tree.name(node) == b"collection" {
            let key = tree.attribute(node, b"key").unwrap_or_default().to_vec();
            if !key.is_empty() {
                let mut games = Vec::new();
                let mut game = tree.first_child(node);
                while game != ROOT {
                    if tree.name(game) == b"game" {
                        games.push((
                            tree.attribute(game, b"system").unwrap_or_default().to_vec(),
                            tree.attribute(game, b"file").unwrap_or_default().to_vec(),
                        ));
                    }
                    game = tree.next(game);
                }
                collections.push(Stored {
                    key,
                    smart: is_true(tree.attribute(node, b"smart")),
                    favorite: is_true(tree.attribute(node, b"favorite")),
                    mine: tree
                        .attribute(node, b"mine")
                        .is_none_or(|value| is_true(Some(value))),
                    owner: tree.attribute(node, b"owner").unwrap_or_default().to_vec(),
                    name: tree.attribute(node, b"name").unwrap_or_default().to_vec(),
                    updated: tree
                        .attribute(node, b"updated")
                        .unwrap_or_default()
                        .to_vec(),
                    games,
                });
            }
        }
        node = tree.next(node);
    }
    Some(collections)
}

/// Writes `collections.xml`; the old file stays whole until the new one is complete.
pub fn write_snapshot(path: &Path, collections: &[Stored]) -> bool {
    replace(path, &snapshot_xml(collections), Kind::Temporary).is_ok()
}

/// Reads `collections.xml` from its file.
pub fn read_snapshot_file(path: &Path) -> Option<Vec<Stored>> {
    read_snapshot(&std::fs::read(path).ok()?)
}

/// What turns the selected collections into the collections of ES: the settings of ES, the lines of their games and
/// their messages. The files of the collections are written by this module.
pub trait Host {
    /// The line of a game in a custom collection file (`GamesFolder::lineOfGame`)
    fn line_of_game(&self, path: &[u8]) -> Vec<u8>;
    fn setting(&self, name: &[u8]) -> Vec<u8>;
    fn set_setting(&self, name: &[u8], value: &[u8]);
    fn save_settings(&self);
    fn log(&self, message: &[u8]);
}

/// What `apply` needs from the settings of RomM and of ES. The paths are those of the server being prepared.
pub struct Config<'a> {
    /// RomM is usable and its library snapshot is there
    pub active: bool,
    pub snapshot_path: &'a [u8],
    pub collections_folder: &'a [u8],
    pub owned_manifest_path: &'a [u8],
    pub config_directory: &'a [u8],
    /// Keys of the collections that the player chose (`c<id>`, `s<id>`)
    pub collections: &'a [&'a [u8]],
    /// Systems hidden in the RomM menu
    pub hidden_systems: &'a [&'a [u8]],
    /// ES system -> its folder, normalized like `SystemData`
    pub system_paths: &'a [(&'a [u8], &'a [u8])],
}

fn path_of(bytes: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(bytes))
}

fn collection_file(folder: &[u8], name: &[u8]) -> Vec<u8> {
    [folder, b"/custom-", name, b".cfg"].concat()
}

fn read_owned(manifest: &[u8]) -> BTreeSet<Vec<u8>> {
    let mut owned = BTreeSet::new();
    if !path_of(manifest).exists() {
        return owned;
    }
    text::split(&read_text(path_of(manifest)), b'\n', false, |line| {
        let name = trim(line);
        if !name.is_empty() {
            owned.insert(name.to_vec());
        }
    });
    owned
}

fn write_atomic(file: &[u8], content: &[u8]) -> bool {
    replace(path_of(file), content, Kind::Usual).is_ok()
}

/// Turns the selected RomM collections into custom collections of ES (`custom-<name>.cfg` and
/// `CollectionSystemsCustom`) and removes the ones that are no longer selected.
pub fn apply(config: &Config, host: &impl Host) {
    let owned = read_owned(config.owned_manifest_path);
    let mut desired: BTreeMap<Vec<u8>, Vec<u8>> = BTreeMap::new();

    if config.active && !config.collections.is_empty() {
        let mut collections = read_snapshot_file(path_of(config.snapshot_path)).unwrap_or_default();
        collections.sort_by(|a, b| a.key.cmp(&b.key));

        for collection in collections {
            if !config.collections.contains(&collection.key.as_slice()) {
                continue;
            }

            // Never take the name of a collection made by the user (or of another RomM collection)
            let wanted = file_name(&label(&collection.name, &collection.owner, collection.mine));
            let es_name = free_name(&wanted, |name| {
                let file = collection_file(config.collections_folder, name);
                let used_by_user = !owned.contains(name) && path_of(&file).exists();
                used_by_user || desired.contains_key(name)
            });

            let mut content = Vec::new();
            for (system, file) in &collection.games {
                let Some(system_path) = config
                    .system_paths
                    .iter()
                    .find(|(name, _)| *name == system.as_slice())
                    .map(|(_, path)| *path)
                else {
                    continue;
                };

                let joined = [system_path, b"/", path::file_name(file)].concat();
                let game_path = path::generic(&joined);
                let game_path = game_path.as_ref();

                // Games of hidden systems: only the downloaded ones are visible
                if config.hidden_systems.contains(&system.as_slice())
                    && !path_of(game_path).exists()
                {
                    continue;
                }

                // Same format as ES writes it (CollectionSystemManager::saveCustomCollection)
                content.extend_from_slice(&host.line_of_game(game_path));
                content.push(b'\n');
            }

            desired.insert(es_name, content);
        }
    }

    let mut shown = Vec::new();
    text::split(
        &host.setting(b"CollectionSystemsCustom"),
        b',',
        true,
        |name| {
            shown.push(name.to_vec());
        },
    );
    let mut setting_changed = false;

    // Remove RomM collections no longer wanted
    for name in &owned {
        if desired.contains_key(name) {
            continue;
        }

        let _ = fs::remove_file(path_of(&collection_file(config.collections_folder, name)));
        if let Some(index) = shown.iter().position(|other| other == name) {
            shown.remove(index);
            setting_changed = true;
        }

        host.log(&[&b"RomM: collection removed : "[..], name.as_slice()].concat());
    }

    // Write the wanted ones (only when the content changed)
    if !desired.is_empty() {
        let _ = fs::create_dir_all(path_of(config.collections_folder));
    }

    for (name, content) in &desired {
        let path = collection_file(config.collections_folder, name);
        if !path_of(&path).exists() || read_text(path_of(&path)) != *content {
            write_atomic(&path, content);
        }

        // Shown when created; afterwards the user's choice in ES collection settings is kept
        if !owned.contains(name) && !shown.contains(name) {
            shown.push(name.clone());
            setting_changed = true;
        }
    }

    // Manifest of the collection files that belong to RomM
    if desired.is_empty() {
        let _ = fs::remove_file(path_of(config.owned_manifest_path));
    } else {
        let mut manifest = Vec::new();
        for name in desired.keys() {
            manifest.extend_from_slice(name);
            manifest.push(b'\n');
        }

        let _ = fs::create_dir_all(path_of(config.config_directory));
        write_atomic(config.owned_manifest_path, &manifest);
    }

    if setting_changed {
        shown.sort(); // as `vectorToCommaString`
        let joined = shown.join(&b","[..]);
        host.set_setting(b"CollectionSystemsCustom", &joined);
        host.save_settings();
    }

    if !desired.is_empty() || !owned.is_empty() {
        host.log(format!("RomM: {} collections", desired.len()).as_bytes());
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::Json;

    const LIST: &str = r#"[
        {"id": 3, "name": "A", "is_favorite": true, "user_id": 7, "rom_ids": [5, "6", 99999999999, 8]},
        {"id": 4, "name": "B", "is_favorite": true, "user_id": 9, "owner_username": "bob"},
        {"id": 0}, {"name": "no number"}, 12, {"id": 5}]"#;

    fn list(is_smart: bool, user: Option<i64>) -> Vec<(String, bool, bool)> {
        let json = Json::parse(LIST.as_bytes()).unwrap();
        read(View::root(&json), is_smart, user)
            .map(|collection| (collection.key, collection.is_favorite, collection.is_mine))
            .collect()
    }

    #[test]
    fn answer_of_the_server() {
        let all = |keys: [&str; 3], states: [(bool, bool); 3]| {
            let list = keys.iter().zip(states);
            list.map(|(key, state)| (key.to_string(), state.0, state.1))
                .collect::<Vec<_>>()
        };
        let mine = [(true, true), (false, false), (false, true)];
        assert_eq!(list(false, Some(7)), all(["c3", "c4", "c5"], mine));
        let mine = [(false, true), (false, false), (false, true)];
        assert_eq!(list(true, Some(7)), all(["s3", "s4", "s5"], mine));
        assert_eq!(
            list(false, None),
            all(["c3", "c4", "c5"], [(false, true); 3])
        );

        let json = Json::parse(LIST.as_bytes()).unwrap();
        let first = read(View::root(&json), false, None).next().unwrap();
        assert_eq!(first.name, b"A");
        assert_eq!(first.games, [5, 8]);
    }

    #[test]
    fn names() {
        assert_eq!(label(b"Best", b"bob", true), b"Best");
        assert_eq!(label(b"Best", b"bob", false), b"Best (bob)");
        assert_eq!(label(b"Best", b"", false), b"Best (shared)");
        assert_eq!(file_name(b" ..a/b,c\n "), b"a-b-c-");
        assert_eq!(file_name(b"..."), b"");
    }

    #[test]
    fn names_already_used() {
        let free = |name: &[u8], taken: &[&[u8]]| free_name(name, |name| taken.contains(&name));
        assert_eq!(free(b"A", &[b"B"]), b"A");
        assert_eq!(free(b"A", &[b"A"]), b"A (RomM)");
        assert_eq!(free(b"A", &[b"A", b"A (RomM)"]), b"A (RomM 2)");
        assert_eq!(free(b"", &[b"RomM"]), b"RomM (RomM)");
    }

    #[test]
    fn snapshot() {
        let collections = [
            Stored {
                key: b"c3".to_vec(),
                smart: false,
                favorite: true,
                mine: false,
                owner: b"bob & co".to_vec(),
                name: b"Best".to_vec(),
                updated: b"2026-01-02".to_vec(),
                games: vec![
                    (b"snes".to_vec(), b"Game, The.zip".to_vec()),
                    (b"nes".to_vec(), b"Other.nes".to_vec()),
                ],
            },
            Stored {
                key: b"s4".to_vec(),
                smart: true,
                favorite: false,
                mine: true,
                owner: Vec::new(),
                name: b"Favourites".to_vec(),
                updated: Vec::new(),
                games: Vec::new(),
            },
        ];
        let xml = snapshot_xml(&collections);
        let text = String::from_utf8(xml.clone()).unwrap();
        assert!(text.contains("<collection key=\"c3\" smart=\"false\" favorite=\"true\" mine=\"false\" owner=\"bob &amp; co\" name=\"Best\" updated=\"2026-01-02\">"));
        assert!(text.contains("<game system=\"snes\" file=\"Game, The.zip\" />"));
        assert!(text
            .contains("<collection key=\"s4\" smart=\"true\" name=\"Favourites\" updated=\"\" />"));
        assert_eq!(read_snapshot(&xml), Some(collections.to_vec()));

        let partial = br#"<rommCollections version="1"><collection key="c1" smart="1" mine="0"><game system="gb" file="a.gb"/></collection><collection key=""/></rommCollections>"#;
        assert_eq!(
            read_snapshot(partial),
            Some(vec![Stored {
                key: b"c1".to_vec(),
                smart: true,
                favorite: false,
                mine: false,
                owner: Vec::new(),
                name: Vec::new(),
                updated: Vec::new(),
                games: vec![(b"gb".to_vec(), b"a.gb".to_vec())],
            }])
        );
        assert_eq!(read_snapshot(b"<other/>"), Some(Vec::new()));
        assert_eq!(read_snapshot(b"<rommCollections>"), None);

        let folder = std::env::temp_dir().join(format!("es-collections-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let path = folder.join("collections.xml");
        assert!(write_snapshot(&path, &collections));
        assert_eq!(read_snapshot_file(&path), Some(collections.to_vec()));
        assert!(!write_snapshot(&folder, &collections));
        std::fs::remove_dir_all(&folder).unwrap();
    }

    struct TestHost {
        settings: std::cell::RefCell<BTreeMap<Vec<u8>, Vec<u8>>>,
        saves: std::cell::Cell<usize>,
        logs: std::cell::RefCell<Vec<String>>,
    }

    impl TestHost {
        fn new(shown: &str) -> Self {
            let mut settings = BTreeMap::new();
            settings.insert(
                b"CollectionSystemsCustom".to_vec(),
                shown.as_bytes().to_vec(),
            );
            TestHost {
                settings: std::cell::RefCell::new(settings),
                saves: std::cell::Cell::new(0),
                logs: std::cell::RefCell::new(Vec::new()),
            }
        }
    }

    impl Host for TestHost {
        fn line_of_game(&self, path: &[u8]) -> Vec<u8> {
            [b"game:", path].concat()
        }
        fn setting(&self, name: &[u8]) -> Vec<u8> {
            self.settings
                .borrow()
                .get(name)
                .cloned()
                .unwrap_or_default()
        }
        fn set_setting(&self, name: &[u8], value: &[u8]) {
            self.settings
                .borrow_mut()
                .insert(name.to_vec(), value.to_vec());
        }
        fn save_settings(&self) {
            self.saves.set(self.saves.get() + 1);
        }
        fn log(&self, message: &[u8]) {
            self.logs
                .borrow_mut()
                .push(String::from_utf8(message.to_vec()).unwrap());
        }
    }

    #[test]
    fn applies_selected_collections() {
        let root =
            std::env::temp_dir().join(format!("es-collections-apply-{}", std::process::id()));
        let _ = fs::remove_dir_all(&root);
        fs::create_dir_all(root.join("collections")).unwrap();
        fs::create_dir_all(root.join("config")).unwrap();
        fs::create_dir_all(root.join("roms/snes")).unwrap();
        fs::create_dir_all(root.join("roms/hidden")).unwrap();
        fs::write(root.join("roms/hidden/seen.sfc"), b"").unwrap();
        // a collection made by the user, that keeps its name
        fs::write(root.join("collections/custom-Best.cfg"), b"user").unwrap();
        fs::write(root.join("config/collections-owned.txt"), b"old\nBest\n").unwrap();
        fs::write(root.join("collections/custom-old.cfg"), b"old").unwrap();
        let shown = "Best,other,old";
        fs::write(root.join("collections/custom-other.cfg"), b"other").unwrap();

        let snapshot = root.join("collections.xml");
        let base = root.to_string_lossy().replace('\\', "/");
        let path = |name: &str| format!("{base}/{name}").into_bytes();
        fs::write(
            &snapshot,
            br#"<rommCollections version="1">
<collection key="c1" smart="false" mine="true" name="Best"><game system="snes" file="sub/a & b.zip"/><game system="missing" file="x"/></collection>
<collection key="s2" smart="true" mine="false" owner="bob" name="Best"><game system="hidden" file="seen.sfc"/><game system="hidden" file="gone.sfc"/></collection>
<collection key="c3" smart="false" name="Not selected"><game system="snes" file="a.zip"/></collection>
</rommCollections>"#,
        )
        .unwrap();

        let keys = [&b"c1"[..], b"s2"];
        let hidden = [&b"hidden"[..]];
        let snes = path("roms/snes");
        let hidden_path = path("roms/hidden");
        let paths = [
            (&b"snes"[..], snes.as_slice()),
            (&b"hidden"[..], hidden_path.as_slice()),
        ];
        let snapshot_path = path("collections.xml");
        let folder = path("collections");
        let manifest = path("config/collections-owned.txt");
        let config_dir = path("config");
        let config = Config {
            active: true,
            snapshot_path: &snapshot_path,
            collections_folder: &folder,
            owned_manifest_path: &manifest,
            config_directory: &config_dir,
            collections: &keys,
            hidden_systems: &hidden,
            system_paths: &paths,
        };
        let host = TestHost::new(shown);
        apply(&config, &host);

        assert_eq!(
            fs::read(root.join("collections/custom-Best.cfg")).unwrap(),
            format!("game:{base}/roms/snes/a & b.zip\n").into_bytes()
        );
        // the hidden system only keeps the downloaded game
        let hidden_name = String::from_utf8(file_name(&label(b"Best", b"bob", false))).unwrap();
        let hidden_content =
            fs::read(root.join(format!("collections/custom-{hidden_name}.cfg"))).unwrap();
        let content = String::from_utf8(hidden_content).unwrap();
        assert!(content.contains(&format!("{base}/roms/hidden/seen.sfc")));
        assert!(!content.contains("gone.sfc"));
        assert!(!root.join("collections/custom-old.cfg").exists());
        assert!(!root.join("collections/custom-Not selected.cfg").exists());
        assert_eq!(
            host.setting(b"CollectionSystemsCustom"),
            b"Best,Best (bob),other".to_vec()
        );
        assert_eq!(hidden_name, "Best (bob)");
        assert_eq!(host.saves.get(), 1);
        assert_eq!(
            fs::read(path_of(&manifest)).unwrap(),
            b"Best\nBest (bob)\n".to_vec()
        );
        assert!(host
            .logs
            .borrow()
            .contains(&"RomM: collection removed : old".to_string()));

        // without an active library, every owned collection is removed and the setting keeps only the user's ones
        let host = TestHost::new(&format!("Best,other,{hidden_name}"));
        let inactive = Config {
            active: false,
            ..config
        };
        apply(&inactive, &host);
        assert!(!root
            .join(format!("collections/custom-{hidden_name}.cfg"))
            .exists());
        assert_eq!(host.setting(b"CollectionSystemsCustom"), b"other");
        assert!(!path_of(&manifest).exists());
        assert_eq!(host.saves.get(), 1);

        fs::remove_dir_all(&root).unwrap();
    }
}
