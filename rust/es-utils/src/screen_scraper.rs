//! The answers of `ScreenScraper`.

use crate::case;
use crate::genre::Genres;
use crate::metadata::{without_spaces, Id};
use crate::numbers::{self, integer};
use crate::platforms::ARCADE_SYSTEMS;
use crate::scraper_result::{DateHost, Field};
use crate::text::{extract, replace, split, trim};
use crate::uri::Uri;
use crate::xml::{Document, Node};
use std::collections::BTreeSet;

/// The address of the API of ScreenScraper.
pub const API_BASE: &str = "https://api.screenscraper.fr/api2";

fn url_encode(value: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    crate::http::encode(value, |piece| out.extend_from_slice(piece));
    out
}

fn account_url(user: &[u8], password: &[u8]) -> Vec<u8> {
    if user.is_empty() || password.is_empty() {
        return Vec::new();
    }
    let mut out = b"&ssid=".to_vec();
    out.extend(url_encode(user));
    out.extend(b"&sspassword=");
    out.extend(url_encode(password));
    out
}

/// The request that searches a game, or that looks for a game by its name.
pub fn game_search_url(
    dev_login: &[u8],
    soft_name: &[u8],
    game_name: &[u8],
    is_search: bool,
    user: &[u8],
    password: &[u8],
) -> Vec<u8> {
    let mut url = API_BASE.as_bytes().to_vec();
    url.extend(if is_search {
        b"/jeuRecherche.php?".as_slice()
    } else {
        b"/jeuInfos.php?".as_slice()
    });
    url.extend(dev_login);
    url.extend(b"&softname=");
    url.extend(url_encode(soft_name));
    url.extend(b"&output=xml");
    url.extend(if is_search {
        b"&recherche=".as_slice()
    } else {
        b"&romnom=".as_slice()
    });
    url.extend(url_encode(game_name));
    url.extend(account_url(user, password));
    url
}

/// The request for the quotas of the account.
pub fn user_info_url(dev_login: &[u8], soft_name: &[u8], user: &[u8], password: &[u8]) -> Vec<u8> {
    let mut url = API_BASE.as_bytes().to_vec();
    url.extend(b"/ssuserInfos.php?");
    url.extend(dev_login);
    url.extend(b"&softname=");
    url.extend(url_encode(soft_name));
    url.extend(b"&output=xml");
    url.extend(account_url(user, password));
    url
}

/// The search request for a file: its display name when it is a folder, else its file name.
pub fn file_search_url(
    dev_login: &[u8],
    soft_name: &[u8],
    display_name: &[u8],
    file_name: &[u8],
    is_directory: bool,
    user: &[u8],
    password: &[u8],
) -> Vec<u8> {
    let name = if is_directory {
        display_name
    } else {
        file_name
    };
    let mut url = game_search_url(dev_login, soft_name, name, false, user, password);
    url.extend(b"&romtype=rom");
    url
}

/// The search request for the name that the player typed: underscores and dashes become spaces.
pub fn override_search_url(
    dev_login: &[u8],
    soft_name: &[u8],
    name_override: &[u8],
    user: &[u8],
    password: &[u8],
) -> Vec<u8> {
    let name = search_name(name_override);
    game_search_url(dev_login, soft_name, &name, true, user, password)
}

/// The named typed for a manual search: underscores and dashes become spaces.
pub fn search_name(name: &[u8]) -> Vec<u8> {
    let mut first = Vec::with_capacity(name.len());
    replace(name, b"_", b" ", |piece| first.extend_from_slice(piece));
    let mut second = Vec::with_capacity(first.len());
    replace(&first, b"-", b" ", |piece| second.extend_from_slice(piece));
    second
}

/// Whether the MD5 stored with the game is used instead of hashing the file.
pub fn uses_stored_md5(length: u64) -> bool {
    length > 1024 * 1024
}

/// Whether the file is small enough to be hashed.
pub fn hashes_file(length: u64) -> bool {
    length > 0 && length <= 131072 * 1024
}

/// The md5 and crc parameters of a search. Empty when there is no MD5.
pub fn hash_query(md5: &[u8], crc: &[u8]) -> Vec<u8> {
    if md5.is_empty() {
        return Vec::new();
    }
    let mut out = b"&md5=".to_vec();
    out.extend(crate::case::upper(md5));
    if !crc.is_empty() {
        out.extend(b"&crc=");
        out.extend(crate::case::upper(crc));
    }
    out
}

/// The size of the file, in bytes.
pub fn romtaille_suffix(length: u64) -> Vec<u8> {
    format!("&romtaille={length}").into_bytes()
}

/// The number of a platform at ScreenScraper.
pub fn platform_suffix(platform_id: u16) -> Vec<u8> {
    let mut out = b"&systemeid=".to_vec();
    out.extend(url_encode(platform_id.to_string().as_bytes()));
    out
}

/// What the search of a file needs from the disk and the hash of the game.
pub trait HashHost {
    fn file_size(&mut self, path: &[u8]) -> u64;
    fn has_content_files(&mut self) -> bool;
    /// The first content file of a `.m3u`, if there is one.
    fn first_content_file(&mut self) -> Option<Vec<u8>>;
    fn extract_archives(&mut self) -> bool;
    fn hash_file(&mut self, path: &[u8], extract_archives: bool) -> Vec<u8>;
}

/// Adds the hash and the size of a file to its search address. Gives the new address and the MD5 that
/// was computed, if one was.
pub fn file_query(
    base_path: &[u8],
    full_path: &[u8],
    md5: &[u8],
    crc: &[u8],
    host: &mut impl HashHost,
) -> (Vec<u8>, Option<Vec<u8>>) {
    let mut path = base_path.to_vec();
    let mut file = full_path.to_vec();
    let mut length = host.file_size(&file);
    let mut new_md5 = None;
    if uses_stored_md5(length) && !md5.is_empty() {
        path.extend(hash_query(md5, crc));
    } else {
        if host.has_content_files() && case::lower(crate::path::extension(&file, true)) == b".m3u" {
            if let Some(content) = host.first_content_file() {
                file = content;
                length = host.file_size(&file);
            }
        }
        if hashes_file(length) {
            let extract_archives = host.extract_archives();
            let computed = host.hash_file(&file, extract_archives);
            if !computed.is_empty() {
                path.extend(hash_query(&computed, crc));
                new_md5 = Some(computed);
            }
        }
    }
    path.extend(romtaille_suffix(length));
    (path, new_md5)
}

