//! The requests of the scrapers: when to ask a site again, and where the medias of a game go.

use crate::metadata::Id;
use crate::numbers::to_integer;
use crate::path;
use crate::text::{split, trim};
use crate::uri::Uri;
use std::collections::VecDeque;

const NOT_READY: i32 = 0;
const NETWORK_ERROR: i32 = 3;
const SUCCESS: i32 = 200;
const NOT_FOUND: i32 = 404;
const TOO_MANY: i32 = 429;

/// How many times a site that has too many requests is asked.
const TRIES: u32 = 5;
/// In milliseconds, when the site does not say how long to wait.
const USUAL_DELAY: i64 = 15_000;
/// A player who chose a game waits this long at most.
const SHORT_DELAY: i64 = 2_000;

/// What to do with a request.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Step {
    /// Its answer can be looked at.
    Look,
    Wait,
    /// The time to wait is over: sends the same request again.
    AskAgain,
    Read,
    /// Nothing to read, and it is not an error.
    Leave,
    /// The site has too many requests, and the player does not wait.
    TooMany,
    Fail,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Asked {
    /// The games that match, for a whole system.
    Games,
    /// The same for one game: the player waits for the answer.
    OneGame,
    Media,
}

/// No time at all, for `Tries::waits_since`.
const NEVER: i64 = -1;

/// The answers of a request and the dependencies that they ask for. The main answer comes first; a
/// dependency is asked after the answer that named it, and the main answer is processed at the end.
#[derive(Default)]
pub struct Dependencies {
    responses: Vec<(Vec<u8>, Vec<u8>)>,
    queue: VecDeque<(Vec<u8>, Vec<u8>)>,
    current: Vec<u8>,
}

impl Dependencies {
    pub fn new() -> Self {
        Self::default()
    }

    /// Adds a dependency to ask after the current answer.
    pub fn add(&mut self, id: &[u8], url: &[u8]) {
        self.queue.push_back((id.to_vec(), url.to_vec()));
    }

    /// Stores the answer to the current request. True when it is the main answer, which is looked at
    /// before the dependencies that it names.
    pub fn store(&mut self, body: &[u8]) -> bool {
        let is_main = self.current.is_empty();
        match self
            .responses
            .iter_mut()
            .find(|(id, _)| *id == self.current)
        {
            Some((_, response)) => *response = body.to_vec(),
            None => self.responses.push((self.current.clone(), body.to_vec())),
        }
        is_main
    }

    /// Takes the next dependency to ask: its id becomes the current one. None when there is none left.
    pub fn take_next(&mut self) -> Option<Vec<u8>> {
        let (id, url) = self.queue.pop_front()?;
        self.current = id;
        Some(url)
    }

    /// The answer that this id gave, or nothing.
    pub fn response(&self, id: &[u8]) -> &[u8] {
        self.responses
            .iter()
            .find(|(other, _)| other == id)
            .map_or(b"", |(_, response)| &response[..])
    }
}

/// The tries of a request.
#[repr(C)]
pub struct Tries {
    asked: Asked,
    count: u32,
    most: u32,
    delay: i64,
    waits_since: i64,
}

impl Tries {
    pub fn new(asked: Asked) -> Self {
        Tries {
            asked,
            count: 0,
            most: TRIES,
            delay: USUAL_DELAY,
            waits_since: NEVER,
        }
    }

    /// What to do before looking at the answer. `now`: in milliseconds.
    pub fn wait(&mut self, now: i64) -> Step {
        if self.waits_since == NEVER {
            Step::Look
        } else if now - self.waits_since <= self.delay {
            Step::Wait
        } else {
            self.waits_since = NEVER;
            Step::AskAgain
        }
    }

    /// `retry_after`: what the site says, in seconds, or nothing.
    pub fn next(&mut self, now: i64, status: i32, retry_after: &[u8]) -> Step {
        match status {
            NOT_READY => Step::Wait,
            SUCCESS => Step::Read,
            NOT_FOUND | NETWORK_ERROR => Step::Leave,
            TOO_MANY => self.refused(now, retry_after),
            _ => Step::Fail,
        }
    }

    fn refused(&mut self, now: i64, retry_after: &[u8]) -> Step {
        self.count += 1;
        if self.count >= self.most {
            return Step::Leave;
        }
        if !retry_after.is_empty() {
            self.delay = i64::from(to_integer(retry_after)) * 1000;
            if self.asked == Asked::Media {
                self.most = 1; // the next try is the last one
            }
        }
        if self.asked == Asked::OneGame && self.delay > SHORT_DELAY {
            return Step::TooMany;
        }
        self.waits_since = now;
        Step::Wait
    }
}

