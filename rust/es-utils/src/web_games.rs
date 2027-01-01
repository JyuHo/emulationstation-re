//! What the web API tells and receives about the games: their description in JSON, the fields and the medias that a
//! client sends back.

use crate::json::{Json, Value};
use crate::json_view::View;
use crate::json_write::Writer;
use crate::md5::Md5;
use crate::metadata::{find, Id, Kind, FIELDS};

/// Spaces for each level of the answers.
const INDENT: Option<usize> = Some(4);

pub struct Game<'a> {
    /// The MD5 of its path
    pub id: &'a [u8],
    pub path: &'a [u8],
    pub name: &'a [u8],
    pub system: &'a [u8],
    /// The system that has its medias: not the collection where it was found
    pub source: &'a [u8],
}

/// The descriptions, for an answer.
pub struct Games {
    writer: Writer,
    is_list: bool,
}

impl Games {
    pub fn new(is_list: bool) -> Self {
        let mut writer = Writer::new(INDENT);
        if is_list {
            writer.open(b'[');
        }
        Self { writer, is_list }
    }

    /// `value` gives a field. The medias are the addresses of this server, unless `has_paths`.
    pub fn add(&mut self, game: &Game, has_paths: bool, value: impl Fn(Id) -> Vec<u8>) {
        self.writer.open(b'{');
        for (key, text) in [
            ("id", game.id),
            ("path", game.path),
            ("name", game.name),
            ("systemName", game.system),
        ] {
            self.writer.key(key.as_bytes());
            self.writer.text(text);
        }
        for field in FIELDS.iter().filter(|field| field.id != Id::Name) {
            let mut text = value(field.id);
            if text.is_empty() {
                continue;
            }
            let key = field.key.as_bytes();
            if field.kind == Kind::Path && !has_paths {
                text = [
                    b"/systems/",
                    game.source,
                    b"/games/",
                    game.id,
                    b"/media/",
                    key,
                ]
                .concat();
            }
            self.writer.key(shown_key(field.id, key));
            self.writer.text(&text);
        }
        self.writer.close(b'}');
    }

    pub fn finish(mut self) -> Vec<u8> {
        if self.is_list {
            self.writer.close(b']');
        }
        self.writer.as_text().to_vec()
    }
}

/// The MD5 of the path of a game, which is its id in the web API.
pub fn game_id(path: &[u8]) -> Vec<u8> {
    let mut md5 = Md5::new();
    md5.update(path);
    crate::hex(&md5.digest()).into_bytes()
}

/// The folders and games below a system, as the web API walks them. The children are in their order.
pub trait FileTree {
    type Node: Copy + Eq;

    fn children(&self, folder: Self::Node) -> Vec<Self::Node>;
    /// A folder is walked into; anything else is a game or a placeholder to test.
    fn is_folder(&self, node: Self::Node) -> bool;
    fn path(&self, node: Self::Node) -> Vec<u8>;
}

/// Whether a system is a folder of the file manager: a real game system with a root folder, not a collection
/// or a group.
pub fn is_folder_system(
    collection: bool,
    group_system: bool,
    game_system: bool,
    has_root: bool,
) -> bool {
    !collection && !group_system && game_system && has_root
}

/// The first file whose path has this MD5, walking the folders with a stack: the last folder pushed is searched first.
pub fn find_file_by_id<T: FileTree>(tree: &T, root: T::Node, id: &[u8]) -> Option<T::Node> {
    let mut stack = vec![root];
    while let Some(current) = stack.pop() {
        for child in tree.children(current) {
            if tree.is_folder(child) {
                stack.push(child);
            } else if game_id(&tree.path(child)) == id {
                return Some(child);
            }
        }
    }
    None
}

/// The files below a folder in the order of the walk of [`find_file_by_id`], folders left out.
pub fn list_files<T: FileTree>(tree: &T, root: T::Node) -> Vec<T::Node> {
    let mut files = Vec::new();
    let mut stack = vec![root];
    while let Some(current) = stack.pop() {
        for child in tree.children(current) {
            if tree.is_folder(child) {
                stack.push(child);
            } else {
                files.push(child);
            }
        }
    }
    files
}