/// The requests of a search according to the platform numbers of the system. A platform without a
/// number is reported in `warnings`, by its place in `numbers`, and gives a request without a platform.
/// The known platforms are sorted and kept once; each request adds its platform to the ones before.
#[derive(Debug, PartialEq, Eq)]
pub struct PlatformRequests {
    pub warnings: Vec<usize>,
    pub urls: Vec<Vec<u8>>,
}

pub fn platform_requests(base_path: &[u8], numbers: &[&[u8]]) -> PlatformRequests {
    let mut platform_ids = Vec::new();
    let mut urls = Vec::new();
    let mut warnings = Vec::new();
    for (index, number) in numbers.iter().enumerate() {
        if !number.is_empty() {
            platform_ids.push(numbers::to_integer(number) as u16);
        } else {
            warnings.push(index);
            urls.push(base_path.to_vec());
        }
    }
    platform_ids.sort_unstable();
    platform_ids.dedup();
    let mut path = base_path.to_vec();
    for id in platform_ids {
        path.extend(platform_suffix(id));
        urls.push(path.clone());
    }
    PlatformRequests { warnings, urls }
}

/// The number of requests that the player can make at the same time: at least one.
pub fn usable_threads(xml: &[u8]) -> i32 {
    let threads = thread_count(xml);
    if threads > 0 {
        threads
    } else {
        1
    }
}

/// The message of an error of an account request: `<br>` becomes a new line, without blanks around it.
pub fn thread_error(message: &[u8]) -> Vec<u8> {
    let mut replaced = Vec::with_capacity(message.len());
    replace(message, b"<br>", b"\r\n", |piece| {
        replaced.extend_from_slice(piece)
    });
    trim(&replaced).to_vec()
}

/// The genre of the games that are not for children, in `genres.xml`
const ADULT: i32 = 413;

/// The languages whose games are the ones of Europe
const EUROPEAN: [&[u8]; 14] = [
    b"fr", b"es", b"ca", b"el", b"hu", b"it", b"sv", b"uk", b"gr", b"no", b"sw", b"nl", b"de",
    b"pl",
];

/// What the player wants, and what the name of the file says
#[derive(Default)]
pub struct Search<'a> {
    /// Separated by `,`
    pub file_languages: &'a [u8],
    pub file_region: &'a [u8],
    /// The language of ES: `fr_FR`
    pub locale: &'a [u8],
    /// The region that the player chose for the medias, or nothing
    pub region: &'a [u8],
    /// The medias to find, with their names in the settings
    pub sources: Vec<&'a [u8]>,
    /// Asks for smaller pictures
    pub is_fast: bool,
    pub genres: Option<&'a Genres>,
}

/// The picture settings of the scraper.
pub struct MediaSettings<'a> {
    pub image_source: &'a [u8],
    pub thumb_source: &'a [u8],
    pub logo_source: &'a [u8],
    pub scrape_videos: bool,
    pub scrape_fanart: bool,
    pub scrape_box_back: bool,
    pub scrape_manual: bool,
    pub scrape_map: bool,
    pub scrape_title_shot: bool,
    pub scrape_bezel: bool,
}

/// A media to find, with its name in the settings.
pub struct WantedMedia<'a> {
    pub id: crate::metadata::Id,
    pub source: &'a [u8],
}

/// The rating of a game: `-1` when ratings are off or the game has no note, else the note on 20.
pub fn rating(scrape_ratings: bool, has_note: bool, note: i32) -> Vec<u8> {
    if !scrape_ratings || !has_note {
        return b"-1".to_vec();
    }
    format!("{}", note as f32 / 20.0).into_bytes()
}

/// The medias that the settings ask for, in the order the old code added them.
pub fn wanted_medias<'a>(settings: &MediaSettings<'a>) -> Vec<WantedMedia<'a>> {
    use crate::metadata::Id;
    let mut medias = vec![WantedMedia {
        id: Id::Image,
        source: settings.image_source,
    }];
    if !settings.thumb_source.is_empty() && settings.thumb_source != settings.image_source {
        medias.push(WantedMedia {
            id: Id::Thumbnail,
            source: settings.thumb_source,
        });
    }
    if !settings.logo_source.is_empty() {
        medias.push(WantedMedia {
            id: Id::Marquee,
            source: settings.logo_source,
        });
    }
    let choices: [(bool, Id, &'static [u8]); 7] = [
        (settings.scrape_videos, Id::Video, b"video"),
        (settings.scrape_fanart, Id::FanArt, b"fanart"),
        (settings.scrape_box_back, Id::BoxBack, b"box-2D-back"),
        (settings.scrape_manual, Id::Manual, b"manuel"),
        (settings.scrape_map, Id::Map, b"maps"),
        (settings.scrape_title_shot, Id::TitleShot, b"sstitle"),
        (settings.scrape_bezel, Id::Bezel, b"bezel-16-9"),
    ];
    for (enabled, id, source) in choices {
        if enabled {
            medias.push(WantedMedia { id, source });
        }
    }
    medias
}

/// The fields and medias of a game of ScreenScraper, and the keys of its pad.
pub struct ResultData {
    pub fields: Vec<Field>,
    pub medias: Vec<(Id, Vec<u8>, Vec<u8>)>,
    pub p2k: Vec<u8>,
}

