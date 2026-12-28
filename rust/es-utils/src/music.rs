//! The background music: how loud it is, and the next song.

use crate::disk::{self, Cache};
use crate::path::{self, Media};
use std::collections::VecDeque;

/// The volume that the mixer calls the loudest.
const LOUDEST: f64 = 128.0;

/// The part of the songs that are not played again.
const REMEMBERED: f64 = 0.4;

/// The volume of the mixer for the one of the settings, from 0 to 100: the ear does not hear it as a straight line.
pub fn volume(setting: i32) -> i32 {
    if setting == 0 {
        return 0;
    }
    let volume = 10_f64.powf((f64::from(setting) - 100.0) / 40.0) * LOUDEST;
    volume.min(LOUDEST) as i32
}

/// The volume after some milliseconds: it goes down while a video plays, then up again. None when it stays the same.
pub fn next_volume(now: f32, loudest: i32, is_video: bool, milliseconds: i32) -> Option<f32> {
    let step = milliseconds as f32 / 8.0;
    let wanted = match loudest {
        loudest if !is_video => loudest,
        loudest if loudest > 0 => (loudest / 20).max(1),
        _ => 0,
    } as f32;
    if now == wanted {
        return None;
    }
    Some(match is_video {
        true if now > wanted => (now - step).max(wanted),
        true => now,
        false if now < wanted => (now + step).min(wanted),
        false => wanted,
    })
}

/// The songs to choose from, and the last ones played.
#[derive(Default)]
pub struct Music {
    songs: Vec<Vec<u8>>,
    /// The last one first
    played: VecDeque<Vec<u8>>,
}

impl Music {
    /// Looks for the songs of a folder and of those below it: all of them, or only those with the name of a system.
    /// False if there is none.
    pub fn find(&mut self, folder: &[u8], system: Option<&[u8]>, cache: Option<&Cache>) -> bool {
        self.songs.clear();
        self.add(folder, system, cache);
        !self.songs.is_empty()
    }

    fn add(&mut self, folder: &[u8], system: Option<&[u8]>, cache: Option<&Cache>) {
        for item in disk::list(folder, cache) {
            if disk::is_hidden(&item.path) {
                continue;
            }
            if item.is_folder {
                if system.is_none_or(|system| system == path::file_name(&item.path)) {
                    self.add(&item.path, system, cache);
                }
            } else if path::media(&item.path) == Media::Audio {
                self.songs.push(item.path);
            }
        }
    }

    /// A song that was not played recently, if chance finds one in as many tries as there are songs. `random` gives a
    /// number below the one it receives.
    pub fn choose(&self, mut random: impl FnMut(usize) -> usize) -> Option<&[u8]> {
        let mut song = self.songs.get(random(self.songs.len()))?;
        for _ in 1..self.songs.len() {
            if !self.played.contains(song) {
                break;
            }
            song = self.songs.get(random(self.songs.len()))?;
        }
        Some(song)
    }

    /// Forgets a song that cannot be played. False if it was the only one: it stays.
    pub fn drop_song(&mut self, song: &[u8]) -> bool {
        let has_others = self.songs.len() > 1;
        if has_others {
            self.songs.retain(|other| other != song);
        }
        has_others
    }

    /// Remembers a song that plays, among `count` songs.
    pub fn remember(&mut self, song: &[u8], count: usize) {
        let remembered = (count as f64 * REMEMBERED) as usize;
        if remembered == 0 {
            return; // too few songs
        }
        self.played.truncate(remembered);
        self.played.push_front(song.to_vec());
    }

    /// How many songs there are to choose from.
    pub fn count(&self) -> usize {
        self.songs.len()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn volumes() {
        assert_eq!([0, 1, 50, 100, 150].map(volume), [0, 0, 7, 128, 128]);
        assert_eq!(volume(-50), 0);

        assert_eq!(next_volume(128.0, 128, false, 16), None);
        assert_eq!(next_volume(128.0, 128, true, 16), Some(126.0));
        assert_eq!(next_volume(7.0, 128, true, 16), Some(6.0));
        assert_eq!(next_volume(6.0, 128, true, 16), None);
        assert_eq!(next_volume(2.0, 7, true, 800), Some(1.0));
        assert_eq!(next_volume(1.0, 0, true, 800), Some(0.0));
        assert_eq!(next_volume(6.0, 128, false, 8), Some(7.0));
        assert_eq!(next_volume(100.0, 50, false, 8), Some(50.0));
    }

    #[test]
    fn songs() {
        let folder = std::env::temp_dir().join(format!("es-music-{}", std::process::id()));
        for (sub, file) in [
            ("", "a.ogg"),
            ("", "x.txt"),
            ("snes", "b.mp3"),
            ("nes", "c.mp3"),
        ] {
            std::fs::create_dir_all(folder.join(sub)).unwrap();
            std::fs::write(folder.join(sub).join(file), "").unwrap();
        }
        let path = folder.to_str().unwrap().as_bytes();
        let mut music = Music::default();
        assert!(music.find(path, None, None) && music.count() == 3);
        assert!(music.find(path, Some(b"snes"), None) && music.count() == 2);
        assert!(!music.find(b"/none", None, None) && music.choose(|_| 0).is_none());
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn next_song() {
        let songs = [b"a", b"b", b"c"].map(|song| song.to_vec()).to_vec();
        let mut music = Music {
            songs,
            ..Music::default()
        };
        music.remember(b"a", 2);
        assert_eq!(music.choose(|_| 0), Some(&b"a"[..]));
        music.remember(b"a", 3);
        let mut numbers = [0, 0, 2].into_iter();
        assert_eq!(music.choose(|_| numbers.next().unwrap()), Some(&b"c"[..]));
        assert_eq!(music.choose(|_| 0), Some(&b"a"[..])); // gives up
        music.remember(b"b", 3);
        music.remember(b"c", 3);
        assert_eq!(music.played, [b"c", b"b"]);

        assert!(music.drop_song(b"a") && music.drop_song(b"b") && !music.drop_song(b"c"));
        assert_eq!(music.count(), 1);
    }
}
