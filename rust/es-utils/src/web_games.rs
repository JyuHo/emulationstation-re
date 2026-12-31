//! What the web API tells and receives about the games: their description in JSON, the fields and the medias that a
//! client sends back.

use crate::json::{Json, Value};
use crate::json_view::View;
use crate::json_write::Writer;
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
}