pub fn result(
    game: &Game,
    wanted: &[WantedMedia],
    scrape_ratings: bool,
    scrape_pad_to_key: bool,
    arcade_full_name: &[u8],
    genres: Option<&Genres>,
    host: &(impl DateHost + ?Sized),
) -> ResultData {
    let name = match arcade_full_name.iter().position(|byte| *byte == b'(') {
        Some(position) if !game.name.contains(&b'(') => {
            [&game.name[..], b" ", &arcade_full_name[position..]].concat()
        }
        _ => game.name.clone(),
    };
    let mut fields: Vec<Field> = vec![
        (Id::ScraperId, game.id.clone()),
        (Id::Name, name),
        (Id::Players, game.players.clone()),
        (
            Id::Rating,
            rating(scrape_ratings, game.note.is_some(), game.note.unwrap_or(0)),
        ),
    ];
    for (id, value) in [
        (Id::Desc, &game.description),
        (Id::Family, &game.family),
        (Id::Developer, &game.developer),
        (Id::Publisher, &game.publisher),
    ] {
        if !value.is_empty() {
            fields.push((id, value.clone()));
        }
    }
    if !game.genre.is_empty() {
        fields.push((Id::Genre, game.genre.clone()));
    }
    if !game.genre_ids.is_empty() {
        fields.push((Id::GenreIds, game.genre_ids.as_bytes().to_vec()));
    } else if !game.genre.is_empty() {
        if let Some(genres) = genres {
            let ids = genres.find_all(without_spaces(&game.genre));
            if !ids.is_empty() {
                let value = ids
                    .iter()
                    .map(i32::to_string)
                    .collect::<Vec<_>>()
                    .join(",")
                    .into_bytes();
                fields.push((Id::GenreIds, value));
            }
        }
    }
    if game.is_for_adults {
        fields.push((Id::KidGame, b"false".to_vec()));
    }
    if !game.release_date.is_empty() {
        let format = if game.release_date.len() > 4 {
            b"%Y-%m-%d".as_slice()
        } else {
            b"%Y".as_slice()
        };
        let (date, _valid) = host.date(&game.release_date, format);
        fields.push((Id::ReleaseDate, date));
    }
    if let Some(system) = game.system {
        let mut short_name: Option<&str> = None;
        for (number, short, _) in ARCADE_SYSTEMS {
            if i32::from(*number) == system {
                short_name = Some(short);
            }
        }
        if let Some(short) = short_name {
            fields.push((Id::ArcadeSystemName, short.as_bytes().to_vec()));
        }
    }
    let p2k = if scrape_pad_to_key {
        game.keys.clone()
    } else {
        Vec::new()
    };
    let mut medias = Vec::new();
    for media in &game.medias {
        if let Some(source) = wanted.get(media.source) {
            medias.push((source.id, media.url.clone(), media.extension.clone()));
        }
    }
    ResultData {
        fields,
        medias,
        p2k,
    }
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Media {
    /// Its place in `Search::sources`
    pub source: usize,
    pub url: Vec<u8>,
    /// With its dot, or empty
    pub extension: Vec<u8>,
}

#[derive(Debug, Default, PartialEq)]
pub struct Game {
    pub id: Vec<u8>,
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    pub genre: Vec<u8>,
    /// Separated by `,`. Empty if they are unknown
    pub genre_ids: String,
    pub is_for_adults: bool,
    pub family: Vec<u8>,
    /// `YYYY-MM-DD` or `YYYY`
    pub release_date: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    pub players: Vec<u8>,
    pub system: Option<i32>,
    /// Up to 20
    pub note: Option<i32>,
    /// The keys for the buttons of a pad, as a `.p2k` file
    pub keys: Vec<u8>,
    pub medias: Vec<Media>,
}

#[derive(Debug, PartialEq)]
pub enum Problem {
    /// The game is not known
    Unreadable(String),
    /// The same request will work later.
    TooManyRequests,
}

/// Where a game comes from, to choose its texts and its pictures
struct Origin {
    language: Vec<u8>,
    region: Vec<u8>,
    /// Of the file: a language or a region
    file: Vec<u8>,
}

impl Origin {
    fn new(search: &Search) -> Self {
        let mut region = search.file_region.to_vec();
        let mut language = search.locale.to_vec();
        if language.is_empty() {
            language = b"en".to_vec();
        }
        let divider = language.iter().position(|byte| *byte == b'_');
        if region.is_empty() {
            region = b"us".to_vec();
        }
        if let Some(divider) = divider {
            let country = case::lower(&language[divider + 1..]);
            language = case::lower(&language[..divider]);
            if search.file_region.is_empty() {
                let is_mexican = language == b"es" && country == b"mx";
                let is_european = EUROPEAN.contains(&&language[..]) && !is_mexican;
                region = if is_european { b"eu".to_vec() } else { country };
            }
        }

        let mut languages = Vec::new();
        split(search.file_languages, b',', true, |name| {
            languages.push(name.to_vec());
        });
        let file = match &languages[..] {
            _ if languages.contains(&language) => language.clone(),
            [only] => only.clone(),
            _ => region.clone(),
        };
        Origin {
            language,
            region,
            file,
        }
    }
}

fn attribute<'d>(node: Node<'d>, name: &str) -> &'d [u8] {
    node.attribute(name.as_bytes()).unwrap_or_default()
}

fn child_text<'d>(node: Node<'d>, name: &str) -> &'d [u8] {
    let child = node.element(name.as_bytes());
    child.map(Node::text).unwrap_or_default()
}

/// The children `name` of the child `parent`
fn list<'d>(node: Node<'d>, parent: &str, name: &'static str) -> Vec<Node<'d>> {
    let parent = node.element(parent.as_bytes()).into_iter();
    parent
        .flat_map(|parent| parent.elements(name.as_bytes()))
        .collect()
}

/// The first node with one of these values. The first values are better.
fn best<'d>(nodes: &[Node<'d>], name: &str, values: &[&[u8]]) -> Option<Node<'d>> {
    let find = |value: &&[u8]| {
        let mut nodes = nodes.iter();
        nodes.find(|node| attribute(**node, name) == *value)
    };
    values.iter().find_map(find).copied()
}

fn best_text(nodes: &[Node], name: &str, values: &[&[u8]]) -> Vec<u8> {
    best(nodes, name, values).map_or(Vec::new(), |node| node.text().to_vec())
}

fn replaced(text: &[u8], what: &str, with: &str) -> Vec<u8> {
    let mut result = Vec::with_capacity(text.len());
    replace(text, what.as_bytes(), with.as_bytes(), |piece| {
        result.extend(piece);
    });
    result
}

