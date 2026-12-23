//! The title of a music file: the one its tags give, or else its name.

use crate::{encoding, path, text};
use std::fs::File;
use std::io::{self, BufReader, Read, Seek, SeekFrom};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// The title that ES shows, with the artist if it is known.
pub fn title(file: &Path) -> Vec<u8> {
    let name = file.as_os_str().as_bytes();
    let extension = path::extension(name, false).to_ascii_lowercase();
    let title = match module_title(&extension) {
        Some((start, length)) => read_part(file, SeekFrom::Start(start), length).map(readable),
        None if extension == b"mp3" => {
            // the older tag is the poorer one
            let title = id3v2(file).unwrap_or_default();
            if title.is_empty() {
                id3v1(file)
            } else {
                Ok(title)
            }
        }
        None => Ok(Vec::new()),
    };
    let title = title.unwrap_or_default();
    if title.is_empty() {
        path::stem(name).to_vec()
    } else {
        title
    }
}

/// Where the title is in a file of a music tracker, and its longest length.
fn module_title(extension: &[u8]) -> Option<(u64, u64)> {
    Some(match extension {
        b"mod" | b"stm" => (0, 20),
        b"s3m" => (0, 28),
        b"669" => (2, 108),
        b"mtm" => (4, 20),
        b"it" => (4, 26),
        b"far" => (4, 40),
        b"xm" => (17, 20),
        _ => return None,
    })
}

/// What there is of a part of a file.
fn read_part(file: &Path, start: SeekFrom, length: u64) -> io::Result<Vec<u8>> {
    let mut file = File::open(file)?;
    file.seek(start)?;
    let mut data = Vec::new();
    file.take(length).read_to_end(&mut data)?;
    Ok(data)
}

/// A text of a tag, that ends at its first zero. It is in UTF-8 or in Latin-1, whatever the tag tells.
fn readable(data: Vec<u8>) -> Vec<u8> {
    let data = text::trim(text::until_zero(&data));
    if std::str::from_utf8(data).is_ok() {
        return data.to_vec();
    }
    encoding::from_latin1(data)
}

fn with_artist(mut title: Vec<u8>, artist: Vec<u8>) -> Vec<u8> {
    if !title.is_empty() && !artist.is_empty() {
        title.extend(b" - ");
        title.extend(artist);
    }
    title
}

/// The last 128 bytes: `TAG`, then a title and an artist of 30 bytes each.
fn id3v1(file: &Path) -> io::Result<Vec<u8>> {
    let tag = read_part(file, SeekFrom::End(-128), 128)?;
    let is_tag = tag.starts_with(b"TAG") && tag.len() == 128;
    Ok(if is_tag {
        with_artist(
            readable(tag[3..33].to_vec()),
            readable(tag[33..63].to_vec()),
        )
    } else {
        Vec::new()
    })
}

/// A size of which each byte has 7 bits.
fn small_bytes(size: u32) -> u32 {
    let bytes = size.to_be_bytes();
    bytes
        .iter()
        .fold(0, |size, byte| (size << 7) | u32::from(byte & 0x7F))
}

/// The tag at the start of the file, version 3 or 4: a header of 10 bytes, then frames with their name and size.
/// Only the title and the artist are read, not the images.
fn id3v2(file: &Path) -> io::Result<Vec<u8>> {
    let mut file = BufReader::new(File::open(file)?);
    let mut header = [0; 10];
    file.read_exact(&mut header)?;
    let version = header[3];
    if !header.starts_with(b"ID3") || !matches!(version, 3 | 4) {
        return Ok(Vec::new());
    }
    let size_of = |header: &[u8]| u32::from_be_bytes([header[0], header[1], header[2], header[3]]);
    let mut left = u64::from(small_bytes(size_of(&header[6..])));

    if header[5] & 0x40 != 0 {
        // another header, whose size is without itself in version 3
        let mut size = [0; 4];
        file.read_exact(&mut size)?;
        let size = size_of(&size);
        let size = if version == 3 {
            size
        } else {
            small_bytes(size).saturating_sub(4)
        };
        file.seek_relative(size.into())?;
        left = left.saturating_sub(4 + u64::from(size));
    }

    let (mut title, mut artist) = (None, None);
    while left > 10 && (title.is_none() || artist.is_none()) {
        let mut frame = [0; 10];
        if file.read_exact(&mut frame).is_err() || frame[0] == 0 {
            break;
        }
        left -= 10;
        let size = size_of(&frame[4..]);
        let size = if version == 3 {
            size
        } else {
            small_bytes(size)
        };
        let size = u64::from(size).min(left);
        left -= size;
        let wanted = match &frame[..4] {
            b"TIT2" if title.is_none() => &mut title,
            b"TPE1" if artist.is_none() => &mut artist,
            _ => {
                file.seek_relative(size as i64)?;
                continue;
            }
        };
        let mut data = Vec::new();
        file.by_ref().take(size).read_to_end(&mut data)?;
        *wanted = Some(frame_text(&data));
    }
    Ok(with_artist(
        title.unwrap_or_default(),
        artist.unwrap_or_default(),
    ))
}

