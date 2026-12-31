//! Paths, as text: nothing here looks at the disk. A path is bytes, since Linux allows names that are not
//! UTF-8. `\` separates folders like `/`, because gamelists and themes also come from Windows.

use std::borrow::Cow;

/// On Windows, a path can start by a disk (`C:/roms`) or by a computer (`//nas/roms`).
const HAS_DRIVES: bool = cfg!(windows);

fn is_separator(byte: &u8) -> bool {
    matches!(byte, b'/' | b'\\')
}

fn contains(path: &[u8], pair: &[u8; 2]) -> bool {
    path.windows(2).any(|bytes| bytes == pair)
}

/// Whether a [`generic`] path starts by the name of a disk.
fn has_drive(path: &[u8], windows: bool) -> bool {
    windows
        && matches!(path, [letter, b':'] | [letter, b':', b'/', ..] if letter.is_ascii_alphabetic())
}

fn is_drive_with(path: &[u8], windows: bool) -> bool {
    path.len() == 2 && has_drive(path, windows)
}

/// `C:`, which needs a `/` when the disk is read: alone, it is the current folder of this disk.
pub fn is_drive(path: &[u8]) -> bool {
    is_drive_with(path, HAS_DRIVES)
}

/// Whether a path starts by the name of a computer of the network.
fn has_computer(path: &[u8], windows: bool) -> bool {
    windows
        && matches!(path, [a, b, name, ..] if is_separator(a) && is_separator(b)
            && !is_separator(name) && !matches!(name, b'?' | b'.'))
}

/// The path with single `/` between folders, and none at the end: `/` alone becomes empty.
pub fn generic(path: &[u8]) -> Cow<'_, [u8]> {
    generic_with(path, HAS_DRIVES)
}

pub(crate) fn generic_with(path: &[u8], windows: bool) -> Cow<'_, [u8]> {
    let clean = !path.contains(&b'\\') && !contains(path, b"//") && !path.ends_with(b"/");
    if clean {
        return Cow::Borrowed(path);
    }

    let path = path.strip_prefix(br"\\?\").unwrap_or(path);
    let mut out = Vec::with_capacity(path.len());
    let path = if has_computer(path, windows) {
        out.extend(b"//");
        &path[2..]
    } else {
        path
    };
    for byte in path {
        let byte = if *byte == b'\\' { b'/' } else { *byte };
        if byte != b'/' || out.last() != Some(&b'/') {
            out.push(byte);
        }
    }
    if out.last() == Some(&b'/') {
        out.pop();
    }
    Cow::Owned(out)
}

/// `:/` is the root of the resources built into ES.
pub fn is_builtin(path: &[u8]) -> bool {
    path.starts_with(b":/")
}

pub fn is_absolute(path: &[u8]) -> bool {
    is_absolute_with(path, HAS_DRIVES)
}

pub(crate) fn is_absolute_with(path: &[u8], windows: bool) -> bool {
    let clean = generic_with(path, windows);
    is_builtin(path) || clean.starts_with(b"/") || has_drive(&clean, windows)
}

/// Resolves the `.` and `..` folders of a [`generic`] path. The last name is left alone, even if it is one
/// of them, and so is the first one of a relative path.
pub fn normalize(path: &[u8]) -> Cow<'_, [u8]> {
    normalize_with(path, HAS_DRIVES)
}

pub(crate) fn normalize_with(path: &[u8], windows: bool) -> Cow<'_, [u8]> {
    if !contains(path, b"/.") {
        return Cow::Borrowed(path);
    }

    let last = name_start(path);
    let mut out = Vec::with_capacity(path.len());
    // each piece is a folder with its `/`: the first one of an absolute path is `/` alone
    for folder in path[..last].split_inclusive(|byte| *byte == b'/') {
        match folder {
            b"./" if !out.is_empty() => {}
            b"../" if !out.is_empty() => {
                let parent = name_start(&out[..out.len() - 1]);
                match &out[parent..] {
                    b"/" => {} // nothing is above the root
                    drive if has_drive(drive, windows) => {}
                    b"./" | b"../" => out.extend(folder),
                    _ => out.truncate(parent),
                }
            }
            _ => out.extend(folder),
        }
    }
    out.extend(&path[last..]);
    Cow::Owned(out)
}

