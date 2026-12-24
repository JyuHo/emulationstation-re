//! A game of the server as ES keeps it: the file to download, what the lists show, and where its medias are.

use crate::case;
use crate::json_view::View;
use crate::path;
use crate::romm::{lower_extension, media_extension, release_date, resource, resource_key};
use crate::romm_files::{self, is_safe, Title};
use crate::romm_medias::{self, Media, Slot};
use crate::romm_packages;
use crate::text::until_zero;

/// The categories of the files that come with a game without being a version of it
const NOT_PLAYABLE: [&[u8]; 8] = [
    b"manual",
    b"walkthrough",
    b"soundtrack",
    b"screenshot",
    b"cheat",
    b"patch",
    b"update",
    b"dlc",
];

/// A file of a game that has several ones
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Part {
    pub id: i32,
    /// In the folder of the game
    pub path: Vec<u8>,
    pub size: i64,
}

/// `CatalogRecord` in C++, which says more about the kinds
#[derive(Debug, Default, PartialEq)]
pub struct Record {
    pub game: i32,
    pub file: i32,
    pub size: i64,
    pub file_name: Vec<u8>,
    /// Empty for a game that is a single file
    pub kind: &'static str,
    pub folder_name: Vec<u8>,
    pub parts: Vec<Part>,
    /// The paths of a playlist, in order
    pub discs: Vec<Vec<u8>>,
    pub medias: [Slot; romm_medias::COUNT],
    /// At `RetroAchievements`, or 0
    pub achievements: i32,
    pub achievements_hash: Vec<u8>,
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    pub release_date: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    pub genre: Vec<u8>,
    pub players: Vec<u8>,
    pub rating: Vec<u8>,
}

/// Why ES does not show a game
#[derive(Debug, PartialEq, Eq)]
pub enum Hidden {
    /// It is not on the server, or has no file.
    Missing,
    /// It has several files that the system cannot load.
    Unsupported,
}

/// The system of ES for the game
pub struct System<'a> {
    pub name: &'a [u8],
    /// In lower case, with their point
    pub extensions: &'a [&'a [u8]],
    /// Whether ES can install the packages of the games, as on Batocera
    pub has_packages: bool,
}

/// The size of a file that the server has, from its path
pub type Stored<'a> = &'a dyn Fn(&[u8]) -> Option<i64>;

pub(crate) fn lower_field(value: View, name: &str) -> Vec<u8> {
    case::lower(value.field(name))
}

/// 0 for a number that is too large for an `i32`, as for what is not a number
pub(crate) fn id(value: View) -> i32 {
    let id = value.get("id").whole().unwrap_or_default();
    id.try_into().unwrap_or_default()
}

pub(crate) fn size(file: View) -> i64 {
    file.get("file_size_bytes").whole().unwrap_or_default()
}

/// The path in the folder of the game, if the file is there
pub(crate) fn inside<'a>(full: &'a [u8], folder: &[u8]) -> Option<&'a [u8]> {
    let path = full.strip_prefix(folder)?.strip_prefix(b"/")?;
    (!folder.is_empty()).then_some(path)
}

/// The texts of an array, with commas
fn join(list: View) -> Vec<u8> {
    let texts = list.items().filter(|item| item.is_text());
    texts.fold(Vec::new(), |mut all, item| {
        if !all.is_empty() {
            all.extend(b", ");
        }
        all.extend(until_zero(item.text()));
        all
    })
}

/// The first value of an array, if it is a text
fn first(list: View<'_>) -> &[u8] {
    let first = list.items().next();
    first.map_or(b"", |item| until_zero(item.text()))
}

fn is_playable(file: &View) -> bool {
    !NOT_PLAYABLE.contains(&&lower_field(*file, "category")[..])
}

