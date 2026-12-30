//! The playlists of pictures and videos: the M3U/M3U8 slideshows and the frames of an animated GIF.

use crate::disk;
use crate::files;
use crate::numbers;
use crate::os;
use crate::path;
use crate::text::{split_any, starts_with};

/// The slideshow of an M3U/M3U8 file. Entries are resolved relative to the file and only existing files are kept.
pub struct M3uPlaylist {
    paths: Vec<Vec<u8>>,
    previous_index: isize,
    use_random: bool,
    rotate_on_show: bool,
    delay: i32,
    random: u64,
}

fn seed() -> u64 {
    let mut bytes = [0u8; 8];
    if os::random(&mut bytes).is_ok() {
        u64::from_le_bytes(bytes)
    } else {
        0x9e37_79b9_7f4a_7c15 ^ u64::from(std::process::id())
    }
}

fn canonical(path: Vec<u8>, unfinished: bool) -> Vec<u8> {
    if !unfinished {
        return path;
    }
    let normalized = path::normalize(&path).into_owned();
    if !path::is_absolute(&normalized) && disk::state(&normalized).exists {
        if let Ok(cwd) = std::env::current_dir() {
            let cwd = os::path_bytes(&cwd);
            if !cwd.is_empty() {
                return path::normalize(&path::combine(&cwd, &normalized)).into_owned();
            }
        }
    }
    normalized
}

impl M3uPlaylist {
    /// Empty if the file cannot be read; its entries that do not exist are skipped.
    pub fn new(file_name: &[u8]) -> Self {
        let mut playlist = Self {
            paths: Vec::new(),
            previous_index: -1,
            use_random: true,
            rotate_on_show: false,
            delay: 10000,
            random: seed(),
        };
        if !disk::state(file_name).exists {
            return playlist;
        }

        let directory = path::parent(file_name).to_vec();
        let content = files::read_text(disk::to_path(file_name));
        split_any(&content, b"\r\n", false, |line| {
            if line.is_empty() {
                return;
            }
            if line[0] == b'#' {
                if starts_with(line, b"##") {
                    return;
                }
                if line == b"#RANDOM" {
                    playlist.use_random = true;
                } else if line == b"#RESETONSHOW" {
                    playlist.rotate_on_show = true;
                } else if let Some(duration) = line.strip_prefix(b"#EXT-X-TARGETDURATION:") {
                    let delay = numbers::to_integer(duration);
                    if delay > 0 {
                        playlist.delay = delay * 1000;
                    }
                }
                return;
            }
            if line[0] == b';' || starts_with(line, b"//") {
                return;
            }

            let mut entry = line.to_vec();
            if !matches!(entry[0], b'.' | b'/' | b'\\') && !entry.contains(&b':') {
                entry = [b"./", &entry[..]].concat();
            }
            let (resolved, unfinished) = path::resolve(&entry, &directory, b"");
            let resolved = canonical(resolved, unfinished);
            if disk::state(&resolved).exists {
                playlist.paths.push(resolved);
            }
        });
        playlist
    }

    fn random_index(&mut self) -> isize {
        let mut state = self.random;
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        self.random = state;
        let count = self.paths.len() as u64;
        (state.wrapping_mul(0x2545_f491_4f6c_dd1d) % count) as isize
    }

    pub fn next_item(&mut self) -> &[u8] {
        if self.paths.is_empty() {
            return b"";
        }
        let mut index = self.previous_index + 1;
        if self.use_random {
            index = self.random_index();
            if index == self.previous_index {
                index = self.random_index();
            }
        } else if index >= self.paths.len() as isize {
            index = 0;
        }
        self.previous_index = index;
        usize::try_from(index)
            .ok()
            .and_then(|index| self.paths.get(index))
            .map_or(b"", Vec::as_slice)
    }

    pub fn delay(&self) -> i32 {
        self.delay
    }

    pub fn rotate_on_show(&self) -> bool {
        self.rotate_on_show
    }
}