/// The status that a site gave, with the not found ones of a site that answers another code.
pub fn effective_status(status: i32, is_not_found: bool) -> i32 {
    if is_not_found {
        NOT_FOUND
    } else {
        status
    }
}

fn contains(text: &[u8], part: &[u8]) -> bool {
    text.windows(part.len()).any(|window| window == part)
}

/// How a media is asked for.
#[derive(Debug, PartialEq, Eq)]
pub struct MediaRequest {
    pub url: Vec<u8>,
    /// The header that says which page the media is for.
    pub referer: Option<Vec<u8>>,
}

/// `file`: where the media goes. `width` and `height`: the largest ones, or 0.
pub fn media_request(url: &[u8], file: &[u8], width: i32, height: i32) -> MediaRequest {
    let mut request = MediaRequest {
        url: url.to_vec(),
        referer: None,
    };
    if !contains(url, b"screenscraper") {
        return request;
    }
    if contains(url, b"/medias/") {
        request.referer = referer(url);
    }
    let is_picture = contains(file, b".jpg") || contains(file, b".png");
    let size = if width > 0 { width } else { height };
    if size > 0 && is_picture && !contains(url, b"media=map") {
        let size = size.to_string();
        let mut uri = Uri::new(url);
        uri.set_argument(b"maxwidth", size.as_bytes());
        uri.set_argument(b"maxheight", size.as_bytes());
        request.url.clear();
        uri.write(|piece| request.url.extend_from_slice(piece));
    }
    request
}

/// The page of the game: ScreenScraper only gives its medias to its own pages.
fn referer(url: &[u8]) -> Option<Vec<u8>> {
    let mut parts = Vec::new();
    split(url, b'/', true, |part| parts.push(part.to_vec()));
    let (site, game) = (parts.get(1)?, parts.get(parts.len() - 2)?);
    let pieces: [&[u8]; 5] = [
        b"Referer: https://",
        site,
        b"/gameinfos.php?gameid=",
        game,
        b"&action=onglet&zone=gameinfosmedias",
    ];
    Some(pieces.concat())
}

const EXTENSIONS: [(&[u8], &str); 13] = [
    (b"image/avif", ".avif"),
    (b"image/bmp", ".bmp"),
    (b"image/gif", ".gif"),
    (b"image/jpeg", ".jpg"),
    (b"image/jpg", ".jpg"),
    (b"image/png", ".png"),
    (b"image/svg+xml", ".svg"),
    (b"image/webp", ".webp"),
    (b"video/mp4", ".mp4"),
    (b"video/quicktime", ".mov"),
    (b"video/webm", ".webm"),
    (b"video/x-matroska", ".mkv"),
    (b"video/x-msvideo", ".avi"),
];

/// The extension of the files of a type, as `image/svg+xml; charset=utf-8`. None: the file keeps its name.
pub fn extension(content_type: &[u8]) -> Option<&'static str> {
    let name = content_type.split(|byte| *byte == b';').next()?;
    let name = trim(name).to_ascii_lowercase();
    let mut extensions = EXTENSIONS.iter();
    extensions
        .find(|(other, _)| *other == name)
        .map(|(_, extension)| *extension)
}

/// Whether a media is made smaller once it is there.
pub fn is_resized(file: &[u8]) -> bool {
    let is_whole = [&b"-fanart"[..], b"-bezel", b"-map"];
    let extension = path::extension(file, true).to_ascii_lowercase();
    !is_whole.iter().any(|part| contains(file, part))
        && matches!(
            &extension[..],
            b".jpg" | b".jpeg" | b".png" | b".bmp" | b".gif"
        )
}

/// The size of a picture in what the player asked for, 0 being free. None: it stays as it is.
pub fn smaller(size: (i32, i32), most: (i32, i32)) -> Option<(i32, i32)> {
    let (width, height) = (size.0 as f32, size.1 as f32);
    if most == (0, 0) || size.0 == 0 || size.1 == 0 {
        return None;
    }
    let most = match most {
        (0, most) => (((most as f32 / height) * width) as i32, most),
        (most, 0) => (most, ((most as f32 / width) * height) as i32),
        most => most,
    };
    (width > most.0 as f32 || height > most.1 as f32).then_some(most)
}