/// Fills the record of a game that is a folder on the server, and gives its main file. Nothing if the system cannot
/// load it.
fn several<'a>(rom: View<'a>, system: &System, record: &mut Record) -> Option<View<'a>> {
    let name = path::file_name(rom.field("fs_name"));
    let folder = rom.field("full_path");
    if system.extensions.is_empty() || name.is_empty() || folder.is_empty() {
        return None;
    }
    let files: Vec<View> = rom.get("files").items().filter(is_playable).collect();
    let part = |file: &View| {
        let path = inside(file.field("full_path"), folder);
        let part = Part {
            id: id(*file),
            path: path.unwrap_or(file.field("file_name")).to_vec(),
            size: size(*file),
        };
        (part.id > 0 && is_safe(&part.path)).then_some(part)
    };
    let mut parts = files.iter().map(part).collect::<Option<Vec<Part>>>()?;
    let paths: Vec<&[u8]> = parts.iter().map(|part| &part.path[..]).collect();

    let main = match romm_files::game(system.name, name, system.extensions, &paths)? {
        romm_files::Game::Playlist(discs) => {
            record.kind = "m3u";
            record.folder_name = name.to_vec();
            record.file_name = [name, b".m3u"].concat();
            record.discs = discs.iter().map(|disc| paths[*disc].to_vec()).collect();
            0
        }
        romm_files::Game::Folder(extension) => {
            record.kind = "folder";
            record.file_name = [name, extension].concat();
            record.folder_name.clone_from(&record.file_name);
            0
        }
        // its updates and its add-ons stay on the server
        romm_files::Game::File(file) => {
            parts.clear();
            file
        }
        romm_files::Game::Sheet(file) => {
            record.kind = "sheet";
            record.file_name = path::file_name(paths[file]).to_vec();
            // where it is downloaded first
            record.folder_name = path::stem(&record.file_name).to_vec();
            file
        }
    };
    record.parts = parts;
    Some(files[main])
}

/// Fills what says which files to download, and gives the main one.
fn choose<'a>(
    rom: View<'a>,
    system: &System,
    record: &mut Record,
) -> Result<Option<View<'a>>, Hidden> {
    if system.has_packages && system.name == b"ps3" {
        if let Some(main) = romm_packages::playstation(rom, system.extensions, record) {
            return Ok(Some(main));
        }
    }
    if rom.get("has_multiple_files").is_true() {
        let main = several(rom, system, record);
        return main.map(Some).ok_or(Hidden::Unsupported);
    }
    let files = || rom.get("files").items();
    Ok(files().find(is_playable).or_else(|| files().next()))
}

/// The files that the player added to the game on the server come before the ones that the server found.
fn add_documents(rom: View, record: &mut Record) {
    for file in rom.get("files").items() {
        let name = file.field("file_name");
        let number = file.get("id").whole().unwrap_or_default();
        let media = match &lower_field(file, "category")[..] {
            b"manual" => Media::Manual,
            b"walkthrough" => Media::Walkthrough,
            _ => continue,
        };
        let slot = &mut record.medias[media as usize];
        if !is_pdf(name) || number <= 0 || !slot.url.is_empty() {
            continue;
        }
        let game = record.game;
        slot.url = format!("/api/roms/{game}/content/").into_bytes();
        romm_medias::encode(name, &mut slot.url);
        slot.url.extend(format!("?file_ids={number}").bytes());
        slot.file = format!("{game}.pdf").into_bytes();
    }
}

fn is_pdf(name: &[u8]) -> bool {
    let end = name.iter().position(|byte| *byte == b'?');
    lower_extension(&name[..end.unwrap_or(name.len())]) == b".pdf"
}

fn add_medias(rom: View, stored: Option<Stored>, record: &mut Record) {
    let game = record.game;
    // the first address that is right for a media stays
    let mut set = |media: Media, url: &[u8]| {
        let slot = &mut record.medias[media as usize];
        if !slot.url.is_empty() || resource(url).is_none() {
            return;
        }
        let size = stored.map(|size| size(resource_key(url)));
        if size == Some(None) {
            return; // the server has lost it
        }
        let default = if media == Media::Video {
            ".mp4"
        } else {
            ".png"
        };
        let extension = media_extension(url).unwrap_or(default.into());
        slot.url = url.to_vec();
        slot.file = [game.to_string().as_bytes(), &extension].concat();
        slot.size = size.flatten().unwrap_or_default();
    };
    let screen_scraper = rom.get("ss_metadata");
    let gamelist = rom.get("gamelist_metadata");

    let manual = rom.field("path_manual");
    if is_pdf(manual) {
        set(Media::Manual, manual);
    }
    set(Media::Cover, rom.field("path_cover_small"));
    set(Media::Bezel, screen_scraper.field("bezel_path"));
    for (media, field) in romm_medias::FIELDS {
        set(*media, screen_scraper.field(field));
        set(*media, gamelist.field(field));
    }
    set(Media::Video, rom.field("path_video"));
    set(Media::Video, screen_scraper.field("video_normalized_path"));

    // these ones are only for the picture that the lists show
    let screenshot = first(rom.get("merged_screenshots"));
    set(Media::CoverLarge, rom.field("path_cover_large"));
    set(Media::Screenshot, screenshot);

    // what replaces the cover of a game that has none
    set(Media::Cover, rom.field("path_cover_large"));
    set(Media::Cover, screenshot);
    for field in [
        "title_screen_path",
        "miximage_path",
        "miximage_v2_path",
        "box2d_path",
    ] {
        set(Media::Cover, screen_scraper.field(field));
        set(Media::Cover, gamelist.field(field));
    }
}