/// The text of a frame: a byte that tells how it is written, then the text.
fn frame_text(data: &[u8]) -> Vec<u8> {
    let Some((kind, data)) = data.split_first() else {
        return Vec::new();
    };
    readable(match (kind, data) {
        (_, [0xFF, 0xFE, data @ ..]) => encoding::from_utf16(data, u16::from_le_bytes),
        (_, [0xFE, 0xFF, data @ ..]) | (2, data) => encoding::from_utf16(data, u16::from_be_bytes),
        _ => data.to_vec(),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn frame(name: &str, data: &[u8]) -> Vec<u8> {
        let size = (data.len() as u32).to_be_bytes();
        [name.as_bytes(), &size, &[0, 0], data].concat()
    }

    fn tag(version: u8, flags: u8, content: &[u8]) -> Vec<u8> {
        let size = [
            0,
            0,
            (content.len() >> 7) as u8,
            (content.len() & 0x7F) as u8,
        ];
        [b"ID3", &[version, 0, flags][..], &size, content].concat()
    }

    #[test]
    fn titles() {
        let folder = std::env::temp_dir().join(format!("es-song-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let title_of = |name: &str, data: &[u8]| {
            let file = folder.join(name);
            std::fs::write(&file, data).unwrap();
            String::from_utf8(title(&file)).unwrap()
        };

        let image = frame("APIC", &[1; 300]);
        let song = frame("TIT2", b"\0\xC9t\xE9\0");
        let artist = frame("TPE1", b"\x01\xFF\xFEM\0o\0i\0\0\0");
        let frames = [&*image, &song, &artist].concat();
        assert_eq!(title_of("a.mp3", &tag(3, 0, &frames)), "Été - Moi");
        assert_eq!(title_of("a.mp3", &tag(3, 0, &frames)[..330]), "a");
        let extended = [&[0, 0, 0, 6, 0, 0, 0, 0, 0, 0], &*song].concat();
        assert_eq!(title_of("a.mp3", &tag(3, 0x40, &extended)), "Été");
        let extended = [&[0, 0, 0, 6, 1, 0], &*song].concat();
        assert_eq!(title_of("a.mp3", &tag(4, 0x40, &extended)), "Été");
        assert_eq!(
            title_of("a.mp3", &tag(3, 0, &frame("TIT2", b"\x02\0A\0b"))),
            "Ab"
        );
        assert_eq!(
            title_of("a.mp3", &tag(3, 0, &frame("TIT2", b"\x03\xC3\xA9"))),
            "é"
        );
        assert_eq!(title_of("a.mp3", &tag(3, 0, &artist)), "a");

        let mut old = [b"mp3TAG", &b"Title"[..]].concat();
        old.resize(3 + 33, 0);
        old.extend(b"Me     ");
        old.resize(3 + 128, 0);
        assert_eq!(title_of("a.MP3", &old), "Title - Me");
        assert_eq!(title_of("a.mp3", b"short"), "a");

        assert_eq!(title_of("a.xm", b"Extended Module: Song\0"), "Song");
        assert_eq!(
            title_of("a.mod", b"12345678901234567890rest"),
            "12345678901234567890"
        );
        assert_eq!(title_of("a.669", b"ifSong"), "Song");
        assert_eq!(title_of("a.mod", b"\0"), "a");
        assert_eq!(title_of("Some song.ogg", b""), "Some song");
        assert_eq!(title(&folder.join("none.mp3")), b"none");
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
