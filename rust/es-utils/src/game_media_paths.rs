//! The pictures and videos of a game: the metadata, the files beside the game, the files of the image viewer and
//! the media of the parent version. The objects, metadata and files stay in C++: the rules ask them through [`Host`].

use crate::file_properties::{TYPE_FOLDER, TYPE_GAME};
use crate::game_medias::{beside, has_other, is_own_picture, pictures, viewed, Shown};
use crate::metadata::{self, Id, Kind};
use crate::path::{self, Media};

/// Authors of the documents of ES, for the media that replaces a book or a song.
const PDF_PICTURE: &[u8] = b":/pdf.jpg";
const SONG_PICTURE: &[u8] = b":/mp3.jpg";

/// A guard against a malformed host with a cycle of parents or folders (the old code would recurse until it crashes).
const MAX_DEPTH: usize = 1024;

/// What the rules need from `FileData`, `SystemData`, the settings and the disk.
pub trait Host {
    type Node: Copy + Eq;

    fn local_art(&self) -> bool;
    fn metadata(&self, file: Self::Node, id: Id) -> Vec<u8>;
    fn set_metadata(&self, file: Self::Node, id: Id, value: &[u8]);
    fn display_name(&self, file: Self::Node) -> Vec<u8>;
    /// The start path of the environment of the file, or `None` when it has no system/environment.
    fn start_path(&self, file: Self::Node) -> Option<Vec<u8>>;
    fn exists(&self, path: &[u8]) -> bool;
    fn file_type(&self, file: Self::Node) -> u8;
    fn file_path(&self, file: Self::Node) -> Vec<u8>;
    fn system_name(&self, file: Self::Node) -> Vec<u8>;
    fn system(&self, file: Self::Node) -> Option<Self::Node>;
    fn has_platform_image_viewer(&self, system: Self::Node) -> bool;
    fn folder_child_count(&self, folder: Self::Node) -> usize;
    fn folder_first_child(&self, folder: Self::Node) -> Option<Self::Node>;
    fn source_file(&self, file: Self::Node) -> Option<Self::Node>;
    fn parent_game(&self, file: Self::Node) -> Option<Self::Node>;
    fn draws_books(&self) -> bool;
    fn resource_exists(&self, picture: &[u8]) -> bool;
}

fn source_has_image_viewer<H: Host>(host: &H, file: H::Node) -> bool {
    let Some(source) = host.source_file(file) else {
        return false;
    };
    let Some(system) = host.system(source) else {
        return false;
    };
    host.has_platform_image_viewer(system)
}

/// What the image viewer shows for a file: itself, or the picture of ES for a book or a song.
pub fn viewed_file<H: Host>(host: &H, file: &[u8], is_thumbnail: bool) -> Vec<u8> {
    let shown = viewed(file, host.draws_books());
    if shown == Shown::Itself || (shown == Shown::Song && is_thumbnail) {
        return file.to_vec();
    }
    let picture = match shown {
        Shown::Book => PDF_PICTURE,
        Shown::Song => SONG_PICTURE,
        Shown::Itself => return file.to_vec(),
    };
    if host.resource_exists(picture) {
        picture.to_vec()
    } else {
        file.to_vec()
    }
}

/// The file beside the games of the system: `image`, `thumb`, `marquee`, `video`, or nothing for the picture that
/// only has the name of the game.
pub fn find_local_art<H: Host>(host: &H, file: H::Node, kind: &[u8]) -> Vec<u8> {
    if !host.local_art() {
        return Vec::new();
    }
    // The old code computed the display name before reading the environment; keep that order, then guard a null
    // environment (the old code dereferenced it).
    let name = host.display_name(file);
    let Some(folder) = host.start_path(file) else {
        return Vec::new();
    };
    beside(&folder, &name, kind, |path| host.exists(path)).unwrap_or_default()
}

/// The parent of the media of a game: the parent version of its source, or `None`.
pub fn media_parent<H: Host>(host: &H, file: H::Node) -> Option<H::Node> {
    if host.file_type(file) != TYPE_GAME {
        return None;
    }
    let source = host.source_file(file)?;
    host.parent_game(source)
}