fn add_texts(rom: View, record: &mut Record) {
    record.name = rom.field("name").to_vec();
    if record.name.is_empty() {
        record.name = rom.field("fs_name_no_ext").to_vec();
    }
    record.description = rom.field("summary").to_vec();

    let metadata = rom.get("metadatum");
    record.genre = join(metadata.get("genres"));
    record.publisher = join(metadata.get("publishers"));
    record.developer = join(metadata.get("developers"));
    if record.developer.is_empty() {
        record.developer = first(metadata.get("companies")).to_vec();
    }
    record.players = metadata.field("player_count").to_vec();
    let date = metadata.get("first_release_date").whole();
    record.release_date = date.and_then(release_date).unwrap_or_default().into();

    // up to 100 on the server, and up to 1 in ES
    let rating = metadata.get("average_rating").number();
    if let Some(rating) = rating.filter(|rating| *rating > 0.0) {
        record.rating = format!("{:.2}", (rating / 100.0).min(1.0)).into_bytes();
    }
}

/// `stored` is there if the server says which files it has: the other ones are left out.
pub fn read(rom: View, system: &System, stored: Option<Stored>) -> Result<Record, Hidden> {
    let mut record = Record {
        game: id(rom),
        ..Record::default()
    };
    let is_there = !rom.get("missing_from_fs").is_true() && !rom.get("has_file_on_disk").is_false();
    if record.game <= 0 || !is_there {
        return Err(Hidden::Missing);
    }
    let main = choose(rom, system, &mut record)?.ok_or(Hidden::Missing)?;
    record.file = id(main);
    if record.kind.is_empty() {
        record.file_name = path::file_name(main.field("file_name")).to_vec();
        let size = main.get("file_size_bytes").whole();
        let size = size.or_else(|| rom.get("fs_size_bytes").whole());
        record.size = size.unwrap_or_default();
    } else {
        let has_image = record.kind == romm_packages::WITH_IMAGE;
        let image = if has_image { size(main) } else { 0 };
        let parts = record.parts.iter().map(|part| part.size);
        record.size = parts.fold(image, i64::saturating_add);
    }
    if record.file <= 0 || record.file_name.is_empty() {
        return Err(Hidden::Missing);
    }
    if system.has_packages && system.name == b"switch" && record.kind.is_empty() {
        romm_packages::switch(rom, &mut record);
    }

    // the hash of the file is better than the one of the game
    let hash = [main, rom].map(|value| value.field("ra_hash"));
    let mut hash = hash[usize::from(hash[0].is_empty())].to_vec();
    let length = case::make_upper(&mut hash);
    hash.truncate(length);
    record.achievements_hash = hash;
    let achievements = rom.get("ra_id").whole().unwrap_or_default();
    record.achievements = achievements.max(0).try_into().unwrap_or_default();

    add_texts(rom, &mut record);
    add_documents(rom, &mut record);
    add_medias(rom, stored, &mut record);
    Ok(record)
}

