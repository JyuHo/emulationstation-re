//! The random background playlist of a system: the kind of media that a property asks for, the key of the cache and
//! the next file that is still on the disk.

/// The kind of media, with the numbers of `SystemRandomPlaylist::PlaylistType`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Image = 0,
    Thumbnail = 1,
    Marquee = 2,
    Fanart = 3,
    TitleShot = 4,
    Video = 5,
}

impl Kind {
    /// The kind that a property of `BindableRandom` asks for.
    pub fn from_name(name: &[u8]) -> Self {
        match name {
            b"thumbnail" => Self::Thumbnail,
            b"marquee" => Self::Marquee,
            b"fanart" => Self::Fanart,
            b"titleshot" => Self::TitleShot,
            b"video" => Self::Video,
            _ => Self::Image,
        }
    }

    /// The kind with the number of `SystemRandomPlaylist::PlaylistType`; an unknown number is the image.
    pub fn from_number(number: u8) -> Self {
        match number {
            1 => Self::Thumbnail,
            2 => Self::Marquee,
            3 => Self::Fanart,
            4 => Self::TitleShot,
            5 => Self::Video,
            _ => Self::Image,
        }
    }
}

/// The paths that a media kind gives for the files of a system. Each file asks for its path of that kind; when
/// none has a path for FANART, the paths of the thumbnails are used instead. Empty paths are left out.
pub fn paths(
    kind: Kind,
    count: usize,
    mut media: impl FnMut(usize, Kind) -> Vec<u8>,
) -> Vec<Vec<u8>> {
    let collect = |kind: Kind, media: &mut dyn FnMut(usize, Kind) -> Vec<u8>| -> Vec<Vec<u8>> {
        (0..count)
            .map(|file| media(file, kind))
            .filter(|path| !path.is_empty())
            .collect()
    };
    let mut found = collect(kind, &mut media);
    if kind == Kind::Fanart && found.is_empty() {
        found = collect(Kind::Thumbnail, &mut media);
    }
    found
}

/// The place of a path that exists, starting at `index` and wrapping around. `None` when the index is outside the
/// list or when no path exists.
pub fn choose(paths: &[&[u8]], index: i32, exists: impl Fn(&[u8]) -> bool) -> Option<usize> {
    let index = usize::try_from(index).ok()?;
    if index >= paths.len() {
        return None;
    }
    next_existing(paths, index, exists)
}

/// The mark kept in the cache of `BindableRandom` when the playlist has no item.
pub const EMPTY: &[u8] = b"--empty--";

/// Whether `BindableRandom` still has to ask its playlist for an item.
pub fn cache_needs_item(cached: &[u8]) -> bool {
    cached.is_empty()
}

/// What `BindableRandom` keeps in its cache: the item, or the mark when there is none.
pub fn cache_store(item: &[u8]) -> &[u8] {
    if item.is_empty() {
        EMPTY
    } else {
        item
    }
}

/// What `BindableRandom::getProperty` returns from its cache: nothing for the mark.
pub fn cache_value(cached: &[u8]) -> &[u8] {
    if cached == EMPTY {
        b""
    } else {
        cached
    }
}

/// The key of the cached paths: the name of the system and the number of the kind, after a point.
pub fn cache_key(system: &[u8], kind: Kind) -> Vec<u8> {
    let mut key = system.to_vec();
    key.push(b'.');
    key.extend((kind as u8).to_string().bytes());
    key
}