/// The marks of HTML that stay in the descriptions
fn decoded(text: &[u8]) -> Vec<u8> {
    let marks = [
        ("&amp;", "&"),
        ("&apos;", "'"),
        ("&lt;", "<"),
        ("&gt;", ">"),
        ("&quot;", "\""),
        ("&nbsp;", " "),
        ("&#39;", "'"),
    ];
    marks.iter().fold(text.to_vec(), |text, (mark, letter)| {
        replaced(&text, mark, letter)
    })
}

/// A genre has a main part and a detail.
fn genre(nodes: &[Node], language: &[u8]) -> Vec<u8> {
    let part = |is_main: &[u8]| {
        let named = |language: &[u8]| {
            let is_right = move |node: &&Node| {
                attribute(**node, "principale") == is_main
                    && attribute(**node, "langue") == language
            };
            nodes
                .iter()
                .filter(is_right)
                .map(|node| node.text())
                .collect::<Vec<_>>()
        };
        let own = named(language).pop().unwrap_or_default();
        let mut english = named(b"en").into_iter();
        match own {
            b"" if language != b"en" => english.find(|text| !text.is_empty()).unwrap_or_default(),
            _ => own,
        }
    };
    let slash = |text: &[u8]| text.iter().position(|byte| *byte == b'/');
    let (mut main, detail) = (part(b"1"), part(b"0"));
    if let Some(end) = slash(main) {
        main = trim(&main[..end]);
    }
    if main.is_empty() || slash(detail).is_some() {
        detail.to_vec()
    } else if detail.is_empty() {
        main.to_vec()
    } else {
        [main, b" / ", detail].concat()
    }
}

/// The genres that ES knows. One that contains another of the game is left out.
fn genre_ids(nodes: &[Node], genres: &Genres) -> BTreeSet<i32> {
    let mut ids = BTreeSet::new();
    let english = nodes
        .iter()
        .filter(|node| attribute(**node, "langue") == b"en");
    for id in english.filter_map(|node| genres.find(node.text())) {
        let parent = |id: i32| genres.get(id).map_or(0, |genre| genre.parent_id);
        ids.remove(&parent(id));
        if !ids.iter().any(|other| parent(*other) == id) {
            ids.insert(id);
        }
    }
    ids
}

/// The main family in the language of the player, else in English, else the first one
fn family(nodes: &[Node], language: &[u8]) -> Vec<u8> {
    let main = |language: &[u8]| {
        let mut nodes = nodes.iter();
        let node = nodes.find(|node| {
            attribute(**node, "principale") == b"1" && attribute(**node, "langue") == language
        });
        node.map(|node| node.text())
    };
    let first = nodes.first().map(|node| node.text());
    let mut names = [main(language), main(b"en"), first].into_iter().flatten();
    names
        .find(|name| !name.is_empty())
        .unwrap_or_default()
        .to_vec()
}

/// The names of a media of the settings in the answer. The first ones are better.
fn media_names<'a>(source: &'a [u8]) -> Vec<&'a [u8]> {
    let names: &[&'a [u8]] = match source {
        b"ss" => &[b"ss", b"sstitle"],
        b"sstitle" => &[b"sstitle", b"ss"],
        b"mixrbv1" | b"mixrbv" => &[b"mixrbv1", b"mixrbv2"],
        b"mixrbv2" => &[b"mixrbv2", b"mixrbv1"],
        b"box-2D" => &[b"box-2D", b"box-3D"],
        b"box-3D" => &[b"box-3D", b"box-2D"],
        b"wheel" => &[
            b"wheel",
            b"wheel-hd",
            b"wheel-steel",
            b"wheel-carbon",
            b"screenmarqueesmall",
            b"screenmarquee",
        ],
        b"wheel-hd" => &[
            b"wheel-hd",
            b"wheel",
            b"wheel-steel",
            b"wheel-carbon",
            b"screenmarqueesmall",
            b"screenmarquee",
        ],
        b"marquee" => &[
            b"screenmarqueesmall",
            b"screenmarquee",
            b"wheel",
            b"wheel-hd",
            b"wheel-steel",
            b"wheel-carbon",
        ],
        b"video" => &[b"video-normalized", b"video"],
        _ => return vec![source],
    };
    names.to_vec()
}

/// The address of a smaller picture, that comes faster. None for a manual or a map.
fn fast_url(url: &[u8]) -> Option<Vec<u8>> {
    let uri = Uri::new(url);
    let argument = |name: &str| {
        uri.argument(name.as_bytes())
            .filter(|value| !value.is_empty())
    };
    let (game, system) = (argument("jeuid")?, argument("systemeid")?);
    let media = argument("media")?;

    // "ss(us)" is a picture of the American game
    let mut places = Vec::new();
    extract(media, b"(", b")", true, |place| places.push(place.to_vec()));
    let place = places.first().map(Vec::as_slice).unwrap_or_default();
    let region = place
        .get(1..place.len().saturating_sub(1))
        .unwrap_or_default();
    let mut name = Vec::new();
    replace(media, place, b"", |piece| name.extend(piece));
    let media = name;
    let site: &[u8] = b"https://www.screenscraper.fr/";
    match &media[..] {
        b"video" | b"video-normalized" => {
            Some([site, b"medias/", system, b"/", game, b"/", &media, b".mp4"].concat())
        }
        b"manuel" | b"map" => None,
        _ => Some(
            [
                site,
                b"image.php?gameid=",
                game,
                b"&media=",
                &media,
                b"&hd=0&region=",
                region,
                b"&num=&version=&maxwidth=1920&maxheight=1080",
            ]
            .concat(),
        ),
    }
}

fn media_url(url: &[u8], is_fast: bool) -> Vec<u8> {
    let fast = is_fast.then(|| fast_url(url)).flatten();
    fast.unwrap_or_else(|| {
        let url = replaced(url, " ", "%20");
        replaced(
            &url,
            "#screenscraperserveur#",
            "https://www.screenscraper.fr/",
        )
    })
}