/// What a file of the Switch adds to a game: the folder where it goes
pub(crate) fn addon_folder(category: &[u8], name: &[u8]) -> Option<&'static [u8]> {
    match (category, romm_files::title(name)) {
        (b"update", _) => Some(b"update"),
        (b"dlc", _) => Some(b"dlc"),
        (_, Some(Title::Update)) => Some(b"update"),
        (_, Some(Title::Addon)) => Some(b"dlc"),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::Json;

    fn record(text: &str, name: &str, stored: Option<Stored>) -> Result<Record, Hidden> {
        let json = Json::parse(text.as_bytes()).unwrap();
        let system = System {
            name: name.as_bytes(),
            extensions: if name == "psx" {
                &[b".cue", b".m3u"]
            } else {
                &[b".iso", b".nsp"]
            },
            has_packages: true,
        };
        read(View::root(&json), &system, stored)
    }

    #[test]
    fn single_file() {
        let text = r#"{"id":7,"ra_id":12,"ra_hash":"ab","name":"","fs_name_no_ext":"Game","path_cover_small":"a/c.JPG?ts=1",
            "ss_metadata":{"marquee_path":"a/m.png"},"metadatum":{"genres":["RPG",null,"Race"],"average_rating":87.456},
            "files":[{"id":1,"category":"Manual","file_name":"The book.pdf"},{"id":2,"file_name":"Game.sfc","file_size_bytes":30}]}"#;
        let game = record(text, "snes", None).unwrap();
        assert_eq!(
            (game.file, game.size, &game.file_name[..]),
            (2, 30, &b"Game.sfc"[..])
        );
        assert_eq!(
            (&game.name[..], &game.genre[..]),
            (&b"Game"[..], &b"RPG, Race"[..])
        );
        assert_eq!(
            (&game.rating[..], &game.achievements_hash[..]),
            (&b"0.87"[..], &b"AB"[..])
        );
        let manual = &game.medias[Media::Manual as usize];
        assert_eq!(manual.url, b"/api/roms/7/content/The%20book.pdf?file_ids=1");
        assert_eq!(game.medias[Media::Cover as usize].file, b"7.jpg");

        let game = record(text, "snes", Some(&|key| (key == b"a/m.png").then_some(5))).unwrap();
        assert_eq!(game.medias[Media::Cover as usize], Slot::default());
        assert_eq!(game.medias[Media::Marquee as usize].size, 5);
    }

    #[test]
    fn several_files() {
        let files = |names: [&str; 2]| {
            let [first, second] = names;
            format!(
                r#"{{"id":7,"has_multiple_files":true,"fs_name":"Game","full_path":"x/Game","files":[
                {{"id":1,"file_name":"{first}","file_size_bytes":10}},{{"id":2,"file_name":"{second}","file_size_bytes":20}}]}}"#
            )
        };
        let game = record(&files(["G (Disc 2).cue", "G (Disc 1).cue"]), "psx", None).unwrap();
        assert_eq!((game.kind, game.size, game.parts.len()), ("m3u", 30, 2));
        assert_eq!(game.discs, [b"G (Disc 1).cue", b"G (Disc 2).cue"]);
        let wrong = record(&files(["a.txt", "b.txt"]), "psx", None);
        assert_eq!(wrong, Err(Hidden::Unsupported));
        let wrong = record(&files(["../a.cue", "b.cue"]), "psx", None);
        assert_eq!(wrong, Err(Hidden::Unsupported));

        let game = record(&files(["G.pkg", "G (DLC).pkg"]), "ps3", None).unwrap();
        assert_eq!(
            (game.kind, game.file, &game.file_name[..]),
            ("psn", 1, &b"Game.psn"[..])
        );
        let game = record(&files(["G.iso", "G.rap"]), "ps3", None).unwrap();
        assert_eq!((game.kind, game.file, game.size), ("ps3addons", 1, 30));

        let names = ["G [0100FF500E34A000].nsp", "G [0100FF500E34A800].nsp"];
        let game = record(&files(names), "switch", None).unwrap();
        assert_eq!((game.kind, game.file, game.size), ("switchaddons", 1, 30));
        assert_eq!(game.parts[0].path, b"update/G [0100FF500E34A800].nsp");
    }

    #[test]
    fn hidden() {
        for text in [
            "{}",
            r#"{"id":7,"files":[]}"#,
            r#"{"id":7,"files":[{"id":0,"file_name":"a"}]}"#,
            r#"{"id":7,"missing_from_fs":true,"files":[{"id":1,"file_name":"a"}]}"#,
            r#"{"id":7,"has_file_on_disk":false,"files":[{"id":1,"file_name":"a"}]}"#,
        ] {
            assert_eq!(record(text, "snes", None), Err(Hidden::Missing));
        }
    }
}
