//! The files that come with a game on discs, named by its `.cue`, `.gdi`, `.ccd` or `.m3u`.

use crate::{path, text};

/// The kinds of files that name others, in small letters.
pub fn names_files(extension: &[u8]) -> bool {
    matches!(extension, b".m3u" | b".cue" | b".ccd" | b".gdi")
}

/// Gives the names of the files, as they are written next to `game`. `contents`: what is in this file.
pub fn read(game: &[u8], contents: &[u8], mut found: impl FnMut(&[u8])) {
    let extension = path::extension(game, true).to_ascii_lowercase();
    let lines = contents.split(|byte| *byte == b'\n');
    match extension.as_slice() {
        b".cue" => {
            for line in lines.filter(|line| line.starts_with(b"FILE")) {
                if let Some(name) = words(line).get(1) {
                    found(name);
                }
            }
        }
        // The number, the start, the type, the size of a sector, the name and the offset of a track
        b".gdi" => {
            for words in lines.map(words).filter(|words| words.len() > 5) {
                if words[4].contains(&b'.') {
                    found(words[4]);
                }
            }
        }
        b".ccd" => {
            for extension in [&b".cue"[..], b".img", b".bin", b".sub"] {
                found(&[path::stem(game), extension].concat());
            }
        }
        b".m3u" => {
            for line in lines.map(text::trim) {
                if !line.is_empty() && line[0] != b'#' {
                    let name: Vec<u8> = line
                        .iter()
                        .map(|byte| if *byte == b'\\' { b'/' } else { *byte })
                        .collect();
                    found(&name);
                }
            }
        }
        _ => {}
    }
}

/// The words of a line. Quotes keep the spaces of a name.
fn words(line: &[u8]) -> Vec<&[u8]> {
    let line = text::until_zero(line);
    let mut words = Vec::new();
    let mut start = 0;
    let mut is_quoted = false;
    for end in 0..=line.len() {
        let byte = line.get(end).copied();
        if byte == Some(b'"') {
            is_quoted = !is_quoted;
            if is_quoted {
                start = end + 1;
            }
        }
        if !is_quoted && matches!(byte, None | Some(b'"' | b' ' | b'\t' | b'\r')) {
            if start < end {
                words.push(&line[start..end]);
            }
            start = end + 1;
        }
    }
    words
}

#[cfg(test)]
mod tests {
    use super::*;

    fn files(game: &str, contents: &str) -> Vec<String> {
        let mut files = Vec::new();
        read(game.as_bytes(), contents.as_bytes(), |name| {
            files.push(String::from_utf8_lossy(name).into_owned());
        });
        files
    }

    #[test]
    fn sheets() {
        let cue =
            "FILE \"Game (Track 1).bin\" BINARY\r\n  TRACK 01 MODE1/2352\r\nFILE two.bin BINARY";
        assert_eq!(
            files("/roms/Game.CUE", cue),
            ["Game (Track 1).bin", "two.bin"]
        );
        assert_eq!(
            files("/roms/Game.cue", "FILE\nFILE \"never closed BINARY"),
            [""; 0]
        );

        let gdi = "3\n1 0 4 2352 track01.bin 0\n2 600 0 2352 \"track 02.raw\" 0\n3 1 4 2352 none 0\n1 0 4 2352 a.bin";
        assert_eq!(
            files("/roms/Game.gdi", gdi),
            ["track01.bin", "track 02.raw"]
        );
        assert_eq!(
            files("/roms/My.Game.ccd", "")[..2],
            ["My.Game.cue", "My.Game.img"]
        );
    }

    #[test]
    fn playlist() {
        let list = "#EXTM3U\r\n Game (Disc 1).cue \r\n\r\ndiscs\\2.chd\n/other/3.chd";
        let discs = ["Game (Disc 1).cue", "discs/2.chd", "/other/3.chd"];
        assert_eq!(files("/roms/Game.m3u", list), discs);
        assert_eq!(files("/roms/Game.iso", list), [""; 0]);
        assert!(names_files(b".m3u") && !names_files(b".iso"));
    }
}