/// Where the last name begins.
fn name_start(path: &[u8]) -> usize {
    path.iter().rposition(is_separator).map_or(0, |at| at + 1)
}

/// The last separator, unless it is the first byte of the path.
fn last_separator(path: &[u8]) -> Option<usize> {
    path.iter().rposition(is_separator).filter(|at| *at > 0)
}

/// Empty for a file at the root, or without a folder.
pub fn parent(path: &[u8]) -> &[u8] {
    &path[..last_separator(path).unwrap_or(0)]
}

/// A file at the root keeps its `/`.
pub fn file_name(path: &[u8]) -> &[u8] {
    last_separator(path).map_or(path, |at| &path[at + 1..])
}

/// The name without its extension.
pub fn stem(path: &[u8]) -> &[u8] {
    let name = &path[name_start(path)..];
    let end = name.iter().rposition(|byte| *byte == b'.');
    &name[..end.unwrap_or(name.len())]
}

/// What follows the last dot of the path, even if this dot is in the name of a folder.
pub fn extension(path: &[u8], with_point: bool) -> &[u8] {
    match path.iter().rposition(|byte| *byte == b'.') {
        Some(dot) => &path[dot + usize::from(!with_point)..],
        None => &[],
    }
}

/// Whether a name of an archive does not lead out of the folder it is extracted to.
pub fn stays_in_folder(name: &[u8]) -> bool {
    let has_drive = HAS_DRIVES && name.contains(&b':');
    !has_drive && !name.split(is_separator).any(|part| part == b"..")
}

/// What ES can do with a file, from its extension.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Media {
    Other,
    Image,
    Svg,
    Video,
    Audio,
}

pub fn media(path: &[u8]) -> Media {
    match extension(path, false).to_ascii_lowercase().as_slice() {
        b"jpg" | b"png" | b"jpeg" | b"gif" | b"webp" => Media::Image,
        b"svg" => Media::Svg,
        b"mp4" | b"avi" | b"mkv" | b"webm" => Media::Video,
        b"mp3" | b"wav" | b"ogg" | b"flac" | b"mod" | b"xm" | b"stm" | b"s3m" | b"far" | b"it"
        | b"669" | b"mtm" | b"opus" => Media::Audio,
        _ => Media::Other,
    }
}

/// An empty extension removes the one of the path.
pub fn change_extension(path: &[u8], extension: &[u8]) -> Vec<u8> {
    if path.is_empty() {
        return Vec::new();
    }

    let end = path
        .iter()
        .rposition(|byte| *byte == b'.' || *byte == b':' || is_separator(byte))
        .filter(|at| path[*at] == b'.');
    let mut out = path[..end.unwrap_or(path.len())].to_vec();
    if !extension.is_empty() {
        if !extension.starts_with(b".") {
            out.push(b'.');
        }
        out.extend(extension);
    }
    out
}

/// The names of a [`generic`] path.
pub fn names(path: &[u8]) -> impl Iterator<Item = &[u8]> {
    path.split(|byte| *byte == b'/')
        .filter(|name| !name.is_empty())
}

fn push_name(path: &mut Vec<u8>, name: &[u8]) {
    if !path.is_empty() && !path.ends_with(b"/") {
        path.push(b'/');
    }
    path.extend(name);
}

/// Puts a name after a folder. `/../name` goes up from the folder.
pub fn combine(folder: &[u8], name: &[u8]) -> Vec<u8> {
    combine_with(folder, name, HAS_DRIVES)
}