fn thumbnail_path_at<H: Host>(
    host: &H,
    file: H::Node,
    fallback_with_image: bool,
    depth: usize,
) -> Vec<u8> {
    let mut thumbnail = host.metadata(file, Id::Thumbnail);

    if thumbnail.is_empty() {
        thumbnail = find_local_art(host, file, b"thumb");
        if !thumbnail.is_empty() {
            host.set_metadata(file, Id::Thumbnail, &thumbnail);
        }

        if fallback_with_image {
            if thumbnail.is_empty() {
                thumbnail = host.metadata(file, Id::Image);
            }
            if thumbnail.is_empty() {
                thumbnail = find_local_art(host, file, b"image");
            }
            if thumbnail.is_empty() {
                thumbnail = find_local_art(host, file, b"");
            }
        }

        if thumbnail.is_empty()
            && host.file_type(file) == TYPE_GAME
            && source_has_image_viewer(host, file)
        {
            thumbnail = viewed_file(host, &host.file_path(file), true);
        }
    }

    if thumbnail.is_empty() {
        if let Some(parent) = media_parent(host, file) {
            if depth < MAX_DEPTH {
                return thumbnail_path_at(host, parent, fallback_with_image, depth + 1);
            }
            return Vec::new();
        }
    }

    thumbnail
}

/// The thumbnail of a file, from its metadata, the files beside it, its image, the image viewer, or its parent.
pub fn thumbnail_path<H: Host>(host: &H, file: H::Node, fallback_with_image: bool) -> Vec<u8> {
    thumbnail_path_at(host, file, fallback_with_image, 0)
}

fn image_path_at<H: Host>(host: &H, file: H::Node, depth: usize) -> Vec<u8> {
    let mut image = host.metadata(file, Id::Image);

    if image.is_empty() {
        let path = host.file_path(file);
        let system_name = host.system_name(file);
        if is_own_picture(&path, system_name == b"pico8") {
            return host.file_path(file);
        }

        image = find_local_art(host, file, b"image");
        if image.is_empty() {
            image = find_local_art(host, file, b"");
        }
        if !image.is_empty() {
            host.set_metadata(file, Id::Image, &image);
        }

        if image.is_empty() && source_has_image_viewer(host, file) {
            if host.file_type(file) == TYPE_FOLDER && host.folder_child_count(file) > 0 {
                if let Some(child) = host.folder_first_child(file) {
                    if depth < MAX_DEPTH {
                        return image_path_at(host, child, depth + 1);
                    }
                    return Vec::new();
                }
            }
            if host.file_type(file) == TYPE_GAME {
                image = viewed_file(host, &host.file_path(file), false);
            }
        }
    }

    if image.is_empty() {
        if let Some(parent) = media_parent(host, file) {
            if depth < MAX_DEPTH {
                return image_path_at(host, parent, depth + 1);
            }
            return Vec::new();
        }
    }

    image
}

/// The image of a file, from its metadata, the files beside it, the image viewer, or its parent.
pub fn image_path<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    image_path_at(host, file, 0)
}

fn video_path_at<H: Host>(host: &H, file: H::Node, depth: usize) -> Vec<u8> {
    let mut video = host.metadata(file, Id::Video);

    if video.is_empty() {
        video = find_local_art(host, file, b"video");
        if !video.is_empty() {
            host.set_metadata(file, Id::Video, &video);
        }
    }

    if video.is_empty() && source_has_image_viewer(host, file) {
        if host.file_type(file) == TYPE_FOLDER {
            if host.folder_child_count(file) > 0 {
                if let Some(child) = host.folder_first_child(file) {
                    if depth < MAX_DEPTH {
                        return video_path_at(host, child, depth + 1);
                    }
                    return Vec::new();
                }
            }
        } else if host.file_type(file) == TYPE_GAME {
            let path = host.file_path(file);
            if path::media(&path) == Media::Video {
                return host.file_path(file);
            }
            let path = host.file_path(file);
            if path::media(&path) == Media::Audio {
                return host.file_path(file);
            }
        }
    }

    if video.is_empty() {
        if let Some(parent) = media_parent(host, file) {
            if depth < MAX_DEPTH {
                return video_path_at(host, parent, depth + 1);
            }
            return Vec::new();
        }
    }

    video
}

/// The video of a file, from its metadata, the files beside it, the image viewer, or its parent.
pub fn video_path<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    video_path_at(host, file, 0)
}

fn marquee_path_at<H: Host>(host: &H, file: H::Node, depth: usize) -> Vec<u8> {
    let mut marquee = host.metadata(file, Id::Marquee);

    if marquee.is_empty() {
        marquee = find_local_art(host, file, b"marquee");
        if !marquee.is_empty() {
            host.set_metadata(file, Id::Marquee, &marquee);
        }
    }

    if marquee.is_empty() {
        if let Some(parent) = media_parent(host, file) {
            if depth < MAX_DEPTH {
                return marquee_path_at(host, parent, depth + 1);
            }
            return Vec::new();
        }
    }

    marquee
}