/// The first path that exists, starting at `start` and wrapping around. `None` when none exists or the list is empty.
pub fn next_existing(
    paths: &[&[u8]],
    start: usize,
    exists: impl Fn(&[u8]) -> bool,
) -> Option<usize> {
    if paths.is_empty() {
        return None;
    }
    let start = start % paths.len();
    (0..paths.len())
        .map(|offset| (start + offset) % paths.len())
        .find(|place| exists(paths[*place]))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn kinds_and_keys() {
        for (name, kind) in [
            ("image", Kind::Image),
            ("thumbnail", Kind::Thumbnail),
            ("marquee", Kind::Marquee),
            ("fanart", Kind::Fanart),
            ("titleshot", Kind::TitleShot),
            ("video", Kind::Video),
            ("anything", Kind::Image),
            ("", Kind::Image),
        ] {
            assert_eq!(Kind::from_name(name.as_bytes()), kind, "{name}");
        }
        assert_eq!(cache_key(b"snes", Kind::Image), b"snes.0");
        assert_eq!(cache_key(b"", Kind::Video), b".5");
    }

    #[test]
    fn the_cache_of_a_property() {
        assert!(cache_needs_item(b""));
        assert!(!cache_needs_item(b"a.png"));
        assert!(!cache_needs_item(b"--empty--"));
        assert_eq!(cache_store(b"a.png"), b"a.png");
        assert_eq!(cache_store(b""), b"--empty--");
        assert_eq!(cache_value(b"a.png"), b"a.png");
        assert_eq!(cache_value(b"--empty--"), b"");
        assert_eq!(cache_value(b""), b"");
    }

    #[test]
    fn next_file_that_exists() {
        let paths: [&[u8]; 3] = [b"/a", b"/b", b"/c"];
        let exists = |wanted: &str| {
            let wanted = wanted.as_bytes().to_vec();
            move |path: &[u8]| path == wanted
        };
        assert_eq!(next_existing(&paths, 0, exists("/a")), Some(0));
        assert_eq!(next_existing(&paths, 0, exists("/b")), Some(1));
        assert_eq!(next_existing(&paths, 2, exists("/a")), Some(0));
        assert_eq!(next_existing(&paths, 1, exists("/b")), Some(1));
        assert_eq!(next_existing(&paths, 1, exists("/missing")), None);
        assert_eq!(next_existing(&[], 0, exists("/a")), None);
        let single: [&[u8]; 1] = [b"/only"];
        assert_eq!(next_existing(&single, 0, exists("/only")), Some(0));
        assert_eq!(next_existing(&single, 0, exists("/a")), None);
    }

    #[test]
    fn kinds_by_number_and_paths_of_medias() {
        for (number, kind) in [
            (0, Kind::Image),
            (1, Kind::Thumbnail),
            (2, Kind::Marquee),
            (3, Kind::Fanart),
            (4, Kind::TitleShot),
            (5, Kind::Video),
            (6, Kind::Image),
            (255, Kind::Image),
        ] {
            assert_eq!(Kind::from_number(number), kind, "{number}");
        }

        // Each file has a path for one kind only, in a fixed order.
        let files = [
            (b"/img0".to_vec(), b"/thumb0".to_vec(), b"/art0".to_vec()),
            (Vec::new(), b"/thumb1".to_vec(), b"/art1".to_vec()),
            (b"/img2".to_vec(), Vec::new(), b"/art0".to_vec()),
        ];
        let media = |file: usize, kind: Kind| -> Vec<u8> {
            match kind {
                Kind::Image => files[file].0.clone(),
                Kind::Thumbnail => files[file].1.clone(),
                Kind::Fanart => files[file].2.clone(),
                _ => b"/other".to_vec(),
            }
        };
        assert_eq!(
            paths(Kind::Image, files.len(), media),
            [b"/img0".to_vec(), b"/img2".to_vec()]
        );
        assert_eq!(
            paths(Kind::Thumbnail, files.len(), media),
            [b"/thumb0".to_vec(), b"/thumb1".to_vec()]
        );
        assert_eq!(
            paths(Kind::Marquee, files.len(), media),
            [b"/other".to_vec(), b"/other".to_vec(), b"/other".to_vec()]
        );
        assert_eq!(
            paths(Kind::Fanart, files.len(), media),
            [b"/art0".to_vec(), b"/art1".to_vec(), b"/art0".to_vec()]
        );

        // No fanart: thumbnails replace them.
        let no_fanart = |file: usize, kind: Kind| -> Vec<u8> {
            match kind {
                Kind::Fanart => Vec::new(),
                Kind::Thumbnail => [b"/thumb".as_slice(), &[b'0' + file as u8]].concat(),
                _ => Vec::new(),
            }
        };
        assert_eq!(
            paths(Kind::Fanart, 2, no_fanart),
            [b"/thumb0".to_vec(), b"/thumb1".to_vec()]
        );
        assert_eq!(
            paths(Kind::Fanart, 2, |_, _| Vec::new()),
            Vec::<Vec<u8>>::new()
        );
    }

    #[test]
    fn selection_checks_the_index_and_wraps() {
        let paths: [&[u8]; 3] = [b"/a", b"/b", b"/c"];
        let there = |wanted: &str| {
            let wanted = wanted.as_bytes().to_vec();
            move |path: &[u8]| path == wanted
        };
        assert_eq!(choose(&paths, 0, there("/a")), Some(0));
        assert_eq!(choose(&paths, 0, there("/c")), Some(2));
        assert_eq!(choose(&paths, 2, there("/a")), Some(0));
        assert_eq!(choose(&paths, 3, there("/a")), None);
        assert_eq!(choose(&paths, -1, there("/a")), None);
        assert_eq!(choose(&[], 0, there("/a")), None);
        assert_eq!(choose(&paths, 1, there("/none")), None);
    }
}