pub(crate) fn combine_with(folder: &[u8], name: &[u8], windows: bool) -> Vec<u8> {
    let folder = generic_with(folder, windows);
    if name.starts_with(b"/..") {
        let target = generic_with(name, windows);
        let up = names(&target).take_while(|name| *name == b"..").count();
        if up > 0 {
            let folders = names(&folder).count().saturating_sub(up);
            let folders = folders.max(usize::from(has_drive(&folder, windows)));
            let mut out = Vec::with_capacity(folder.len() + name.len());
            if folder.starts_with(b"/") {
                out.push(b'/');
            }
            if has_computer(&folder, windows) {
                out.push(b'/');
            }
            let kept = names(&folder).take(folders);
            for name in kept.chain(names(&target).skip(up)) {
                push_name(&mut out, name);
            }
            return out;
        }
    }

    let mut out = Vec::with_capacity(folder.len() + 1 + name.len());
    out.extend(&*folder);
    let is_joined = name.first().is_some_and(is_separator);
    if (folder.ends_with(b":") && !is_drive_with(&folder, windows))
        || !(folder.is_empty() || is_joined)
    {
        out.push(b'/');
    }
    out.extend(name);
    out
}

/// What follows the folder `common` in `path`, or `None` if the path is not inside it.
pub fn remove_common<'a>(path: &'a [u8], common: &[u8]) -> Option<&'a [u8]> {
    let rest = path.strip_prefix(common).filter(|rest| !rest.is_empty())?;
    if common.is_empty() || common.ends_with(b"/") {
        return Some(rest);
    }
    // "gba/game" is not in the folder "gb"
    rest.split_first()
        .filter(|(first, _)| is_separator(first))
        .map(|(_, rest)| rest)
}

/// How a gamelist writes a path: `./` for what is inside `folder`. If `home` is not empty, the rest starts
/// from it, with `~/`.
pub fn create_relative<'a>(path: &'a [u8], folder: &[u8], home: &[u8]) -> Cow<'a, [u8]> {
    if folder.is_empty() || path.starts_with(b"./") {
        return Cow::Borrowed(path);
    }
    if path == folder {
        return Cow::Borrowed(&[]);
    }
    if let Some(inside) = remove_common(path, folder) {
        return Cow::Owned([b"./", inside].concat());
    }

    let (home, target) = (generic(home), generic(path));
    let common = names(&home)
        .zip(names(&target))
        .take_while(|(a, b)| a == b)
        .count();
    if common == 0 {
        return Cow::Borrowed(path);
    }

    let mut out = b"~/".to_vec();
    for _ in names(&home).skip(common) {
        out.extend(b"../");
    }
    for name in names(&target).skip(common) {
        push_name(&mut out, name);
    }
    Cow::Owned(out)
}

/// The reverse of [`create_relative`]. The path it gives is finished, or still has to be made canonical, which
/// may need the disk: the second value tells it.
pub fn resolve(path: &[u8], folder: &[u8], home: &[u8]) -> (Vec<u8>, bool) {
    resolve_with(path, folder, home, HAS_DRIVES)
}

pub(crate) fn resolve_with(
    path: &[u8],
    folder: &[u8],
    home: &[u8],
    windows: bool,
) -> (Vec<u8>, bool) {
    if path == b"." {
        return (generic_with(folder, windows).into_owned(), false);
    }

    match path {
        [b'.', b'/' | b'\\', rest @ ..] => {
            let joined = [folder, &path[1..]].concat();
            if matches!(rest, [b'.', b'.' | b'/' | b'\\', ..]) {
                (joined, true)
            } else {
                (generic_with(&joined, windows).into_owned(), false)
            }
        }
        [b'~', b'/' | b'\\', ..] if !home.is_empty() => ([home, &path[1..]].concat(), true),
        _ => (generic_with(path, windows).into_owned(), false),
    }
}