/// The systems and their games, for the launch page that finds a game by its path.
pub trait SearchHost {
    type System: Copy;
    type Game: Copy;

    fn systems(&self) -> Vec<Self::System>;
    fn is_collection(&self, system: Self::System) -> bool;
    fn is_game_system(&self, system: Self::System) -> bool;
    fn games(&self, system: Self::System) -> Vec<Self::Game>;
    fn full_path(&self, game: Self::Game) -> Vec<u8>;
    fn path(&self, game: Self::Game) -> Vec<u8>;
}

/// The first game of a real system whose full path or path is `path`.
pub fn find_game_by_path<H: SearchHost>(host: &H, path: &[u8]) -> Option<H::Game> {
    for system in host.systems() {
        // A group's parent is a real system with games of its own; synthetic groups are not.
        if host.is_collection(system) || !host.is_game_system(system) {
            continue;
        }
        for game in host.games(system) {
            if host.full_path(game).as_slice() == path || host.path(game).as_slice() == path {
                return Some(game);
            }
        }
    }
    None
}

/// The systems and collections that can hold a game path.
pub trait CollectionsHost {
    type System: Copy;

    fn system_count(&self) -> usize;
    fn system_at(&self, place: usize) -> Self::System;
    fn is_collection(&self, system: Self::System) -> bool;
    /// `collection->getRootFolder()->FindByPath(path) != nullptr`
    fn has_path(&self, system: Self::System, path: &[u8]) -> bool;
}

/// The collections that hold a game, in the order of the systems.
pub fn collections_with_path<H: CollectionsHost>(host: &H, path: &[u8]) -> Vec<H::System> {
    let mut found = Vec::new();
    for place in 0..host.system_count() {
        let system = host.system_at(place);
        if host.is_collection(system) && host.has_path(system, path) {
            found.push(system);
        }
    }
    found
}

/// The answer to the running game page: its JSON, or the message that none runs.
pub fn running_game_reply(game: &[u8]) -> (u16, &[u8]) {
    if game.is_empty() {
        (201, br#"{"msg":"NO GAME RUNNING"}"#)
    } else {
        (200, game)
    }
}

/// The answer to the idle page.
pub fn idle_reply(is_idle: bool) -> (u16, &'static [u8]) {
    if is_idle {
        (200, b"[ true ]")
    } else {
        (201, b"[ false ]")
    }
}

/// The capabilities that the web API reports for a version.
pub fn caps(version: &[u8]) -> Vec<u8> {
    let mut json = Json::new();
    let field = json.get_or_add(0, b"Version");
    json.set(field, Value::Text(version.to_vec()));
    let field = json.get_or_add(0, b"SortName");
    json.set(field, Value::Bool(false));
    let field = json.get_or_add(0, b"GameSelectedOnLaunch");
    json.set(field, Value::Bool(true));
    json.to_text(0, INDENT)
}

/// `id` is the one of the game: the one of the scraper has another name.
fn shown_key(id: Id, key: &[u8]) -> &[u8] {
    if id == Id::ScraperId {
        b"scraperId"
    } else {
        key
    }
}

/// Gives the fields that a client sent. The medias are sent apart.
pub fn read(text: &[u8], mut set: impl FnMut(Id, &[u8])) {
    let Ok(json) = Json::parse(text) else {
        return;
    };
    let root = View::root(&json);
    for field in FIELDS.iter().filter(|field| field.kind != Kind::Path) {
        let key = shown_key(field.id, field.key.as_bytes());
        let value = std::str::from_utf8(key).map(|key| root.get(key));
        if let Some(value) = value.ok().filter(|value| value.is_text()) {
            set(field.id, value.text());
        }
    }
}

/// The field and the extension of a media that a client sent, if it is one that ES can show there.
pub fn media(key: &[u8], content_type: &[u8]) -> Option<(Id, Vec<u8>)> {
    let place = content_type.iter().position(|&byte| byte == b'/')?;
    let (group, kind) = (&content_type[..place], &content_type[place + 1..]);
    let extension = match (group, kind) {
        (b"image", b"jpeg") => b"jpg",
        (b"image", b"svg+xml") => b"svg",
        (b"video", b"quicktime") => b"mov",
        (b"image" | b"video" | b"application", kind) => kind,
        _ => return None,
    };
    let field = find(key).filter(|field| field.kind == Kind::Path)?;
    let known: &[&[u8]] = match field.id {
        Id::Video => &[b"mp4", b"avi", b"mkv", b"webm"],
        Id::Manual | Id::Magazine => &[b"pdf", b"cbz"],
        Id::Map => &[b"jpg", b"png", b"gif", b"pdf", b"cbz"],
        _ => &[b"jpg", b"png", b"gif"],
    };
    known
        .contains(&extension)
        .then(|| (field.id, [b".", extension].concat()))
}

/// A system as the web API describes it.
pub struct System<'a> {
    pub name: &'a [u8],
    pub full_name: &'a [u8],
    pub hardware_type: &'a [u8],
    pub manufacturer: &'a [u8],
    pub release_year: i32,
    pub theme: &'a [u8],
    pub extensions: Vec<&'a [u8]>,
    pub visible: bool,
    pub group: &'a [u8],
    pub collection: bool,
    pub game_system: bool,
    pub group_system: bool,
    pub total_games: i32,
    pub visible_games: i32,
    pub favorite_games: i32,
    pub played_games: i32,
    pub hidden_games: i32,
    pub most_played_game: &'a [u8],
    /// The path in the theme, if it has a logo.
    pub logo: Option<&'a [u8]>,
}