/// Where a media goes, in the folder of its system.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Place {
    pub folder: &'static str,
    /// The end of the name of the file, after the name of the game.
    pub suffix: &'static str,
    /// What the player reads during the download.
    pub label: &'static str,
    pub is_resized: bool,
}

pub fn place(id: Id) -> Place {
    let image = |suffix, is_resized| Place {
        folder: "images",
        suffix,
        label: suffix,
        is_resized,
    };
    let document = |folder, suffix| Place {
        folder,
        ..image(suffix, false)
    };
    match id {
        Id::Thumbnail => Place {
            label: "image",
            ..image("thumb", true)
        },
        Id::Marquee => Place {
            label: "image",
            ..image("marquee", true)
        },
        Id::Video => document("videos", "video"),
        Id::Manual => document("manuals", "manual"),
        Id::Magazine => document("magazines", "magazine"),
        Id::FanArt => image("fanart", false),
        Id::BoxBack => image("boxback", false),
        Id::BoxArt => image("box", false),
        Id::Wheel => image("wheel", false),
        Id::Map => image("map", false),
        Id::Bezel => image("bezel", false),
        Id::TitleShot => image("titleshot", true),
        Id::Cartridge => image("cartridge", true),
        _ => image("image", true),
    }
}

/// Where a media of a game goes, in the folder of its system. `folder` has its final `/`.
pub fn save_path(root: &[u8], game_path: &[u8], id: Id, extension: &[u8]) -> (Vec<u8>, Vec<u8>) {
    let place = place(id);
    let folder = [root, b"/", place.folder.as_bytes(), b"/"].concat();
    let path = [
        &folder[..],
        path::stem(game_path),
        b"-",
        place.suffix.as_bytes(),
        extension,
    ]
    .concat();
    (folder, path)
}

/// The new name of a downloaded media when its type is known and differs from its extension. None: it keeps its name.
pub fn finished_path(current: &[u8], content_type: &[u8]) -> Option<Vec<u8>> {
    let extension = extension(content_type)?;
    let current_extension = crate::case::lower(path::extension(current, true));
    if extension.as_bytes() == &current_extension[..] {
        return None;
    }
    Some(path::change_extension(current, extension.as_bytes()))
}

/// The largest sizes that a media of this kind is resized to. 0 means that the side is free.
pub fn resize_size(id: Id, width: i32, height: i32) -> (i32, i32) {
    if place(id).is_resized {
        (width, height)
    } else {
        (0, 0)
    }
}

/// What `MDResolveHandle` does with a media of a result.
#[derive(Debug, PartialEq, Eq)]
pub enum ResolveAction {
    /// The name kept for a scraper that only gives medias.
    SetName(Vec<u8>),
    /// The media is already there: the field takes this path, and the address is cleared.
    Set { id: Id, path: Vec<u8> },
    /// The media is not there: it has to be downloaded to this path.
    Download { id: Id, url: Vec<u8>, path: Vec<u8> },
}

/// What the resolution of the medias needs from the disk and the game.
pub trait ResolveHost {
    /// The value that the game has for this field.
    fn current(&mut self, id: Id) -> Vec<u8>;
    fn exists(&mut self, path: &[u8]) -> bool;
    /// Where the media goes, creating its folder if needed.
    fn save_path(&mut self, id: Id, extension: &[u8]) -> Vec<u8>;
}

