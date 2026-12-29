//! The lists of The Bezel Project: its systems, the pictures of each, and the one for a game. They are the ones of Batocera.
//!
//! `tbp_systems.txt` has a system by line, and comments that start with `#`:
//! `<system> <repository> <folder> [<picture of the system>]`. The folder is the one below
//! `retroarch/overlay/GameBezels/`, or `ArcadeBezels` for `retroarch/overlay/ArcadeBezels/`.
//!
//! `tbp_<system>.txt` has a picture by line: `<md5> <file>`.
//!
//! Nothing of The Bezel Project comes with ES: the user asks for the pictures of their games.

/// What a line of the list of the systems tells
#[derive(Debug, PartialEq, Eq)]
pub struct System<'a> {
    pub name: &'a [u8],
    /// The address of its pictures on GitHub, without `/` at the end
    pub repository: &'a [u8],
    pub folder: &'a [u8],
    /// The picture for the games without their own, or an empty text
    pub bezel: &'a [u8],
}

/// What a line of the list of the pictures tells
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Bezel<'a> {
    /// In lower case
    pub md5: Vec<u8>,
    pub file: &'a [u8],
}

fn is_blank(byte: u8) -> bool {
    b" \t\r\n".contains(&byte)
}

fn trim(mut text: &[u8]) -> &[u8] {
    while let [first, rest @ ..] = text {
        if !is_blank(*first) {
            break;
        }
        text = rest;
    }
    while let [rest @ .., last] = text {
        if !is_blank(*last) {
            break;
        }
        text = rest;
    }
    text
}

fn lines(text: &[u8]) -> impl Iterator<Item = &[u8]> {
    let lines = text.split(|byte| *byte == b'\n').map(trim);
    lines.filter(|line| !line.is_empty() && line[0] != b'#')
}

/// The extension in lower case, with its point
fn extension(name: &[u8]) -> Vec<u8> {
    let point = name.iter().rposition(|byte| *byte == b'.');
    point.map_or(Vec::new(), |point| name[point..].to_ascii_lowercase())
}

/// The name becomes a part of a path or of an address.
fn is_plain(name: &[u8]) -> bool {
    !matches!(name, b"" | b"." | b"..") && !name.iter().any(|byte| b"/\\".contains(byte))
}

fn is_https(url: &[u8]) -> bool {
    url.starts_with(b"https://") && !url.iter().any(|byte| b" \t\"'".contains(byte))
}

fn system(line: &[u8]) -> Option<System<'_>> {
    // the spaces of C, one more than those of Rust
    let words = line.split(|byte| byte.is_ascii_whitespace() || *byte == 0x0b);
    let mut words = words.filter(|word| !word.is_empty());
    let mut system = System {
        name: words.next()?,
        repository: words.next()?,
        folder: words.next()?,
        bezel: words.next().filter(|name| is_plain(name)).unwrap_or(b""),
    };
    let is_right = is_plain(system.name) && is_https(system.repository) && is_plain(system.folder);
    while let [rest @ .., b'/'] = system.repository {
        system.repository = rest;
    }
    is_right.then_some(system)
}

pub fn systems(list: &[u8]) -> impl Iterator<Item = System<'_>> {
    lines(list).filter_map(system)
}

fn bezel(line: &[u8]) -> Option<Bezel<'_>> {
    let space = line.iter().position(|byte| b" \t".contains(byte))?;
    let (md5, file) = (line[..space].to_ascii_lowercase(), trim(&line[space..]));
    let is_md5 = md5.len() == 32 && md5.iter().all(u8::is_ascii_hexdigit);
    (is_md5 && is_plain(file) && extension(file) == b".png").then_some(Bezel { md5, file })
}

pub fn index(list: &[u8]) -> impl Iterator<Item = Bezel<'_>> {
    lines(list).filter_map(bezel)
}

/// What the file of a game and its picture have in common: `Wild Guns (Europe) [!].sfc` gives `wild guns`.
pub fn key(file: &[u8]) -> Vec<u8> {
    let point = file.iter().rposition(|byte| *byte == b'.');
    let mut name = &file[..point.filter(|point| *point > 0).unwrap_or(file.len())];
    for end in [b" [", b" ("] {
        let end = name.windows(2).position(|part| part == end);
        name = &name[..end.unwrap_or(name.len())];
    }
    trim(name).to_ascii_lowercase()
}