fn flag(value: bool) -> Value {
    Value::Text(if value {
        b"true".to_vec()
    } else {
        b"false".to_vec()
    })
}

fn add_text(json: &mut Json, node: usize, name: &[u8], value: &[u8]) {
    let field = json.get_or_add(node, name);
    json.set(field, Value::Text(value.to_vec()));
}

fn add_int(json: &mut Json, node: usize, name: &[u8], value: i32) {
    let field = json.get_or_add(node, name);
    json.set(field, Value::Integer(i64::from(value)));
}

fn write_system(json: &mut Json, node: usize, system: &System, localpaths: bool) {
    add_text(json, node, b"name", system.name);
    add_text(json, node, b"fullname", system.full_name);
    add_text(json, node, b"hardwareType", system.hardware_type);
    add_text(json, node, b"manufacturer", system.manufacturer);
    if system.release_year != 0 {
        add_int(json, node, b"releaseYear", system.release_year);
    }
    add_text(json, node, b"theme", system.theme);
    if !system.extensions.is_empty() {
        let list = json.get_or_add(node, b"extensions");
        json.set(list, Value::Array(Vec::new()));
        for extension in &system.extensions {
            let item = json.push(list);
            json.set(item, Value::Text(extension.to_vec()));
        }
    }
    let visible = json.get_or_add(node, b"visible");
    json.set(visible, flag(system.visible));
    if !system.group.is_empty() {
        add_text(json, node, b"group", system.group);
    }
    let collection = json.get_or_add(node, b"collection");
    json.set(collection, flag(system.collection));
    let game_system = json.get_or_add(node, b"gamesystem");
    json.set(game_system, flag(system.game_system));
    let group_system = json.get_or_add(node, b"groupsystem");
    json.set(group_system, flag(system.group_system));
    add_int(json, node, b"totalGames", system.total_games);
    add_int(json, node, b"visibleGames", system.visible_games);
    add_int(json, node, b"favoriteGames", system.favorite_games);
    add_int(json, node, b"playedGames", system.played_games);
    add_int(json, node, b"hiddenGames", system.hidden_games);
    add_text(json, node, b"mostPlayedGame", system.most_played_game);
    if let Some(logo) = system.logo {
        let field = json.get_or_add(node, b"logo");
        if localpaths {
            json.set(field, Value::Text(logo.to_vec()));
        } else {
            json.set(
                field,
                Value::Text([b"/systems/", system.name, b"/logo"].concat()),
            );
        }
    }
}

