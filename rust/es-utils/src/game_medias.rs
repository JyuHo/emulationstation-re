//! The pictures and the videos of a game: those beside its file when the list of games names none, and what
//! stands for a game that is itself a picture, a book or a song.

use crate::disk::to_path;
use crate::path::{self, Media};
use std::io::Read;
use std::path::Path;

const PNG: [u8; 8] = *b"\x89PNG\r\n\x1a\n";

/// Which file of the folders `images` and `videos` of the system goes with the game called `name`.
/// `kind` is `image`, `thumb`, `marquee`, `video`, or nothing for the picture that only has the name of the game.
pub fn beside(
    folder: &[u8],
    name: &[u8],
    kind: &[u8],
    exists: impl Fn(&[u8]) -> bool,
) -> Option<Vec<u8>> {
    let is_video = kind == b"video";
    let extensions: &[&[u8]] = if is_video {
        &[b".mp4"]
    } else {
        &[b".png", b".jpg"]
    };
    let dash: &[u8] = if kind.is_empty() { b"" } else { b"-" };
    extensions.iter().find_map(|extension| {
        let with_kind = [name, dash, kind, extension].concat();
        let mut places = vec![[folder, b"/images/", &with_kind].concat()];
        if is_video {
            places.push([folder, b"/videos/", &with_kind].concat());
            places.push([folder, b"/videos/", name, extension].concat());
        }
        places.into_iter().find(|path| exists(path))
    })
}

fn is_png(path: &Path) -> bool {
    let mut start = [0; PNG.len()];
    std::fs::File::open(path).is_ok_and(|mut file| file.read_exact(&mut start).is_ok())
        && start == PNG
}

/// The file of the game is its own picture. A cartridge of the PICO-8 is a picture too, even when it is called
/// `.p8`, or it is only text.
pub fn is_own_picture(game: &[u8], is_pico8: bool) -> bool {
    let extension = path::extension(game, true).to_ascii_lowercase();
    match extension.as_slice() {
        b".png" => true,
        b".p8" => is_pico8 && is_png(to_path(game)),
        _ => false,
    }
}

/// What stands for a file of the image viewer.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Shown {
    Itself,
    /// The picture of ES for a book it cannot draw
    Book,
    /// The picture of ES for a song
    Song,
}

pub fn viewed(file: &[u8], draws_books: bool) -> Shown {
    if path::media(file) == Media::Audio {
        Shown::Song
    } else if !draws_books && path::extension(file, true).eq_ignore_ascii_case(b".pdf") {
        Shown::Book
    } else {
        Shown::Itself
    }
}

/// The pictures, among these files.
pub fn pictures<'a>(
    files: &'a [&'a [u8]],
    exists: impl Fn(&[u8]) -> bool + 'a,
) -> impl Iterator<Item = &'a [u8]> {
    let is_there = move |file: &&[u8]| path::media(file) == Media::Image && exists(file);
    files.iter().copied().filter(is_there)
}

/// One of these files is there, and is not a picture.
pub fn has_other(files: &[&[u8]], exists: impl Fn(&[u8]) -> bool) -> bool {
    let is_there = |file: &&[u8]| path::media(file) != Media::Image && exists(file);
    files.iter().any(is_there)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn find(kind: &str, there: &[&str]) -> Option<String> {
        let exists = |path: &[u8]| there.iter().any(|file| file.as_bytes() == path);
        let found = beside(b"/r", b"A game", kind.as_bytes(), exists);
        found.map(|path| String::from_utf8(path).unwrap())
    }

    #[test]
    fn files_beside() {
        let both = ["/r/images/A game.jpg", "/r/images/A game.png"];
        assert_eq!(find("", &both).unwrap(), both[1]);
        assert_eq!(find("", &both[..1]).unwrap(), both[0]);
        assert_eq!(find("thumb", &both), None);
        let thumb = "/r/images/A game-thumb.jpg";
        assert_eq!(find("thumb", &[thumb]).unwrap(), thumb);

        let videos = [
            "/r/videos/A game.mp4",
            "/r/videos/A game-video.mp4",
            "/r/images/A game-video.mp4",
        ];
        for count in 1..=3 {
            assert_eq!(find("video", &videos[..count]).unwrap(), videos[count - 1]);
        }
        assert_eq!(find("image", &videos), None);
    }

    #[test]
    fn games_that_are_pictures() {
        assert!(is_own_picture(b"/r/a.PNG", false));
        assert!(!is_own_picture(b"/r/a.jpg", true));
        let cartridge = std::env::temp_dir().join(format!("es-cart-{}.P8", std::process::id()));
        let game = crate::os::path_bytes(&cartridge).into_owned();
        assert!(!is_own_picture(&game, true));
        std::fs::write(&cartridge, b"\x89PNG\r\n").unwrap();
        assert!(!is_own_picture(&game, true));
        std::fs::write(&cartridge, b"\x89PNG\r\n\x1a\n and the rest").unwrap();
        assert!(is_own_picture(&game, true) && !is_own_picture(&game, false));
        std::fs::remove_file(cartridge).unwrap();
    }

    #[test]
    fn image_viewer() {
        assert_eq!(viewed(b"/r/a.jpg", false), Shown::Itself);
        assert_eq!(viewed(b"/r/a.Pdf", false), Shown::Book);
        assert_eq!(viewed(b"/r/a.pdf", true), Shown::Itself);
        assert_eq!(viewed(b"/r/a.OGG", true), Shown::Song);
    }

    #[test]
    fn medias() {
        let files: [&[u8]; 4] = [b"a.png", b"gone.png", b"b.svg", b"c.mp4"];
        let there = |path: &[u8]| path != b"gone.png";
        assert!(pictures(&files, there).eq([b"a.png"]));
        assert!(has_other(&files, there) && !has_other(&files[..2], there));
    }
}