fn medias(nodes: &[Node], origin: &Origin, search: &Search) -> Vec<Media> {
    // the choice of the player is for the medias only
    let places = match search.region {
        b"" => [&origin.file[..], &origin.region],
        region => [region, &origin.file],
    };
    let others: [&[u8]; 7] = [b"wor", b"us", b"eu", b"jp", b"ss", b"cus", b""];
    let regions = [&places[..], &others].concat();
    let find = |name: &[u8]| {
        let is_right = |node: &Node| node.attribute(b"type") == Some(name);
        let nodes: Vec<_> = nodes.iter().copied().filter(is_right).collect();
        best(&nodes, "region", &regions)
    };
    let media = |(source, name): (usize, &&[u8])| {
        let node = media_names(name).into_iter().find_map(find)?;
        let format = node.attribute(b"format");
        Some(Media {
            source,
            url: media_url(node.text(), search.is_fast),
            extension: format.map_or(Vec::new(), |format| [b".", format].concat()),
        })
    };
    let sources = search.sources.iter().enumerate();
    sources.filter_map(media).collect()
}

fn to_integer(text: &[u8]) -> i32 {
    integer(text, i32::MIN.into(), i32::MAX.into()) as i32
}

fn read_game(node: Node, origin: &Origin, search: &Search) -> Game {
    let (language, region) = (&origin.language[..], &origin.region[..]);
    // the Japanese name is only for who reads it
    let file = if region == b"jp" && language != b"jp" {
        region
    } else {
        &origin.file
    };
    let regions: [&[u8]; 7] = [file, region, b"wor", b"us", b"ss", b"eu", b"jp"];
    let genres = list(node, "genres", "genre");
    let ids = search.genres.map(|known| genre_ids(&genres, known));
    let ids = ids.unwrap_or_default();
    let mut id_names: Vec<_> = ids.iter().map(i32::to_string).collect();
    id_names.sort();
    let system = node.element(b"systeme");
    let system = system.and_then(|system| system.attribute(b"id"));
    let company = |name| replaced(child_text(node, name), "&nbsp;", " ");
    let descriptions = list(node, "synopsis", "synopsis");
    Game {
        id: attribute(node, "id").to_vec(),
        name: best_text(&list(node, "noms", "nom"), "region", &regions),
        description: decoded(&best_text(
            &descriptions,
            "langue",
            &[language, b"en", b"wor"],
        )),
        genre: genre(&genres, language),
        genre_ids: id_names.join(","),
        is_for_adults: ids.contains(&ADULT),
        family: family(&list(node, "familles", "famille"), language),
        release_date: best_text(&list(node, "dates", "date"), "region", &regions[1..]),
        developer: company("developpeur"),
        publisher: company("editeur"),
        players: child_text(node, "joueurs").to_vec(),
        system: system.map(to_integer),
        note: node.element(b"note").map(|note| to_integer(note.text())),
        keys: child_text(node, "sp2kcfg").to_vec(),
        medias: medias(&list(node, "medias", "media"), origin, search),
    }
}

/// What an answer is: nothing, an HTML error page, or XML.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ResponseKind {
    Empty,
    Html,
    Content,
}

pub fn response_kind(response: &[u8]) -> ResponseKind {
    if response.is_empty() {
        ResponseKind::Empty
    } else if response.starts_with(b"<html") {
        ResponseKind::Html
    } else {
        ResponseKind::Content
    }
}

/// The games of an answer
pub fn games(xml: &[u8], search: &Search) -> Result<Vec<Game>, Problem> {
    let document = Document::parse(xml).map_err(|error| {
        let limit = b"maximum threads per minute reached";
        let mut parts = xml.windows(limit.len());
        if parts.any(|part| part.eq_ignore_ascii_case(limit)) {
            Problem::TooManyRequests
        } else {
            Problem::Unreadable(error.to_string())
        }
    })?;
    let origin = Origin::new(search);
    let Some(data) = document.root().element(b"Data") else {
        return Ok(Vec::new());
    };
    let games = data.element(b"jeux").unwrap_or(data);
    let games = games.elements(b"jeu");
    Ok(games.map(|game| read_game(game, &origin, search)).collect())
}

/// How many requests the player can make at the same time. 0 if it is not known
pub fn thread_count(xml: &[u8]) -> i32 {
    let Ok(document) = Document::parse(xml) else {
        return 0;
    };
    let user = document.root().element(b"Data");
    let user = user.and_then(|data| data.element(b"ssuser"));
    user.map_or(0, |user| to_integer(child_text(user, "maxthreads")))
}

#[cfg(test)]
mod tests {

    #[test]
    fn rating_is_the_note_on_twenty() {
        let expected = [
            "0", "0.05", "0.1", "0.15", "0.2", "0.25", "0.3", "0.35", "0.4", "0.45", "0.5", "0.55",
            "0.6", "0.65", "0.7", "0.75", "0.8", "0.85", "0.9", "0.95", "1",
        ];
        for (note, expected) in expected.iter().enumerate() {
            assert_eq!(
                rating(true, true, note as i32),
                expected.as_bytes(),
                "note {note}"
            );
        }
        assert_eq!(rating(true, false, 15), b"-1");
        assert_eq!(rating(false, true, 15), b"-1");
    }

    #[test]
    fn wanted_medias_follow_the_settings() {
        let all = MediaSettings {
            image_source: b"ss",
            thumb_source: b"box-2D",
            logo_source: b"wheel",
            scrape_videos: true,
            scrape_fanart: true,
            scrape_box_back: true,
            scrape_manual: true,
            scrape_map: true,
            scrape_title_shot: true,
            scrape_bezel: true,
        };
        let medias = wanted_medias(&all);
        let found: Vec<_> = medias
            .iter()
            .map(|media| (media.id, media.source))
            .collect();
        assert_eq!(
            found,
            [
                (crate::metadata::Id::Image, &b"ss"[..]),
                (crate::metadata::Id::Thumbnail, b"box-2D"),
                (crate::metadata::Id::Marquee, b"wheel"),
                (crate::metadata::Id::Video, b"video"),
                (crate::metadata::Id::FanArt, b"fanart"),
                (crate::metadata::Id::BoxBack, b"box-2D-back"),
                (crate::metadata::Id::Manual, b"manuel"),
                (crate::metadata::Id::Map, b"maps"),
                (crate::metadata::Id::TitleShot, b"sstitle"),
                (crate::metadata::Id::Bezel, b"bezel-16-9"),
            ]
        );
        let one = MediaSettings {
            image_source: b"ss",
            thumb_source: b"ss",
            logo_source: b"",
            scrape_videos: false,
            scrape_fanart: false,
            scrape_box_back: false,
            scrape_manual: false,
            scrape_map: false,
            scrape_title_shot: false,
            scrape_bezel: false,
        };
        assert_eq!(wanted_medias(&one).len(), 1);
    }
    use super::*;