/// The marquee of a file, from its metadata, the files beside it, or its parent.
pub fn marquee_path<H: Host>(host: &H, file: H::Node) -> Vec<u8> {
    marquee_path_at(host, file, 0)
}

/// Whether the file has any media: an image, a thumbnail, a video, a manual, a magazine or another file.
pub fn has_any_media<H: Host>(host: &H, file: H::Node) -> bool {
    if host.exists(&image_path(host, file))
        || host.exists(&thumbnail_path(host, file, false))
        || host.exists(&video_path(host, file))
    {
        return true;
    }

    let mut others: Vec<Vec<u8>> = Vec::new();
    for field in &metadata::FIELDS {
        if field.kind != Kind::Path
            || field.id == Id::ParentGame
            || field.id == Id::DefaultVersion
            || field.id == Id::Image
            || field.id == Id::Thumbnail
        {
            continue;
        }

        let path = host.metadata(file, field.id);
        if path.is_empty() {
            continue;
        }

        if field.id != Id::Manual && field.id != Id::Magazine {
            others.push(path);
        } else if host.exists(&path) {
            return true;
        }
    }

    let paths: Vec<&[u8]> = others.iter().map(Vec::as_slice).collect();
    has_other(&paths, |path| host.exists(path))
}

/// The pictures of a file, among its path metadata, in the order of the metadata.
pub fn file_medias<H: Host>(host: &H, file: H::Node) -> Vec<Vec<u8>> {
    let mut files: Vec<Vec<u8>> = Vec::new();
    for field in &metadata::FIELDS {
        if field.kind == Kind::Path
            && field.id != Id::Video
            && field.id != Id::Manual
            && field.id != Id::Magazine
        {
            files.push(host.metadata(file, field.id));
        }
    }

    let paths: Vec<&[u8]> = files.iter().map(Vec::as_slice).collect();
    pictures(&paths, |path| host.exists(path))
        .map(<[u8]>::to_vec)
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;
    use std::collections::{HashMap, HashSet};

    #[derive(Clone, Default)]
    struct System {
        image_viewer: bool,
        env: Option<Vec<u8>>,
    }

    #[derive(Clone, Default)]
    struct File {
        kind: u8,
        path: Vec<u8>,
        system_name: Vec<u8>,
        display_name: Vec<u8>,
        metadata: HashMap<u8, Vec<u8>>,
        source: Option<usize>,
        system: Option<usize>,
        parent: Option<usize>,
        children: Vec<usize>,
    }

    struct Model {
        systems: Vec<System>,
        files: RefCell<Vec<File>>,
        existing: HashSet<Vec<u8>>,
        resources: HashSet<Vec<u8>>,
        local_art: bool,
        draws_books: bool,
        calls: RefCell<Vec<String>>,
    }

    impl Host for Model {
        type Node = usize;

        fn local_art(&self) -> bool {
            self.local_art
        }
        fn metadata(&self, file: usize, id: Id) -> Vec<u8> {
            self.files.borrow()[file]
                .metadata
                .get(&(id as u8))
                .cloned()
                .unwrap_or_default()
        }
        fn set_metadata(&self, file: usize, id: Id, value: &[u8]) {
            self.calls.borrow_mut().push(format!("set:{id:?}"));
            self.files.borrow_mut()[file]
                .metadata
                .insert(id as u8, value.to_vec());
        }
        fn display_name(&self, file: usize) -> Vec<u8> {
            self.files.borrow()[file].display_name.clone()
        }
        fn start_path(&self, file: usize) -> Option<Vec<u8>> {
            let files = self.files.borrow();
            let system = files[file].system?;
            self.systems[system].env.clone()
        }
        fn exists(&self, path: &[u8]) -> bool {
            self.existing.contains(path)
        }
        fn file_type(&self, file: usize) -> u8 {
            self.files.borrow()[file].kind
        }
        fn file_path(&self, file: usize) -> Vec<u8> {
            self.files.borrow()[file].path.clone()
        }
        fn system_name(&self, file: usize) -> Vec<u8> {
            self.files.borrow()[file].system_name.clone()
        }
        fn system(&self, file: usize) -> Option<usize> {
            self.files.borrow()[file].system
        }
        fn has_platform_image_viewer(&self, system: usize) -> bool {
            self.systems[system].image_viewer
        }
        fn folder_child_count(&self, folder: usize) -> usize {
            self.files.borrow()[folder].children.len()
        }
        fn folder_first_child(&self, folder: usize) -> Option<usize> {
            self.files.borrow()[folder].children.first().copied()
        }
        fn source_file(&self, file: usize) -> Option<usize> {
            Some(self.files.borrow()[file].source.unwrap_or(file))
        }
        fn parent_game(&self, file: usize) -> Option<usize> {
            self.files.borrow()[file].parent
        }
        fn draws_books(&self) -> bool {
            self.draws_books
        }
        fn resource_exists(&self, picture: &[u8]) -> bool {
            self.calls
                .borrow_mut()
                .push(format!("resource:{picture:?}"));
            self.resources.contains(picture)
        }
    }

    fn model() -> Model {
        Model {
            systems: Vec::new(),
            files: RefCell::new(Vec::new()),
            existing: HashSet::new(),
            resources: HashSet::new(),
            local_art: false,
            draws_books: false,
            calls: RefCell::new(Vec::new()),
        }
    }

    fn file(path: &str) -> File {
        File {
            kind: TYPE_GAME,
            path: path.as_bytes().to_vec(),
            ..File::default()
        }
    }

    #[test]
    fn image_viewer_pictures() {
        let mut host = model();
        assert_eq!(viewed_file(&host, b"a.pdf", false).as_slice(), b"a.pdf");
        assert_eq!(viewed_file(&host, b"a.pdf", true).as_slice(), b"a.pdf");
        assert_eq!(host.calls.borrow().len(), 2);
        assert_eq!(viewed_file(&host, b"a.mp3", false).as_slice(), b"a.mp3");
        assert_eq!(viewed_file(&host, b"a.mp3", true).as_slice(), b"a.mp3");
        assert_eq!(viewed_file(&host, b"a.jpg", false).as_slice(), b"a.jpg");
        assert_eq!(host.calls.borrow().len(), 3);

        host.calls.borrow_mut().clear();
        assert_eq!(viewed_file(&host, b"a.mp3", true).as_slice(), b"a.mp3");
        assert!(host.calls.borrow().is_empty());
        assert_eq!(viewed_file(&host, b"a.jpg", false).as_slice(), b"a.jpg");
        assert!(host.calls.borrow().is_empty());

        host.resources.insert(b":/pdf.jpg".to_vec());
        assert_eq!(viewed_file(&host, b"a.pdf", false).as_slice(), b":/pdf.jpg");
        host.draws_books = true;
        assert_eq!(viewed_file(&host, b"a.pdf", false).as_slice(), b"a.pdf");

        host.resources.insert(b":/mp3.jpg".to_vec());
        assert_eq!(viewed_file(&host, b"a.ogg", false).as_slice(), b":/mp3.jpg");
    }

    #[test]
    fn fallbacks_of_the_media() {
        let mut host = model();
        host.local_art = true;
        host.systems.push(System {
            image_viewer: false,
            env: Some(b"/roms".to_vec()),
        });
        let mut game = file("/roms/a.zip");
        game.display_name = b"A game".to_vec();
        game.system = Some(0);
        host.files.borrow_mut().push(game);
        host.existing.insert(b"/roms/images/A game.png".to_vec());

        let game = 0;
        assert_eq!(
            image_path(&host, game).as_slice(),
            b"/roms/images/A game.png"
        );
        assert_eq!(
            host.metadata(game, Id::Image).as_slice(),
            b"/roms/images/A game.png"
        );
        assert_eq!(
            thumbnail_path(&host, game, true).as_slice(),
            b"/roms/images/A game.png"
        );
        // Thumbnail fallback to image does not cache it as the thumbnail.
        assert!(host.metadata(game, Id::Thumbnail).is_empty());
        assert!(has_any_media(&host, game));
        assert_eq!(
            file_medias(&host, game),
            vec![b"/roms/images/A game.png".to_vec()]
        );

        host.local_art = false;
        host.files.borrow_mut()[0].metadata.clear();
        host.existing.clear();
        host.existing.insert(b"/roms/a.png".to_vec());
        assert_eq!(video_path(&host, game).as_slice(), b"");

        host.systems[0].image_viewer = true;
        host.files.borrow_mut()[0].path = b"/roms/book.pdf".to_vec();
        host.resources.insert(b":/pdf.jpg".to_vec());
        assert_eq!(image_path(&host, game).as_slice(), b":/pdf.jpg");
        assert_eq!(thumbnail_path(&host, game, false).as_slice(), b":/pdf.jpg");
    }

    #[test]
    fn metadata_video_marquee_and_parent() {
        let mut host = model();
        host.local_art = true;
        host.systems.push(System {
            image_viewer: false,
            env: Some(b"/roms".to_vec()),
        });
        let mut child = file("/roms/child.zip");
        child.system = Some(0);
        child.display_name = b"Child".to_vec();
        child.parent = Some(1);
        host.files.borrow_mut().push(child);
        let mut parent = file("/roms/parent.zip");
        parent.system = Some(0);
        parent
            .metadata
            .insert(Id::Video as u8, b"/v/parent.mp4".to_vec());
        parent
            .metadata
            .insert(Id::Marquee as u8, b"/m/parent.png".to_vec());
        parent
            .metadata
            .insert(Id::Image as u8, b"/i/parent.png".to_vec());
        host.files.borrow_mut().push(parent);

        assert_eq!(video_path(&host, 0).as_slice(), b"/v/parent.mp4");
        assert_eq!(marquee_path(&host, 0).as_slice(), b"/m/parent.png");
        assert_eq!(image_path(&host, 0).as_slice(), b"/i/parent.png");

        host.files.borrow_mut()[0]
            .metadata
            .insert(Id::Marquee as u8, b"/m/child.png".to_vec());
        assert_eq!(marquee_path(&host, 0).as_slice(), b"/m/child.png");
        host.files.borrow_mut()[0].metadata.clear();
        host.existing
            .insert(b"/roms/images/Child-marquee.jpg".to_vec());
        assert_eq!(
            marquee_path(&host, 0).as_slice(),
            b"/roms/images/Child-marquee.jpg"
        );
        assert_eq!(
            host.metadata(0, Id::Marquee).as_slice(),
            b"/roms/images/Child-marquee.jpg"
        );
    }

    #[test]
    fn other_media_follows_the_metadata_order() {
        let mut host = model();
        host.files.borrow_mut().push(file("/roms/a.zip"));
        host.files.borrow_mut()[0]
            .metadata
            .insert(Id::Manual as u8, b"/docs/a.pdf".to_vec());
        host.files.borrow_mut()[0]
            .metadata
            .insert(Id::FanArt as u8, b"/art/a.jpg".to_vec());
        host.files.borrow_mut()[0]
            .metadata
            .insert(Id::Image as u8, b"/art/i.png".to_vec());
        host.existing.insert(b"/art/i.png".to_vec());
        assert!(has_any_media(&host, 0));

        host.existing.remove(b"/art/i.png".as_slice());
        host.existing.insert(b"/art/a.jpg".to_vec());
        assert!(!has_any_media(&host, 0));

        host.existing.insert(b"/docs/a.pdf".to_vec());
        assert!(has_any_media(&host, 0));

        host.existing.insert(b"/art/i.png".to_vec());
        let media = file_medias(&host, 0);
        assert_eq!(media, vec![b"/art/i.png".to_vec(), b"/art/a.jpg".to_vec()]);

        host.files.borrow_mut()[0]
            .metadata
            .insert(Id::Thumbnail as u8, b"/art/a.jpg".to_vec());
        let media = file_medias(&host, 0);
        assert_eq!(
            media,
            vec![
                b"/art/i.png".to_vec(),
                b"/art/a.jpg".to_vec(),
                b"/art/a.jpg".to_vec()
            ]
        );
    }

    #[test]
    fn folder_of_the_image_viewer_and_null_environment() {
        let mut host = model();
        host.local_art = true;
        host.systems.push(System {
            image_viewer: true,
            env: None,
        });
        let mut folder = file("/roms/folder");
        folder.kind = TYPE_FOLDER;
        folder.system = Some(0);
        host.files.borrow_mut().push(folder);
        let mut child = file("/roms/child.png");
        child.system = Some(0);
        host.files.borrow_mut().push(child);
        host.files.borrow_mut()[0].children.push(1);

        // A null environment is guarded after the display name, as the old dereference is undefined.
        assert_eq!(image_path(&host, 0).as_slice(), b"/roms/child.png");
        host.files.borrow_mut()[0].children.clear();
        host.files.borrow_mut()[1].metadata.clear();
        host.systems[0].image_viewer = false;
        assert!(image_path(&host, 0).is_empty());
        assert!(find_local_art(&host, 0, b"video").is_empty());
    }
}