/// How the settings keep a folder: `~/` for what is inside the home folder, with the slash that follows it.
pub fn home_setting(path: &[u8], home_with_slash: &[u8]) -> Vec<u8> {
    match path.strip_prefix(home_with_slash) {
        Some(rest) => [b"~/", rest].concat(),
        None => path.to_vec(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn media_files() {
        assert_eq!(media(b"/a/b.PNG"), Media::Image);
        assert_eq!(media(b"b.svg"), Media::Svg);
        assert_eq!(media(b"b.MkV"), Media::Video);
        assert_eq!(media(b"b.669"), Media::Audio);
        for path in [&b"png"[..], b"", b"a.png/b", b"a.pn", b"a.png."] {
            assert_eq!(media(path), Media::Other);
        }
    }

    fn text(path: impl AsRef<[u8]>) -> String {
        String::from_utf8(path.as_ref().to_vec()).expect("only UTF-8 here")
    }

    #[test]
    fn generic_paths() {
        for (path, expected) in [
            ("", ""),
            ("/", ""),
            ("///", ""),
            ("/a/b", "/a/b"),
            ("/a//b///c/", "/a/b/c"),
            (r"a\b\\c\", "a/b/c"),
            (r"\\?\C:\games", "C:/games"),
        ] {
            assert_eq!(text(generic(path.as_bytes())), expected, "{path}");
        }
    }

    #[test]
    fn folders_with_dots() {
        for (path, expected) in [
            ("/a/b/../c", "/a/c"),
            ("/a/./b", "/a/b"),
            ("/a/../../b", "/b"),
            ("/../b", "/b"),
            ("/a/.../b", "/a/.../b"),
            ("/a/.b/..c/d", "/a/.b/..c/d"),
            ("/a/b/..", "/a/b/.."),
            ("a/../b", "b"),
            ("a/../../b", "../b"),
            ("../../b", "../../b"),
            ("./a/./b", "./a/b"),
            ("./../b", "./../b"),
        ] {
            assert_eq!(text(normalize(path.as_bytes())), expected, "{path}");
        }
        let deep = [&b"/a".repeat(5000)[..], b"/../b"].concat();
        let expected = [&b"/a".repeat(4999)[..], b"/b"].concat();
        assert_eq!(*normalize(&deep), *expected);
    }

    #[test]
    fn parts() {
        for (path, folder, name, name_stem, ext) in [
            ("/roms/a.b.zip", "/roms", "a.b.zip", "a.b", ".zip"),
            (r"roms\a.zip", "roms", "a.zip", "a", ".zip"),
            ("/a", "", "/a", "a", ""),
            ("a", "", "a", "a", ""),
            ("/a.b/c", "/a.b", "c", "c", ".b/c"),
            ("/a/.hidden", "/a", ".hidden", "", ".hidden"),
            ("a/", "a", "", "", ""),
            ("", "", "", "", ""),
        ] {
            let bytes = path.as_bytes();
            assert_eq!(text(parent(bytes)), folder, "{path}");
            assert_eq!(text(file_name(bytes)), name, "{path}");
            assert_eq!(text(stem(bytes)), name_stem, "{path}");
            assert_eq!(text(extension(bytes, true)), ext, "{path}");
        }
        assert_eq!(extension(b"a.zip", false), b"zip");
        assert_eq!(change_extension(b"/a.b/c", b"jpg"), b"/a.b/c.jpg");
        assert_eq!(change_extension(b"/a/c.png", b".jpg"), b"/a/c.jpg");
        assert_eq!(change_extension(b"/a/c.png", b""), b"/a/c");
    }

    #[test]
    fn combined() {
        for (folder, name, expected) in [
            ("/a/", "b", "/a/b"),
            ("/a", "/b", "/a/b"),
            ("", "b", "b"),
            (":", "b", ":/b"),
            ("/a/b", "/../c", "/a/c"),
            ("a/b", "/../../../c", "c"),
            ("/a", "/..c", "/a/..c"),
        ] {
            assert_eq!(text(combine(folder.as_bytes(), name.as_bytes())), expected);
        }
    }

    #[test]
    #[cfg(windows)]
    fn drives_and_computers() {
        for (path, expected) in [
            (r"C:\", "C:"),
            ("C:/a//b/", "C:/a/b"),
            (r"\\nas\roms\", "//nas/roms"),
            ("//nas//roms", "//nas/roms"),
            ("///a", "/a"),
        ] {
            assert_eq!(text(generic(path.as_bytes())), expected, "{path}");
            assert!(is_absolute(path.as_bytes()), "{path}");
        }
        for path in ["C:a", "a:/b/c:", "roms", ""] {
            assert_eq!(is_absolute(path.as_bytes()), path.starts_with("a:/"));
        }
        assert_eq!(text(normalize(b"C:/a/../../b")), "C:/b");
        assert_eq!(text(normalize(b"//nas/a/../b")), "//nas/b");
        assert_eq!(text(parent(b"C:/a")), "C:");
        for (folder, name, expected) in [
            ("C:/", "a", "C:/a"),
            ("C:", "/a", "C:/a"),
            ("C:/a", "/../../../b", "C:/b"),
            (r"\\nas\a", "/../b", "//nas/b"),
        ] {
            assert_eq!(text(combine(folder.as_bytes(), name.as_bytes())), expected);
        }
        assert_eq!(*create_relative(b"D:/a", b"C:/roms", b"C:/me"), *b"D:/a");
        assert!(!stays_in_folder(b"C:/a") && stays_in_folder(b"a/b"));
    }

    #[test]
    fn relative_paths() {
        const HOME: &[u8] = b"/home/me";
        for (path, expected) in [
            ("/home/me/roms/gb/a.zip", "./a.zip"),
            ("/home/me/roms/gba/a.zip", "~/roms/gba/a.zip"),
            ("/home/you/a.zip", "~/../you/a.zip"),
            ("/mnt/a.zip", "/mnt/a.zip"),
            ("/home/me/roms/gb", ""),
            ("./a.zip", "./a.zip"),
        ] {
            let relative = create_relative(path.as_bytes(), b"/home/me/roms/gb", HOME);
            assert_eq!(text(relative), expected, "{path}");
        }
        let outside = create_relative(b"/home/me/a", b"/home/me/roms", b"");
        assert_eq!(text(outside), "/home/me/a");

        assert_eq!(resolve(b"./a", b"/r/", HOME), (b"/r/a".to_vec(), false));
        assert_eq!(resolve(b"./../a", b"/r", HOME), (b"/r/../a".to_vec(), true));
        assert_eq!(resolve(b"~/a", b"/r", HOME), (b"/home/me/a".to_vec(), true));
        assert_eq!(resolve(b"~/a", b"/r", b""), (b"~/a".to_vec(), false));
        assert_eq!(resolve(b".", b"/r/", HOME), (b"/r".to_vec(), false));
    }

    #[test]
    fn folders_inside_home_are_kept_with_a_tilde() {
        let home = b"/home/me/";
        assert_eq!(home_setting(b"/home/me/roms", home), b"~/roms");
        assert_eq!(home_setting(b"/home/me/roms/nes/", home), b"~/roms/nes/");
        assert_eq!(home_setting(b"/home/me/", home), b"~/");
        assert_eq!(home_setting(b"/home/me", home), b"/home/me");
        assert_eq!(home_setting(b"/home/you/roms", home), b"/home/you/roms");
        assert_eq!(home_setting(b"relative", home), b"relative");
        assert_eq!(home_setting(b"", home), b"");
        assert_eq!(home_setting(b"/mnt/roms", b"/"), b"~/mnt/roms");
        assert_eq!(home_setting(b"/mnt/roms", b""), b"~//mnt/roms");
    }
}