/// One system as the web API describes it.
pub fn system_json(system: &System, localpaths: bool) -> Vec<u8> {
    let mut json = Json::new();
    write_system(&mut json, 0, system, localpaths);
    json.to_text(0, INDENT)
}

/// The list of systems as the web API describes them.
pub fn system_list_json(systems: &[System], localpaths: bool) -> Vec<u8> {
    let mut json = Json::new();
    json.set(0, Value::Array(Vec::new()));
    for system in systems {
        let item = json.push(0);
        write_system(&mut json, item, system, localpaths);
    }
    json.to_text(0, INDENT)
}

#[cfg(test)]
mod tests {
    use super::*;

    const GAME: Game = Game {
        id: b"12",
        path: b"/roms/a \"b\".zip",
        name: b"A",
        system: b"favorites",
        source: b"snes",
    };

    fn value(id: Id) -> Vec<u8> {
        match id {
            Id::Name => b"not shown".to_vec(),
            Id::Image => b"/a.png".to_vec(),
            Id::ScraperId => b"7".to_vec(),
            _ => Vec::new(),
        }
    }

    #[test]
    fn descriptions() {
        let mut one = Games::new(false);
        one.add(&GAME, false, value);
        let start = "{\n    \"id\": \"12\",\n    \"path\": \"/roms/a \\\"b\\\".zip\",\n    \"name\": \"A\",\n    \"systemName\": \"favorites\",\n";
        let end = "    \"scraperId\": \"7\"\n}";
        assert_eq!(
            String::from_utf8(one.finish()).unwrap(),
            format!("{start}    \"image\": \"/systems/snes/games/12/media/image\",\n{end}")
        );
        let mut one = Games::new(false);
        one.add(&GAME, true, value);
        assert_eq!(
            String::from_utf8(one.finish()).unwrap(),
            format!("{start}    \"image\": \"/a.png\",\n{end}")
        );
        assert_eq!(Games::new(true).finish(), b"[]");
    }

    #[test]
    fn fields_of_a_client() {
        let mut fields = Vec::new();
        let text = br#"{"id":"1","scraperId":"2","name":"B","image":"/etc/passwd","favorite":true,"desc":""}"#;
        read(text, |id, text| fields.push((id, text.to_vec())));
        let expected = [
            (Id::Name, &b"B"[..]),
            (Id::Desc, b""),
            (Id::ScraperId, b"2"),
        ];
        assert_eq!(fields, expected.map(|(id, text)| (id, text.to_vec())));
        read(b"[1]", |_, _| panic!("not an object"));
        read(b"{", |_, _| panic!("not a JSON text"));
    }

    #[test]
    fn medias_of_a_client() {
        for (key, content_type, expected) in [
            ("image", "image/jpeg", Some(".jpg")),
            ("image", "image/svg+xml", None),
            ("image", "video/mp4", None),
            ("video", "video/webm", Some(".webm")),
            ("video", "video/quicktime", None),
            ("manual", "application/pdf", Some(".pdf")),
            ("map", "image/gif", Some(".gif")),
            ("desc", "image/png", None),
            ("image", "text/png", None),
            ("image", "image", None),
        ] {
            let extension = media(key.as_bytes(), content_type.as_bytes()).map(|media| media.1);
            assert_eq!(extension.as_deref(), expected.map(str::as_bytes), "{key}");
        }
    }