/// A name for an address
pub fn escape(name: &[u8]) -> String {
    let escape = |byte: &u8| match byte {
        b'-' | b'_' | b'.' | b'~' => char::from(*byte).to_string(),
        _ if byte.is_ascii_alphanumeric() => char::from(*byte).to_string(),
        _ => format!("%{byte:02X}"),
    };
    name.iter().map(escape).collect()
}

/// Where a picture is. Without folder, it is the one of the system.
pub fn address(repository: &[u8], folder: Option<&[u8]>, file: &[u8]) -> Vec<u8> {
    let folder = match folder {
        None => String::new(),
        Some(b"ArcadeBezels") => "ArcadeBezels/".to_string(),
        Some(folder) => format!("GameBezels/{}/", escape(folder)),
    };
    let path = format!("/raw/master/retroarch/overlay/{folder}{}", escape(file));
    [repository, path.as_bytes()].concat()
}

/// Whether ES can use a picture for a system
pub fn is_picture(file: &[u8]) -> bool {
    extension(file) == b".png"
}

/// Whether a file in the folder of the games is not a game: a picture, a video, a manual, a save...
pub fn is_ignored(file: &[u8]) -> bool {
    const IGNORED: [&str; 22] = [
        ".jpg", ".jpeg", ".png", ".bmp", ".psd", ".tga", ".gif", ".hdr", ".pic", ".ppm", ".pgm",
        ".mkv", ".pdf", ".mp4", ".avi", ".cbz", ".txt", ".xml", ".cfg", ".srm", ".state", ".sav",
    ];
    let is_gamelist = file.to_ascii_lowercase().starts_with(b"gamelist");
    let extension = extension(file);
    let is_other = IGNORED.iter().any(|other| other.as_bytes() == extension);
    matches!(file, [] | [b'.' | b'_', ..]) || is_gamelist || is_other
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lists() {
        let text = b"# comment\r\nsnes https://a.org/b// SNES S.png more\r\n\nnes http://a.org NES\n../x https://a.org X\ngb https://a.org GB ../a.png";
        let found: Vec<_> = systems(text).collect();
        assert_eq!(found.len(), 2);
        assert_eq!(found[0].repository, b"https://a.org/b");
        assert_eq!(found[0].bezel, b"S.png");
        assert_eq!(found[1].bezel, b"");

        let md5 = "1665E82431aac0e897521575b84b2a83";
        let text =
            format!("{md5}  Wild Guns (USA).PNG \n{md5} a.jpg\n{md5} a/b.png\n12 a.png\n{md5}");
        let found: Vec<_> = index(text.as_bytes()).collect();
        assert_eq!(found.len(), 1);
        assert_eq!(found[0].md5, md5.to_lowercase().as_bytes());
        assert_eq!(found[0].file, b"Wild Guns (USA).PNG");
    }

    #[test]
    fn picture_of_a_game() {
        assert_eq!(key(b"Wild Guns (Europe) [!].sfc"), b"wild guns");
        assert_eq!(key(b".hidden"), b".hidden");
        assert_eq!(key(b"A [b] (c)"), b"a");
        assert_eq!(key(b"Super Metroid (USA) [b1].zip"), b"super metroid");
        assert_eq!(key(b"Mr. Do!.zip"), b"mr. do!");
        assert_eq!(key(b"sf2"), b"sf2");
        let address =
            |folder, file| String::from_utf8(address(b"https://a", folder, file)).unwrap();
        let start = "https://a/raw/master/retroarch/overlay/";
        assert_eq!(address(None, b"a b.png"), format!("{start}a%20b.png"));
        assert_eq!(
            address(Some(b"ArcadeBezels"), b"a"),
            format!("{start}ArcadeBezels/a")
        );
        assert_eq!(
            address(Some(b"G B"), b"\xe9"),
            format!("{start}GameBezels/G%20B/%E9")
        );
    }

    #[test]
    fn files_that_are_not_games() {
        for name in ["", ".x", "_x.zip", "Gamelist.old", "a.PNG", "a.state"] {
            assert!(is_ignored(name.as_bytes()), "{name}");
        }
        for name in ["a.zip", "a", "a.state1"] {
            assert!(!is_ignored(name.as_bytes()), "{name}");
        }
    }
}