/// The frames of an animated GIF, given as `file,index`.
pub struct AnimatedGifPlaylist {
    file_name: Vec<u8>,
    total_frames: i32,
    delay: i32,
    current_index: i32,
}

impl AnimatedGifPlaylist {
    pub fn new(file_name: &[u8], total_frames: i32, delay: i32) -> Self {
        Self {
            file_name: file_name.to_vec(),
            total_frames,
            delay,
            current_index: 0,
        }
    }

    pub fn next_item(&mut self) -> Vec<u8> {
        let index = self.current_index;
        self.current_index += 1;
        if self.current_index >= self.total_frames {
            self.current_index = 0;
        }
        [&self.file_name[..], &b","[..], index.to_string().as_bytes()].concat()
    }

    pub fn delay(&self) -> i32 {
        self.delay
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    fn temp_dir(name: &str) -> std::path::PathBuf {
        let folder =
            std::env::temp_dir().join(format!("es-playlist-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(folder.join("sub")).unwrap();
        folder
    }

    fn bytes(path: &std::path::Path) -> Vec<u8> {
        os::path_bytes(path).into_owned()
    }

    #[test]
    fn directives_and_existing_entries() {
        let folder = temp_dir("m3u");
        for file in ["a.png", "b.png", "sub/c.png"] {
            fs::write(folder.join(file), "").unwrap();
        }
        let m3u = folder.join("slides.m3u");
        fs::write(
            &m3u,
            "#EXTM3U\r\n#RANDOM\r\n#RESETONSHOW\r\na.png\r\nb.png\r\nsub/c.png\r\nmissing.png\r\n//comment\r\n;comment\r\n#EXT-X-TARGETDURATION:3\r\n",
        )
        .unwrap();
        let mut playlist = M3uPlaylist::new(&bytes(&m3u));
        assert_eq!(playlist.delay(), 3000);
        assert!(playlist.rotate_on_show());
        assert_eq!(playlist.paths.len(), 3);
        assert_eq!(
            playlist.paths[0],
            [bytes(&folder), b"/a.png".to_vec()].concat()
        );
        assert_eq!(
            playlist.paths[2],
            [bytes(&folder), b"/sub/c.png".to_vec()].concat()
        );

        playlist.use_random = false;
        assert_eq!(
            playlist.next_item(),
            [&bytes(&folder)[..], b"/a.png"].concat()
        );
        assert_eq!(
            playlist.next_item(),
            [&bytes(&folder)[..], b"/b.png"].concat()
        );
        assert_eq!(
            playlist.next_item(),
            [&bytes(&folder)[..], b"/sub/c.png"].concat()
        );
        assert_eq!(
            playlist.next_item(),
            [&bytes(&folder)[..], b"/a.png"].concat()
        );
        fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn empty_or_missing_playlists_are_harmless() {
        let folder = temp_dir("empty");
        let missing = folder.join("missing.m3u");
        let mut playlist = M3uPlaylist::new(&bytes(&missing));
        assert_eq!(playlist.next_item(), b"");
        assert_eq!(playlist.delay(), 10000);
        assert!(!playlist.rotate_on_show());

        let empty = folder.join("empty.m3u");
        fs::write(&empty, "#EXT-X-TARGETDURATION:0\r\n").unwrap();
        let mut playlist = M3uPlaylist::new(&bytes(&empty));
        assert_eq!(playlist.next_item(), b"");
        assert_eq!(playlist.delay(), 10000);
        fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn gif_frames_go_around() {
        let mut playlist = AnimatedGifPlaylist::new(b"/tmp/a.gif", 3, 90);
        assert_eq!(playlist.delay(), 90);
        assert_eq!(playlist.next_item(), b"/tmp/a.gif,0");
        assert_eq!(playlist.next_item(), b"/tmp/a.gif,1");
        assert_eq!(playlist.next_item(), b"/tmp/a.gif,2");
        assert_eq!(playlist.next_item(), b"/tmp/a.gif,0");
    }
}
