//! The favorite songs of the user: a file with a line `path;name` for each one.

/// The path and the name of each song.
pub fn read(content: &[u8]) -> impl Iterator<Item = (&[u8], &[u8])> {
    content.split(|byte| *byte == b'\n').filter_map(|line| {
        let line = line.strip_suffix(b"\r").unwrap_or(line);
        let place = line.iter().position(|byte| *byte == b';')?;
        Some((&line[..place], &line[place + 1..]))
    })
}

/// The new content of the file, or nothing if the song already is as asked.
pub fn change(content: &[u8], path: &[u8], name: &[u8], is_favorite: bool) -> Option<Vec<u8>> {
    let is_there = read(content).any(|song| song.0 == path);
    if is_there == is_favorite {
        return None;
    }
    if is_favorite {
        let is_ended = content.is_empty() || content.ends_with(b"\n");
        let end = if is_ended { b"".as_slice() } else { b"\n" };
        return Some([content, end, path, b";", name, b"\n"].concat());
    }
    let kept = content.split_inclusive(|byte| *byte == b'\n');
    let kept = kept.filter(|line| read(line).all(|song| song.0 != path));
    Some(kept.flatten().copied().collect())
}

/// The places of the songs in the order of their names: capital letters do not count.
pub fn order(names: &[&[u8]]) -> Vec<usize> {
    let mut places: Vec<usize> = (0..names.len()).collect();
    places.sort_by_cached_key(|place| names[*place].to_ascii_lowercase());
    places
}

/// The name of the song without its extension: the file name of the path, without what follows its last dot.
pub fn song_name(path: &[u8]) -> &[u8] {
    let name = crate::path::file_name(path);
    match name.iter().rposition(|byte| *byte == b'.') {
        Some(dot) => &name[..dot],
        None => name,
    }
}

/// Whether a song is in the favorites, from the paths of its lines.
pub fn has_song<'a>(paths: impl Iterator<Item = &'a [u8]>, path: &[u8]) -> bool {
    paths.into_iter().any(|other| other == path)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_song_is_added_once() {
        let one = change(b"", b"/a.mp3", b"A", true).unwrap();
        assert_eq!(one, b"/a.mp3;A\n");
        assert_eq!(change(&one, b"/a.mp3", b"Other", true), None);
        let two = change(b"/a.mp3;A", b"/b.mp3", b"B", true).unwrap();
        assert_eq!(two, b"/a.mp3;A\n/b.mp3;B\n");
        assert_eq!(read(&two).count(), 2);
    }

    #[test]
    fn a_song_is_removed_whatever_its_name() {
        let content = b"/a.mp3;A\r\n/b.mp3;B\n/a.mp3;Again\n";
        assert_eq!(
            change(content, b"/a.mp3", b"X", false).unwrap(),
            b"/b.mp3;B\n"
        );
        assert_eq!(change(content, b"/c.mp3", b"C", false), None);
    }

    #[test]
    fn capital_letters_do_not_count() {
        let names: [&[u8]; 4] = [b"beta", b"Alpha", b"Gamma", b"alpha"];
        assert_eq!(order(&names), [1, 3, 0, 2]);
    }
}

#[cfg(test)]
mod name_tests {
    use super::*;

    #[test]
    fn the_name_of_a_song_loses_only_its_last_extension() {
        assert_eq!(song_name(b"/music/a.b.mp3"), b"a.b");
        assert_eq!(song_name(b"/music/noext"), b"noext");
        assert_eq!(song_name(b"/music/.mp3"), b"");
        assert_eq!(song_name(b""), b"");
    }

    #[test]
    fn a_song_is_found_by_its_path() {
        let paths = [b"/a.mp3".as_slice(), b"/b.mp3"];
        assert!(has_song(paths.iter().copied(), b"/a.mp3"));
        assert!(!has_song(paths.iter().copied(), b"/c.mp3"));
        assert!(!has_song(std::iter::empty(), b"/a.mp3"));
    }
}