    const XML: &[u8] = br##"<Data><ssuser><maxthreads>4</maxthreads></ssuser><jeux><jeu id="12">
        <noms><nom region="us">Game</nom><nom region="eu">Jeu</nom></noms>
        <synopsis><synopsis langue="en">A &amp;quot;game&amp;quot;</synopsis></synopsis>
        <genres><genre principale="1" langue="en">Action</genre><genre principale="0" langue="en">Race</genre>
            <genre principale="1" langue="fr">Action / Autre</genre></genres>
        <familles><famille principale="0" langue="en">First</famille></familles>
        <dates><date region="us">1990</date></dates><note>15</note><systeme id="75">Arcade</systeme>
        <medias><media type="box-3D" region="us" format="png">#screenscraperserveur#a b</media>
            <media type="video" region="eu">https://x/?jeuid=1&amp;systemeid=2&amp;media=video(eu)</media></medias>
        </jeu></jeux></Data>"##;

    #[test]
    fn game() {
        let search = Search {
            locale: b"fr_FR",
            sources: vec![b"box-2D", b"video", b"wheel"],
            is_fast: true,
            ..Search::default()
        };
        let games = games(XML, &search).unwrap();
        let game = &games[0];
        assert_eq!((&game.id[..], &game.name[..]), (&b"12"[..], &b"Jeu"[..]));
        assert_eq!(game.description, b"A \"game\"");
        assert_eq!(game.genre, b"Action / Race");
        assert_eq!(game.family, b"First");
        assert_eq!(game.release_date, b"1990");
        assert_eq!((game.note, game.system), (Some(15), Some(75)));
        assert_eq!(game.medias.len(), 2);
        assert_eq!(game.medias[0].url, b"https://www.screenscraper.fr/a%20b");
        assert_eq!(game.medias[0].extension, b".png");
        assert_eq!(game.medias[1].source, 1);
        assert_eq!(
            game.medias[1].url,
            b"https://www.screenscraper.fr/medias/2/1/video.mp4"
        );
    }

    #[test]
    fn origin() {
        let find = |locale: &str, file_region: &str, file_languages: &str| {
            let origin = Origin::new(&Search {
                locale: locale.as_bytes(),
                file_region: file_region.as_bytes(),
                file_languages: file_languages.as_bytes(),
                ..Search::default()
            });
            let parts = [origin.language, origin.region, origin.file];
            String::from_utf8(parts.join(&b' ')).unwrap()
        };
        assert_eq!(find("", "", ""), "en us us");
        assert_eq!(find("fr_FR", "", "fr,en"), "fr eu fr");
        assert_eq!(find("es_MX", "", ""), "es mx mx");
        assert_eq!(find("pt_BR", "jp", "jp"), "pt jp jp");
    }

    #[test]
    fn other_answers() {
        let search = Search::default();
        let busy = games(b"The Maximum threads per minute reached", &search);
        assert_eq!(busy, Err(Problem::TooManyRequests));
        assert!(matches!(
            games(b"Erreur", &search),
            Err(Problem::Unreadable(_))
        ));
        assert_eq!(games(b"<Data/>", &search), Ok(Vec::new()));
        assert_eq!((thread_count(XML), thread_count(b"")), (4, 0));
    }

    #[test]
    fn requests_with_the_account() {
        assert_eq!(
            game_search_url(b"devid=d&devpassword=p", b"ES 1", b"Game (USA)", false, b"", b""),
            b"https://api.screenscraper.fr/api2/jeuInfos.php?devid=d&devpassword=p&softname=ES%201&output=xml&romnom=Game%20%28USA%29"
        );
        assert_eq!(
            game_search_url(b"dev", b"ES 1", b"a b", true, b"u", b"pa ss"),
            b"https://api.screenscraper.fr/api2/jeuRecherche.php?dev&softname=ES%201&output=xml&recherche=a%20b&ssid=u&sspassword=pa%20ss"
        );
        assert_eq!(
            game_search_url(b"dev", b"s", b"g", false, b"u", b""),
            b"https://api.screenscraper.fr/api2/jeuInfos.php?dev&softname=s&output=xml&romnom=g"
        );
        assert_eq!(
            user_info_url(b"dev", b"ES 1", b"", b""),
            b"https://api.screenscraper.fr/api2/ssuserInfos.php?dev&softname=ES%201&output=xml"
        );
        assert_eq!(
            user_info_url(b"dev", b"s", b"u", b"p"),
            b"https://api.screenscraper.fr/api2/ssuserInfos.php?dev&softname=s&output=xml&ssid=u&sspassword=p"
        );
    }

    #[test]
    fn search_parameters() {
        assert_eq!(search_name(b"a_b-c"), b"a b c");
        assert!(uses_stored_md5(1024 * 1024 + 1));
        assert!(!uses_stored_md5(1024 * 1024));
        assert!(hashes_file(1));
        assert!(hashes_file(131072 * 1024));
        assert!(!hashes_file(0));
        assert!(!hashes_file(131072 * 1024 + 1));
        assert_eq!(hash_query(b"", b"crc"), b"");
        assert_eq!(hash_query(b"abc", b""), b"&md5=ABC");
        assert_eq!(hash_query(b"abc", b"de"), b"&md5=ABC&crc=DE");
        assert_eq!(romtaille_suffix(12), b"&romtaille=12");
        assert_eq!(platform_suffix(75), b"&systemeid=75");
    }

