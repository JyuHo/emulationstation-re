//! Reads a picture from its file: a picture, a drawing, the first page of a book, or a frame of a video.

use super::api::{Host, Level};
use super::picture::Picture;
use crate::disk::to_path;
use crate::texture_memory::{cover, source, Kind};
use crate::zip::Archive;
use crate::{files, path, text};
use std::fs;
use std::time::{SystemTime, UNIX_EPOCH};

/// The picture of a video is made again after 2 months.
const PICTURE_AGE: i64 = 62 * 86400;

impl<H: Host> Picture<H> {
    /// Returns false if it cannot be read.
    pub fn load(&self) -> bool {
        if self.path().is_empty() {
            return false;
        }
        let host = &self.shared().host;
        let name = String::from_utf8_lossy(self.path());
        host.log(Level::Debug, &format!("Reading the picture {name}"));

        let (kind, length, index) = source(self.path());
        self.set_drawing(kind == Kind::Drawing);
        match kind {
            Kind::Comic => self.load_comic(),
            Kind::Document => host.reads_documents() && self.load_document(),
            Kind::Video => self.load_video(),
            Kind::Drawing => {
                let file = self.read_file(&self.path()[..length]);
                !file.is_empty() && self.read_drawing(&file)
            }
            Kind::Picture => self.read_picture(&self.read_file(&self.path()[..length]), index),
        }
    }

    /// Empty if there is no file.
    fn read_file(&self, path: &[u8]) -> Vec<u8> {
        let host = &self.shared().host;
        let path = host.resource_path(path);
        let place = to_path(&path);
        fs::read(place).unwrap_or_else(|error| {
            if place.exists() {
                let name = String::from_utf8_lossy(&path);
                let text = format!("Failed to open file: '{name}': {error}");
                host.log(Level::Error, &text);
            }
            Vec::new()
        })
    }

    fn load_comic(&self) -> bool {
        let _used = self.shared().extracted.take(self.path());
        let Ok(archive) = Archive::open(to_path(self.path())) else {
            return false;
        };
        let names: Vec<&[u8]> = archive.entries().iter().map(|e| &e.name[..]).collect();
        let Some(entry) = cover(&names).map(|index| &archive.entries()[index]) else {
            return false;
        };
        let mut page = Vec::new();
        // What can be read of a damaged page is shown
        let _ = archive.read(entry, |_, piece| {
            page.extend_from_slice(piece);
            Ok(())
        });
        self.read_picture(&page, -1)
    }

    fn load_document(&self) -> bool {
        let host = &self.shared().host;
        let _used = self.shared().extracted.take(self.path());
        let limit = self.limit();
        let dpi = if host.saves_memory() && (limit.size.0 > 1.0 || limit.size.1 > 1.0) {
            (limit.size.1 / 6.0).clamp(32.0, 300.0) as i32
        } else {
            48
        };
        let page = host.document_page(self.path(), 1, dpi);
        if page.is_empty() {
            return false;
        }
        let file = self.read_file(&page);
        let _ = fs::remove_file(to_path(&page));
        self.read_picture(&file, -1)
    }

    fn load_video(&self) -> bool {
        let host = &self.shared().host;
        let _used = self.shared().extracted.take(self.path());
        let folders = host.folders();
        let picture = video_picture_path(self.path(), &folders.home, &folders.cache);
        let place = to_path(&picture);
        if files::info(place).is_ok_and(|info| now() - info.changed > PICTURE_AGE) {
            let _ = fs::remove_file(place);
        }
        if !place.exists() {
            let _ = fs::create_dir_all(to_path(path::parent(&picture)));
            if !host.video_picture(self.path(), &picture) {
                return false;
            }
        }
        self.read_picture(&self.read_file(&picture), -1)
    }
}

fn now() -> i64 {
    let now = SystemTime::now().duration_since(UNIX_EPOCH);
    now.map_or(0, |now| i64::try_from(now.as_secs()).unwrap_or(i64::MAX))
}

/// Where the picture of a video is kept: `videothumbs` has the folders of the videos.
fn video_picture_path(video: &[u8], home: &[u8], cache: &[u8]) -> Vec<u8> {
    let picture = path::change_extension(video, b".jpg");
    let relative = path::create_relative(&picture, home, home);
    let mut inside = Vec::new();
    text::replace(&relative, b"~/../", b"./", |piece| inside.extend(piece));
    let folder = [cache, b"/videothumbs/"].concat();
    let (full, is_unfinished) = path::resolve(&inside, &folder, home);
    if is_unfinished {
        path::normalize(&path::generic(&full)).into_owned()
    } else {
        full
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pictures_of_videos() {
        let path = |video: &[u8]| video_picture_path(video, b"/home/me", b"/home/me/.cache/es");
        let folder = b"/home/me/.cache/es/videothumbs/";
        let inside = |name: &[u8]| [folder, name].concat();
        assert_eq!(path(b"/home/me/roms/a.mp4"), inside(b"roms/a.jpg"));
        assert_eq!(path(b"/home/b.mp4"), inside(b"b.jpg"));
    }
}