    #[test]
    fn capabilities() {
        let caps = String::from_utf8(caps(b"4.0.2")).unwrap();
        assert_eq!(
            caps,
            "{\n    \"Version\": \"4.0.2\",\n    \"SortName\": false,\n    \"GameSelectedOnLaunch\": true\n}"
        );
    }
    #[test]
    fn systems_are_described_as_json() {
        let system = System {
            name: b"nes",
            full_name: b"Nintendo Entertainment System",
            hardware_type: b"console",
            manufacturer: b"Nintendo",
            release_year: 1983,
            theme: b"nes",
            extensions: vec![b".nes", b".zip"],
            visible: true,
            group: b"",
            collection: false,
            game_system: true,
            group_system: false,
            total_games: 10,
            visible_games: 9,
            favorite_games: 2,
            played_games: 3,
            hidden_games: 1,
            most_played_game: b"Mario",
            logo: Some(b"/themes/nes.png"),
        };
        let one = String::from_utf8(system_json(&system, false)).unwrap();
        assert_eq!(
            one,
            "{\n    \"name\": \"nes\",\n    \"fullname\": \"Nintendo Entertainment System\",\n    \"hardwareType\": \"console\",\n    \"manufacturer\": \"Nintendo\",\n    \"releaseYear\": 1983,\n    \"theme\": \"nes\",\n    \"extensions\": [\n        \".nes\",\n        \".zip\"\n    ],\n    \"visible\": \"true\",\n    \"collection\": \"false\",\n    \"gamesystem\": \"true\",\n    \"groupsystem\": \"false\",\n    \"totalGames\": 10,\n    \"visibleGames\": 9,\n    \"favoriteGames\": 2,\n    \"playedGames\": 3,\n    \"hiddenGames\": 1,\n    \"mostPlayedGame\": \"Mario\",\n    \"logo\": \"/systems/nes/logo\"\n}"
        );
        let local = String::from_utf8(system_json(&system, true)).unwrap();
        assert!(local.contains("\"logo\": \"/themes/nes.png\""));
        let list = String::from_utf8(system_list_json(&[system], false)).unwrap();
        assert!(list.starts_with("[\n    {\n        \"name\": \"nes\""));
        assert!(list.ends_with("\n    }\n]"));
        assert!(system_list_json(&[], false) == b"[]");
    }
    struct TestTree(Vec<(Vec<u8>, bool, Vec<usize>)>);

    impl FileTree for TestTree {
        type Node = usize;

        fn children(&self, folder: usize) -> Vec<usize> {
            self.0[folder].2.clone()
        }

        fn is_folder(&self, node: usize) -> bool {
            self.0[node].1
        }

        fn path(&self, node: usize) -> Vec<u8> {
            self.0[node].0.clone()
        }
    }

    fn test_tree() -> TestTree {
        TestTree(vec![
            (b"/root".to_vec(), true, vec![1, 2, 3, 4]),
            (b"/root/folder".to_vec(), true, vec![5]),
            (b"/root/game".to_vec(), false, vec![]),
            (b"/root/folder2".to_vec(), true, vec![6]),
            (b"/root/missing".to_vec(), false, vec![]),
            (b"/root/folder/sub".to_vec(), false, vec![]),
            (b"/root/folder2/sub".to_vec(), false, vec![]),
        ])
    }

    #[test]
    fn folder_systems() {
        for collection in [false, true] {
            for group_system in [false, true] {
                for game_system in [false, true] {
                    for has_root in [false, true] {
                        let expected = !collection && !group_system && game_system && has_root;
                        assert_eq!(
                            is_folder_system(collection, group_system, game_system, has_root),
                            expected
                        );
                    }
                }
            }
        }
    }

    #[test]
    fn ids_and_tree_walks() {
        assert_eq!(game_id(b""), b"d41d8cd98f00b204e9800998ecf8427e");
        assert_eq!(game_id(b"/roms/a.nes"), b"6a95a717ccd5837fe28186c9aab5ac25");
        let tree = test_tree();
        assert_eq!(list_files(&tree, 0), [2, 4, 6, 5]);
        assert_eq!(
            find_file_by_id(&tree, 0, &game_id(b"/root/folder/sub")),
            Some(5)
        );
        assert_eq!(
            find_file_by_id(&tree, 0, &game_id(b"/root/folder2/sub")),
            Some(6)
        );
        assert_eq!(
            find_file_by_id(&tree, 0, &game_id(b"/root/missing")),
            Some(4)
        );
        assert_eq!(find_file_by_id(&tree, 0, &game_id(b"/root/folder")), None);
        assert_eq!(find_file_by_id(&tree, 0, &game_id(b"/root/unknown")), None);
        assert_eq!(
            find_file_by_id(&tree, 0, &game_id(b"/root/folder/sub").to_ascii_uppercase()),
            None
        );
        assert_eq!(list_files(&tree, 2), Vec::<usize>::new());
    }

