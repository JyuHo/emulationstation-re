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
}