    struct FakeDate;
    impl DateHost for FakeDate {
        fn date(&self, text: &[u8], format: &[u8]) -> (Vec<u8>, bool) {
            (
                format!(
                    "{}|{}",
                    String::from_utf8_lossy(text),
                    String::from_utf8_lossy(format)
                )
                .into_bytes(),
                text != b"bad",
            )
        }
    }

    #[test]
    fn result_follows_the_old_fields() {
        let game = Game {
            id: b"12".to_vec(),
            name: b"Game".to_vec(),
            description: b"Desc".to_vec(),
            genre: b"Action".to_vec(),
            genre_ids: "3,1".into(),
            is_for_adults: true,
            family: b"Fam".to_vec(),
            release_date: b"1994-03-19".to_vec(),
            developer: b"Dev".to_vec(),
            publisher: b"Pub".to_vec(),
            players: b"2".to_vec(),
            system: Some(6),
            note: Some(15),
            keys: b"keys".to_vec(),
            medias: vec![
                Media {
                    source: 0,
                    url: b"https://x/a.png".to_vec(),
                    extension: b".png".to_vec(),
                },
                Media {
                    source: 9,
                    url: b"https://x/out".to_vec(),
                    extension: Vec::new(),
                },
            ],
        };
        let wanted = vec![
            WantedMedia {
                id: Id::Image,
                source: b"ss",
            },
            WantedMedia {
                id: Id::Marquee,
                source: b"wheel",
            },
        ];
        let found = result(
            &game,
            &wanted,
            true,
            true,
            b"Game (World, rev 2)",
            None,
            &FakeDate,
        );
        let ids: Vec<_> = found.fields.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                Id::ScraperId,
                Id::Name,
                Id::Players,
                Id::Rating,
                Id::Desc,
                Id::Family,
                Id::Developer,
                Id::Publisher,
                Id::Genre,
                Id::GenreIds,
                Id::KidGame,
                Id::ReleaseDate,
                Id::ArcadeSystemName,
            ]
        );
        assert_eq!(found.fields[1].1, b"Game (World, rev 2)");
        assert_eq!(found.fields[3].1, b"0.75");
        assert_eq!(found.fields[10].1, b"false");
        assert_eq!(found.fields[11].1, b"1994-03-19|%Y-%m-%d");
        assert_eq!(found.fields[12].1, b"cps1");
        assert_eq!(found.p2k, b"keys");
        assert_eq!(found.medias.len(), 1);
        assert_eq!(
            found.medias[0],
            (Id::Image, b"https://x/a.png".to_vec(), b".png".to_vec())
        );

        // The arcade version is not added when the name already has one; the year format is shorter.
        let mut short = game.clone_for_test();
        short.name = b"Game (USA)".to_vec();
        short.genre = b"Action".to_vec();
        short.genre_ids.clear();
        short.release_date = b"1994".to_vec();
        short.note = None;
        short.system = None;
        short.is_for_adults = false;
        short.medias.clear();
        let found = result(
            &short,
            &wanted,
            false,
            false,
            b"Other (World)",
            None,
            &FakeDate,
        );
        let name = found.fields.iter().find(|(id, _)| *id == Id::Name).unwrap();
        assert_eq!(name.1, b"Game (USA)");
        let date = found
            .fields
            .iter()
            .find(|(id, _)| *id == Id::ReleaseDate)
            .unwrap();
        assert_eq!(date.1, b"1994|%Y");
        let rating = found
            .fields
            .iter()
            .find(|(id, _)| *id == Id::Rating)
            .unwrap();
        assert_eq!(rating.1, b"-1");
        assert!(found.p2k.is_empty());
        assert!(found.medias.is_empty());
        assert!(!found.fields.iter().any(|(id, _)| *id == Id::KidGame));

        // Genre ids are converted from the genre when the answer has none.
        let genre_file =
            std::env::temp_dir().join(format!("es-screen-genre-{}", std::process::id()));
        std::fs::write(
            &genre_file,
            "<genres><genre><id>1</id><nom_en>Action</nom_en></genre><genre><id>3</id><nom_en>Shooter</nom_en><parent>1</parent></genre></genres>",
        )
        .unwrap();
        let genres = Genres::read(&genre_file).unwrap();
        std::fs::remove_file(&genre_file).unwrap();
        short.genre = b"Action".to_vec();
        let found = result(&short, &wanted, false, false, b"", Some(&genres), &FakeDate);
        let genre_ids = found
            .fields
            .iter()
            .find(|(id, _)| *id == Id::GenreIds)
            .unwrap();
        assert_eq!(genre_ids.1, b"1");
        assert!(!found
            .fields
            .iter()
            .any(|(id, _)| *id == Id::ArcadeSystemName));
    }

    impl Game {
        fn clone_for_test(&self) -> Game {
            Game {
                id: self.id.clone(),
                name: self.name.clone(),
                description: self.description.clone(),
                genre: self.genre.clone(),
                genre_ids: self.genre_ids.clone(),
                is_for_adults: self.is_for_adults,
                family: self.family.clone(),
                release_date: self.release_date.clone(),
                developer: self.developer.clone(),
                publisher: self.publisher.clone(),
                players: self.players.clone(),
                system: self.system,
                note: self.note,
                keys: self.keys.clone(),
                medias: self.medias.clone(),
            }
        }
    }

    #[test]
    fn search_urls_and_file_queries() {
        assert_eq!(
            file_search_url(b"dev", b"ES 1", b"Display", b"file.zip", false, b"u", b"p"),
            b"https://api.screenscraper.fr/api2/jeuInfos.php?dev&softname=ES%201&output=xml&romnom=file.zip&ssid=u&sspassword=p&romtype=rom"
        );
        assert_eq!(
            file_search_url(b"dev", b"s", b"Display", b"file.zip", true, b"", b""),
            b"https://api.screenscraper.fr/api2/jeuInfos.php?dev&softname=s&output=xml&romnom=Display&romtype=rom"
        );
        assert_eq!(
            override_search_url(b"dev", b"s", b"a_b-c", b"u", b"p"),
            b"https://api.screenscraper.fr/api2/jeuRecherche.php?dev&softname=s&output=xml&recherche=a%20b%20c&ssid=u&sspassword=p"
        );

        struct Host {
            sizes: Vec<(Vec<u8>, u64)>,
            has_content_files: bool,
            content: Option<Vec<u8>>,
            extract_archives: bool,
            hashed: Vec<(Vec<u8>, bool)>,
            result: Vec<u8>,
        }
        impl HashHost for Host {
            fn file_size(&mut self, path: &[u8]) -> u64 {
                self.sizes
                    .iter()
                    .find(|(known, _)| known == path)
                    .map_or(0, |(_, size)| *size)
            }
            fn has_content_files(&mut self) -> bool {
                self.has_content_files
            }
            fn first_content_file(&mut self) -> Option<Vec<u8>> {
                self.content.clone()
            }
            fn extract_archives(&mut self) -> bool {
                self.extract_archives
            }
            fn hash_file(&mut self, path: &[u8], extract_archives: bool) -> Vec<u8> {
                self.hashed.push((path.to_vec(), extract_archives));
                self.result.clone()
            }
        }

        // Stored MD5 on a file larger than 1 MiB.
        let mut host = Host {
            sizes: vec![(b"/roms/game.zip".to_vec(), 1024 * 1024 + 1)],
            has_content_files: false,
            content: None,
            extract_archives: true,
            hashed: Vec::new(),
            result: b"hashed".to_vec(),
        };
        let (query, new_md5) = file_query(
            b"https://x/?romtype=rom",
            b"/roms/game.zip",
            b"abc",
            b"def",
            &mut host,
        );
        assert_eq!(
            query,
            b"https://x/?romtype=rom&md5=ABC&crc=DEF&romtaille=1048577"
        );
        assert_eq!(new_md5, None);
        assert!(host.hashed.is_empty());

        // A `.m3u` uses its first content file and hashes it.
        let mut host = Host {
            sizes: vec![
                (b"/roms/game.m3u".to_vec(), 20),
                (b"/roms/disc.cue".to_vec(), 100),
            ],
            has_content_files: true,
            content: Some(b"/roms/disc.cue".to_vec()),
            extract_archives: false,
            hashed: Vec::new(),
            result: b"newhash".to_vec(),
        };
        let (query, new_md5) = file_query(
            b"https://x/?romtype=rom",
            b"/roms/game.m3u",
            b"abc",
            b"",
            &mut host,
        );
        assert_eq!(query, b"https://x/?romtype=rom&md5=NEWHASH&romtaille=100");
        assert_eq!(new_md5, Some(b"newhash".to_vec()));
        assert_eq!(host.hashed, [(b"/roms/disc.cue".to_vec(), false)]);

        // Empty hashes and files too large for hashing are only sized.
        let mut host = Host {
            sizes: vec![(b"/roms/game.zip".to_vec(), 131072 * 1024 + 1)],
            has_content_files: false,
            content: None,
            extract_archives: true,
            hashed: Vec::new(),
            result: b"x".to_vec(),
        };
        let (query, new_md5) = file_query(b"base", b"/roms/game.zip", b"", b"", &mut host);
        assert_eq!(query, b"base&romtaille=134217729");
        assert_eq!(new_md5, None);
        assert!(host.hashed.is_empty());

        // No content file keeps the m3u itself, and an empty hash sets nothing.
        let mut host = Host {
            sizes: vec![(b"/roms/game.m3u".to_vec(), 10)],
            has_content_files: true,
            content: None,
            extract_archives: true,
            hashed: Vec::new(),
            result: Vec::new(),
        };
        let (query, new_md5) = file_query(b"base", b"/roms/game.m3u", b"", b"", &mut host);
        assert_eq!(query, b"base&romtaille=10");
        assert_eq!(new_md5, None);
        assert_eq!(host.hashed, [(b"/roms/game.m3u".to_vec(), true)]);
    }

    #[test]
    fn platform_requests_follow_the_old_order() {
        let plan = platform_requests(
            b"https://x/?a=1",
            &[b"75".as_slice(), b"", b"4".as_slice(), b"75", b"0"],
        );
        assert_eq!(plan.warnings, [1]);
        assert_eq!(
            plan.urls,
            [
                b"https://x/?a=1".to_vec(),
                b"https://x/?a=1&systemeid=0".to_vec(),
                b"https://x/?a=1&systemeid=0&systemeid=4".to_vec(),
                b"https://x/?a=1&systemeid=0&systemeid=4&systemeid=75".to_vec(),
            ]
        );
        let empty = platform_requests(b"base", &[]);
        assert!(empty.warnings.is_empty() && empty.urls.is_empty());
        // Negative and too large numbers are cut to an unsigned short, as in C++.
        let cut = platform_requests(b"b", &[b"-1"]);
        assert_eq!(cut.urls.len(), 1);
        assert_eq!(cut.urls[0], b"b&systemeid=65535");
        let zero = platform_requests(b"b", &[b"65536"]);
        assert_eq!(zero.urls[0], b"b&systemeid=0");
    }

    #[test]
    fn thread_counts_and_errors() {
        assert_eq!(usable_threads(b""), 1);
        assert_eq!(
            usable_threads(b"<Data><ssuser><maxthreads>4</maxthreads></ssuser></Data>"),
            4
        );
        assert_eq!(
            usable_threads(b"<Data><ssuser><maxthreads>0</maxthreads></ssuser></Data>"),
            1
        );
        assert_eq!(
            thread_error(b"  Too<br>many<br>requests \r\n"),
            b"Too\r\nmany\r\nrequests"
        );
        assert_eq!(thread_error(b""), b"");
    }

    #[test]
    fn answers_are_classified() {
        assert_eq!(response_kind(b""), ResponseKind::Empty);
        assert_eq!(response_kind(b"<html>Error</html>"), ResponseKind::Html);
        assert_eq!(response_kind(b"<htmlx>"), ResponseKind::Html);
        assert_eq!(response_kind(b"<Data/>"), ResponseKind::Content);
        assert_eq!(response_kind(b" <html>"), ResponseKind::Content);
    }
}