    struct SearchSystem {
        collection: bool,
        game_system: bool,
        games: Vec<(Vec<u8>, Vec<u8>)>,
    }

    struct Search {
        systems: Vec<SearchSystem>,
    }

    impl SearchHost for Search {
        type System = usize;
        type Game = (usize, usize);

        fn systems(&self) -> Vec<usize> {
            (0..self.systems.len()).collect()
        }

        fn is_collection(&self, system: usize) -> bool {
            self.systems[system].collection
        }

        fn is_game_system(&self, system: usize) -> bool {
            self.systems[system].game_system
        }

        fn games(&self, system: usize) -> Vec<(usize, usize)> {
            (0..self.systems[system].games.len())
                .map(|game| (system, game))
                .collect()
        }

        fn full_path(&self, game: (usize, usize)) -> Vec<u8> {
            self.systems[game.0].games[game.1].0.clone()
        }

        fn path(&self, game: (usize, usize)) -> Vec<u8> {
            self.systems[game.0].games[game.1].1.clone()
        }
    }

    #[test]
    fn finding_a_game_by_path() {
        let system = |collection, game_system, games: Vec<(&[u8], &[u8])>| SearchSystem {
            collection,
            game_system,
            games: games
                .into_iter()
                .map(|(full, path)| (full.to_vec(), path.to_vec()))
                .collect(),
        };
        let search = Search {
            systems: vec![
                system(true, true, vec![(b"/a", b"/a")]),
                system(false, false, vec![(b"/b", b"/b")]),
                system(false, true, vec![(b"/full/c", b"/d")]),
                system(false, true, vec![(b"/e", b"/e")]),
            ],
        };
        assert_eq!(find_game_by_path(&search, b"/a"), None);
        assert_eq!(find_game_by_path(&search, b"/b"), None);
        assert_eq!(find_game_by_path(&search, b"/full/c"), Some((2, 0)));
        assert_eq!(find_game_by_path(&search, b"/d"), Some((2, 0)));
        assert_eq!(find_game_by_path(&search, b"/e"), Some((3, 0)));
        assert_eq!(find_game_by_path(&search, b"/none"), None);
    }

    struct Collections {
        systems: Vec<(bool, Vec<&'static [u8]>)>,
    }

    impl CollectionsHost for Collections {
        type System = usize;

        fn system_count(&self) -> usize {
            self.systems.len()
        }

        fn system_at(&self, place: usize) -> usize {
            place
        }

        fn is_collection(&self, system: usize) -> bool {
            self.systems[system].0
        }

        fn has_path(&self, system: usize, path: &[u8]) -> bool {
            self.systems[system].1.contains(&path)
        }
    }

    #[test]
    fn collections_holding_a_path() {
        let collections = Collections {
            systems: vec![
                (false, vec![b"/a"]),
                (true, vec![b"/a", b"/b"]),
                (true, vec![]),
                (true, vec![b"/b"]),
                (true, vec![b"/a"]),
            ],
        };
        assert_eq!(collections_with_path(&collections, b"/a"), [1, 4]);
        assert_eq!(collections_with_path(&collections, b"/b"), [1, 3]);
        assert_eq!(
            collections_with_path(&collections, b"/c"),
            Vec::<usize>::new()
        );
    }

    #[test]
    fn replies_of_the_api() {
        assert_eq!(
            running_game_reply(b""),
            (201, &br#"{"msg":"NO GAME RUNNING"}"#[..])
        );
        assert_eq!(running_game_reply(b"{}"), (200, &b"{}"[..]));
        assert_eq!(idle_reply(true), (200, &b"[ true ]"[..]));
        assert_eq!(idle_reply(false), (201, &b"[ false ]"[..]));
    }
}