/// The medias of a result that are there, and those that have to be downloaded. `entries` are the URLs of
/// the result, in the order of their fields.
pub fn resolve_plan(
    kept_name: &[u8],
    entries: &[(Id, &[u8], &[u8])],
    overwrite_setting: bool,
    overwrite_search: bool,
    host: &mut impl ResolveHost,
) -> Vec<ResolveAction> {
    let mut actions = Vec::new();
    if !kept_name.is_empty() {
        actions.push(ResolveAction::SetName(kept_name.to_vec()));
    }
    let overwrite = overwrite_setting && overwrite_search;
    for &(id, url, format) in entries {
        if url.is_empty() {
            continue;
        }
        let current = host.current(id);
        if !overwrite && host.exists(&current) {
            actions.push(ResolveAction::Set { id, path: current });
            continue;
        }
        let extension = if format.is_empty() {
            path::extension(url, true).to_vec()
        } else {
            format.to_vec()
        };
        let path = host.save_path(id, &extension);
        if !overwrite && host.exists(&path) {
            actions.push(ResolveAction::Set { id, path });
        } else {
            actions.push(ResolveAction::Download {
                id,
                url: url.to_vec(),
                path,
            });
        }
    }
    actions
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tries() {
        let mut games = Tries::new(Asked::Games);
        assert_eq!(games.wait(0), Step::Look);
        assert_eq!(games.next(0, NOT_READY, b""), Step::Wait);
        for _ in 1..TRIES {
            assert_eq!(games.next(0, TOO_MANY, b"3"), Step::Wait);
            assert_eq!(games.wait(3000), Step::Wait);
            assert_eq!(games.wait(3001), Step::AskAgain);
            assert_eq!(games.wait(3001), Step::Look);
        }
        assert_eq!(games.next(0, TOO_MANY, b"3"), Step::Leave);
        assert_eq!(games.next(0, NOT_FOUND, b""), Step::Leave);
        assert_eq!(games.next(0, 500, b""), Step::Fail);
        assert_eq!(games.next(0, SUCCESS, b""), Step::Read);
    }

    #[test]
    fn who_waits() {
        let mut game = Tries::new(Asked::OneGame);
        assert_eq!(game.next(0, TOO_MANY, b"2"), Step::Wait);
        assert_eq!(game.next(0, TOO_MANY, b"3"), Step::TooMany);
        assert_eq!(
            Tries::new(Asked::OneGame).next(0, TOO_MANY, b""),
            Step::TooMany
        );

        let mut media = Tries::new(Asked::Media);
        assert_eq!(media.next(0, TOO_MANY, b""), Step::Wait);
        assert_eq!(media.next(0, TOO_MANY, b"9"), Step::Wait);
        assert_eq!(media.next(0, TOO_MANY, b"9"), Step::Leave);
    }

    #[test]
    fn medias() {
        let url = b"https://www.screenscraper.fr/medias/75/3/a.png?x=1";
        let request = media_request(url, b"/a-image.png", 640, 480);
        let url = b"https://www.screenscraper.fr/medias/75/3/a.png?x=1&maxwidth=640&maxheight=640";
        assert_eq!(request.url, url);
        let referer = b"Referer: https://www.screenscraper.fr/gameinfos.php?gameid=3&action=onglet&zone=gameinfosmedias";
        assert_eq!(request.referer.as_deref(), Some(&referer[..]));
        let other = media_request(b"https://a.fr/b.png", b"b.png", 1, 1);
        assert_eq!(other.url, b"https://a.fr/b.png");
        assert_eq!(other.referer, None);
        assert_eq!(referer_of_nothing(), None);
    }

    fn referer_of_nothing() -> Option<Vec<u8>> {
        media_request(b"/medias/screenscraper", b"", 0, 0);
        media_request(b"screenscraper/medias/", b"", 0, 0);
        super::referer(b"///")
    }

    #[test]
    fn files() {
        assert_eq!(extension(b"image/svg+xml; charset=utf-8"), Some(".svg"));
        assert_eq!(extension(b" Image/JPEG "), Some(".jpg"));
        assert_eq!(extension(b"text/html"), None);
        assert_eq!(extension(b""), None);
        assert!(is_resized(b"/a/b-image.PNG"));
        assert!(!is_resized(b"/a/b-fanart.png"));
        assert!(!is_resized(b"/a/b-video.mp4"));
        assert_eq!(smaller((100, 50), (0, 0)), None);
        assert_eq!(smaller((100, 50), (100, 0)), None);
        assert_eq!(smaller((100, 50), (50, 0)), Some((50, 25)));
        assert_eq!(smaller((100, 50), (0, 25)), Some((50, 25)));
        assert_eq!(smaller((0, 50), (0, 25)), None);
    }

    #[test]
    fn saved_medias() {
        let (folder, path) = save_path(
            b"/roms/nes",
            b"/roms/nes/Game (USA).zip",
            Id::Image,
            b".png",
        );
        assert_eq!(folder, b"/roms/nes/images/");
        assert_eq!(path, b"/roms/nes/images/Game (USA)-image.png");
        let (folder, path) = save_path(b"/roms/nes/", b"Game", Id::Thumbnail, b"");
        assert_eq!(folder, b"/roms/nes//images/");
        assert_eq!(path, b"/roms/nes//images/Game-thumb");
        let (folder, path) = save_path(b"/", b"/a/b.c/d", Id::Video, b".mp4");
        assert_eq!(folder, b"//videos/");
        assert_eq!(path, b"//videos/d-video.mp4");
        let (_, path) = save_path(b"", b"a.b.c", Id::Manual, b".pdf");
        assert_eq!(path, b"/manuals/a.b-manual.pdf");
    }

    #[test]
    fn finished_names() {
        assert_eq!(
            finished_path(b"/a/a.png", b"image/jpeg"),
            Some(b"/a/a.jpg".to_vec())
        );
        assert_eq!(
            finished_path(b"/a/a.PNG", b"IMAGE/PNG; charset=utf-8"),
            None
        );
        assert_eq!(finished_path(b"/a/a.png", b"text/html"), None);
        assert_eq!(
            finished_path(b"/a/a", b"image/png"),
            Some(b"/a/a.png".to_vec())
        );
        assert_eq!(finished_path(b"/a/a.jpg", b"image/jpeg;"), None);
        assert_eq!(finished_path(b"", b"image/png"), Some(Vec::new()));
    }

    #[test]
    fn resize_of_each_media() {
        assert_eq!(resize_size(Id::Image, 400, 300), (400, 300));
        assert_eq!(resize_size(Id::Thumbnail, 400, 300), (400, 300));
        assert_eq!(resize_size(Id::Marquee, 400, 300), (400, 300));
        assert_eq!(resize_size(Id::TitleShot, 400, 300), (400, 300));
        assert_eq!(resize_size(Id::Cartridge, 400, 300), (400, 300));
        assert_eq!(resize_size(Id::FanArt, 400, 300), (0, 0));
        assert_eq!(resize_size(Id::Video, 400, 300), (0, 0));
        assert_eq!(resize_size(Id::Bezel, 400, 300), (0, 0));
    }

    struct Host {
        current: Vec<(Id, Vec<u8>)>,
        existing: Vec<Vec<u8>>,
        saved: Vec<(Id, Vec<u8>)>,
    }

    impl ResolveHost for Host {
        fn current(&mut self, id: Id) -> Vec<u8> {
            self.current
                .iter()
                .find(|(field, _)| *field == id)
                .map(|(_, value)| value.clone())
                .unwrap_or_default()
        }

        fn exists(&mut self, path: &[u8]) -> bool {
            self.existing.iter().any(|known| known == path)
        }

        fn save_path(&mut self, id: Id, extension: &[u8]) -> Vec<u8> {
            self.saved.push((id, extension.to_vec()));
            [b"/save/", id_key(id).as_bytes(), b"-", extension].concat()
        }
    }

    fn id_key(id: Id) -> &'static str {
        match id {
            Id::Image => "image",
            Id::Thumbnail => "thumb",
            _ => "other",
        }
    }

    #[test]
    fn media_resolution() {
        let entries: [(Id, &[u8], &[u8]); 5] = [
            (Id::Image, b"", b".png"),
            (Id::Image, b"https://x/a.jpg", b""),
            (Id::Thumbnail, b"https://x/b.jpg", b".jpg"),
            (Id::Marquee, b"https://x/c.png", b".png"),
            (Id::FanArt, b"https://x/d", b"jpg"),
        ];

        let mut host = Host {
            current: vec![(Id::Image, b"/game/a.jpg".to_vec())],
            existing: vec![b"/game/a.jpg".to_vec(), b"/save/thumb-.jpg".to_vec()],
            saved: Vec::new(),
        };
        let plan = resolve_plan(b"Kept", &entries, true, false, &mut host);
        assert_eq!(
            plan,
            [
                ResolveAction::SetName(b"Kept".to_vec()),
                ResolveAction::Set {
                    id: Id::Image,
                    path: b"/game/a.jpg".to_vec()
                },
                ResolveAction::Set {
                    id: Id::Thumbnail,
                    path: b"/save/thumb-.jpg".to_vec()
                },
                ResolveAction::Download {
                    id: Id::Marquee,
                    url: b"https://x/c.png".to_vec(),
                    path: b"/save/other-.png".to_vec()
                },
                ResolveAction::Download {
                    id: Id::FanArt,
                    url: b"https://x/d".to_vec(),
                    path: b"/save/other-jpg".to_vec()
                },
            ]
        );
        assert_eq!(
            host.saved,
            [
                (Id::Thumbnail, b".jpg".to_vec()),
                (Id::Marquee, b".png".to_vec()),
                (Id::FanArt, b"jpg".to_vec()),
            ]
        );

        // The setting off keeps the existing files, and the search flag alone does not overwrite.
        let mut host = Host {
            current: vec![(Id::Image, b"/game/a.jpg".to_vec())],
            existing: vec![b"/game/a.jpg".to_vec(), b"/save/thumb-.jpg".to_vec()],
            saved: Vec::new(),
        };
        let plan = resolve_plan(b"", &entries, false, true, &mut host);
        assert_eq!(
            plan,
            [
                ResolveAction::Set {
                    id: Id::Image,
                    path: b"/game/a.jpg".to_vec()
                },
                ResolveAction::Set {
                    id: Id::Thumbnail,
                    path: b"/save/thumb-.jpg".to_vec()
                },
                ResolveAction::Download {
                    id: Id::Marquee,
                    url: b"https://x/c.png".to_vec(),
                    path: b"/save/other-.png".to_vec()
                },
                ResolveAction::Download {
                    id: Id::FanArt,
                    url: b"https://x/d".to_vec(),
                    path: b"/save/other-jpg".to_vec()
                },
            ]
        );

        // With overwriting, an existing current media is downloaded again; an existing target is downloaded too.
        let mut host = Host {
            current: vec![(Id::Image, b"/game/a.jpg".to_vec())],
            existing: vec![b"/game/a.jpg".to_vec(), b"/save/thumb-.jpg".to_vec()],
            saved: Vec::new(),
        };
        let plan = resolve_plan(b"", &entries[1..3], true, true, &mut host);
        assert_eq!(
            plan,
            [
                ResolveAction::Download {
                    id: Id::Image,
                    url: b"https://x/a.jpg".to_vec(),
                    path: b"/save/image-.jpg".to_vec()
                },
                ResolveAction::Download {
                    id: Id::Thumbnail,
                    url: b"https://x/b.jpg".to_vec(),
                    path: b"/save/thumb-.jpg".to_vec()
                },
            ]
        );

        // Without overwriting, a known media is kept and its address is not downloaded.
        let mut host = Host {
            current: vec![(Id::Image, b"/game/a.jpg".to_vec())],
            existing: vec![b"/game/a.jpg".to_vec(), b"/save/thumb-.jpg".to_vec()],
            saved: Vec::new(),
        };
        let plan = resolve_plan(b"", &entries[1..2], true, false, &mut host);
        assert_eq!(
            plan,
            [ResolveAction::Set {
                id: Id::Image,
                path: b"/game/a.jpg".to_vec()
            }]
        );
        assert!(host.saved.is_empty());
    }

    #[test]
    fn dependencies_are_read_in_order() {
        let mut deps = Dependencies::new();
        assert_eq!(deps.response(b""), b"");
        assert_eq!(deps.response(b"x"), b"");
        assert!(deps.store(b"main"));
        assert_eq!(deps.response(b""), b"main");
        assert_eq!(deps.take_next(), None);

        deps.add(b"a", b"https://x/a");
        deps.add(b"b", b"https://x/b");
        assert_eq!(deps.take_next(), Some(b"https://x/a".to_vec()));
        assert!(!deps.store(b"answer a"));
        assert_eq!(deps.response(b"a"), b"answer a");
        assert_eq!(deps.response(b""), b"main");
        assert_eq!(deps.take_next(), Some(b"https://x/b".to_vec()));
        assert!(!deps.store(b"answer b"));
        assert_eq!(deps.response(b"b"), b"answer b");
        assert_eq!(deps.take_next(), None);

        // the same id takes the last answer, as the map did
        deps.add(b"a", b"https://x/a2");
        assert_eq!(deps.take_next(), Some(b"https://x/a2".to_vec()));
        assert!(!deps.store(b"second a"));
        assert_eq!(deps.response(b"a"), b"second a");
        assert_eq!(deps.response(b"b"), b"answer b");
    }

    #[test]
    fn empty_dependency_id_is_a_main_answer() {
        let mut deps = Dependencies::new();
        assert!(deps.store(b"first"));
        deps.add(b"", b"https://x/a");
        assert_eq!(deps.take_next(), Some(b"https://x/a".to_vec()));
        assert!(deps.store(b"second"));
        assert_eq!(deps.response(b""), b"second");
        assert_eq!(deps.take_next(), None);
    }

    #[test]
    fn not_found_statuses() {
        assert_eq!(effective_status(400, true), 404);
        assert_eq!(effective_status(404, true), 404);
        assert_eq!(effective_status(400, false), 400);
        assert_eq!(effective_status(200, false), 200);
    }
}
