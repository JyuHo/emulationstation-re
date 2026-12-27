//! The requests of the scrapers: when to ask a site again, and where the medias of a game go.

use crate::metadata::Id;
use crate::numbers::to_integer;
use crate::path;
use crate::text::{split, trim};
use crate::uri::Uri;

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
}
