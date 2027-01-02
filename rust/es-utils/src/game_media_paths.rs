//! The pictures and the videos of a game: those of its fields, those that are beside its file, the game itself when it is
//! a picture, a book or a song, or else those of its parent.

use crate::game_medias::{beside, has_other, is_own_picture, pictures, viewed, Shown};
use crate::game_tree::{Id, FOLDER, GAME};
use crate::library::{Games, Services};
use crate::metadata::{Id as Field, Kind, FIELDS};
use crate::path;

/// What ES shows for a book that it cannot draw, and for a song
const BOOK: &[u8] = b":/pdf.jpg";
const SONG: &[u8] = b":/mp3.jpg";

/// A list can give parents that go round in circles.
const MAX_PARENTS: usize = 1024;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Media {
    Image,
    Thumbnail,
    /// The image stands for the thumbnail that is missing.
    ThumbnailOrImage,
    Video,
    Marquee,
}

impl<S: Services> Games<'_, S> {
    /// The path of a media, or nothing
    pub fn media(&self, game: Id, media: Media) -> Vec<u8> {
        let mut next = Some(game);
        for _ in 0..MAX_PARENTS {
            let Some(game) = next else { break };
            let found = match media {
                Media::Image => self.image(game),
                Media::Thumbnail => self.thumbnail(game, false),
                Media::ThumbnailOrImage => self.thumbnail(game, true),
                Media::Video => self.video(game),
                Media::Marquee => self.field_or_beside(game, Field::Marquee, &[b"marquee"]),
            };
            if !found.is_empty() {
                return found;
            }
            next = self.media_parent(game);
        }
        Vec::new()
    }

    /// The first file with the name of the game and one of these ends, in the folders of the medias of its system
    fn beside(&self, game: Id, ends: &[&[u8]]) -> Vec<u8> {
        if !self.services.uses_local_medias() {
            return Vec::new();
        }
        let system = self.library.system_of(self.library.source(game));
        let folder = self.library.system(system, |it| it.start_path.clone());
        let Some(folder) = folder.filter(|folder| !folder.is_empty()) else {
            return Vec::new();
        };
        let name = self.display_name(game);
        let exists = |path: &[u8]| self.services.exists(path);
        let mut found = ends.iter().map(|end| beside(&folder, &name, end, exists));
        found.find_map(|path| path).unwrap_or_default()
    }

    /// The game keeps what is found beside it.
    fn field_or_beside(&self, game: Id, field: Field, ends: &[&[u8]]) -> Vec<u8> {
        let given = self.field(game, field);
        if !given.is_empty() {
            return given;
        }
        let found = self.beside(game, ends);
        if let Some(fields) = self.library.fields(game).filter(|_| !found.is_empty()) {
            fields.set(field, &found, self.services.home());
        }
        found
    }

    fn is_viewed(&self, game: Id) -> bool {
        let system = self.library.system_of(self.library.source(game));
        self.library.system(system, |it| it.is_image_viewer) == Some(true)
    }

    /// What the image viewer shows for a file
    fn viewed(&self, file: Vec<u8>, is_thumbnail: bool) -> Vec<u8> {
        let picture = match viewed(&file, self.services.draws_books()) {
            Shown::Book => BOOK,
            Shown::Song if !is_thumbnail => SONG,
            _ => return file,
        };
        if self.services.has_resource(picture) {
            picture.to_vec()
        } else {
            file
        }
    }

    /// The media of the first game of a folder
    fn first_media(&self, folder: Id, media: Media) -> Vec<u8> {
        let first = self.library.read().tree.children(folder).next();
        first.map_or(Vec::new(), |game| self.media(game, media))
    }

    fn image(&self, game: Id) -> Vec<u8> {
        let given = self.field(game, Field::Image);
        if !given.is_empty() {
            return given;
        }
        let path = self.path(game);
        let system = self.library.system_of(self.library.source(game));
        let is_pico8 = self.library.system(system, |it| it.name == b"pico8") == Some(true);
        if is_own_picture(&path, is_pico8) {
            return path;
        }
        let found = self.field_or_beside(game, Field::Image, &[b"image", b""]);
        if !found.is_empty() || !self.is_viewed(game) {
            return found;
        }
        match self.library.kind(game) {
            FOLDER => self.first_media(game, Media::Image),
            GAME => self.viewed(path, false),
            _ => found,
        }
    }

    fn thumbnail(&self, game: Id, or_image: bool) -> Vec<u8> {
        let mut found = self.field_or_beside(game, Field::Thumbnail, &[b"thumb"]);
        if found.is_empty() && or_image {
            found = self.field(game, Field::Image);
            if found.is_empty() {
                found = self.beside(game, &[b"image", b""]);
            }
        }
        if found.is_empty() && self.library.kind(game) == GAME && self.is_viewed(game) {
            return self.viewed(self.path(game), true);
        }
        found
    }

    fn video(&self, game: Id) -> Vec<u8> {
        let found = self.field_or_beside(game, Field::Video, &[b"video"]);
        if !found.is_empty() || !self.is_viewed(game) {
            return found;
        }
        if self.library.kind(game) == FOLDER {
            return self.first_media(game, Media::Video);
        }
        let path = self.path(game);
        match path::media(&path) {
            path::Media::Video | path::Media::Audio if self.library.kind(game) == GAME => path,
            _ => found,
        }
    }

    /// The files that its fields give, without what is beside it. `leaves_out`: the fields to skip
    fn given_files(&self, game: Id, leaves_out: &[Field]) -> Vec<(Field, Vec<u8>)> {
        let state = self.library.state(game);
        let fields = FIELDS.iter().filter(|field| field.kind == Kind::Path);
        let fields = fields.filter(|field| !leaves_out.contains(&field.id));
        let given = fields.filter_map(|field| {
            let path = state.as_ref()?.whole(field.id, self.services);
            (!path.is_empty()).then_some((field.id, path))
        });
        given.collect()
    }

    /// The game has a picture, a video, or a book that explains it.
    pub fn has_medias(&self, game: Id) -> bool {
        let exists = |path: &[u8]| self.services.exists(path);
        let medias = [Media::Image, Media::Thumbnail, Media::Video];
        if medias.iter().any(|media| exists(&self.media(game, *media))) {
            return true;
        }
        let games = [Field::ParentGame, Field::DefaultVersion];
        let given = self.given_files(
            game,
            &[&games[..], &[Field::Image, Field::Thumbnail]].concat(),
        );
        let (books, others): (Vec<_>, Vec<_>) = given
            .into_iter()
            .partition(|(field, _)| matches!(field, Field::Manual | Field::Magazine));
        let others: Vec<&[u8]> = others.iter().map(|(_, path)| &path[..]).collect();
        books.iter().any(|(_, path)| exists(path)) || has_other(&others, exists)
    }

    /// The pictures that its fields give
    pub fn pictures(&self, game: Id) -> Vec<Vec<u8>> {
        let given = self.given_files(game, &[Field::Video, Field::Manual, Field::Magazine]);
        let given: Vec<&[u8]> = given.iter().map(|(_, path)| &path[..]).collect();
        let found = pictures(&given, |path| self.services.exists(path));
        found.map(<[u8]>::to_vec).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::library::tests::Shown;
    use crate::library::System;
    use std::collections::HashSet;

    fn with_files(files: &[&str]) -> Shown {
        let files: HashSet<Vec<u8>> = files.iter().map(|file| file.as_bytes().into()).collect();
        Shown {
            files,
            has_local_medias: true,
            ..Shown::default()
        }
    }

    fn viewer(shown: &Shown) -> (crate::library::SystemId, Id) {
        shown.add(System {
            name: b"imageviewer".to_vec(),
            start_path: b"/r/imageviewer".to_vec(),
            is_image_viewer: true,
            ..System::default()
        })
    }

    fn media(shown: &Shown, game: Id, media: Media) -> String {
        String::from_utf8(shown.games().media(game, media)).unwrap()
    }

    #[test]
    fn a_game_keeps_what_is_beside_it() {
        let mut shown = with_files(&[
            "/r/snes/images/a.png",
            "/r/snes/images/a-image.jpg",
            "/r/snes/videos/a.mp4",
            "/r/snes/images/b-marquee.png",
            "/r/snes/images/b-thumb.png",
        ]);
        let snes = shown.system("snes");
        let (a, b) = (shown.game(snes, "a.zip"), shown.game(snes, "b.zip"));
        shown.has_local_medias = false;
        assert_eq!(media(&shown, a, Media::Image), "");
        shown.has_local_medias = true;
        assert_eq!(media(&shown, a, Media::Thumbnail), "");
        let image = "/r/snes/images/a-image.jpg";
        assert_eq!(media(&shown, a, Media::ThumbnailOrImage), image);
        assert_eq!(shown.games().field(a, Field::Image), b"");
        assert_eq!(media(&shown, a, Media::Image), image);
        assert_eq!(shown.games().field(a, Field::Image), image.as_bytes());
        assert_eq!(media(&shown, a, Media::Video), "/r/snes/videos/a.mp4");
        assert_eq!(
            media(&shown, b, Media::Marquee),
            "/r/snes/images/b-marquee.png"
        );
        let thumbnail = "/r/snes/images/b-thumb.png";
        assert_eq!(media(&shown, b, Media::ThumbnailOrImage), thumbnail);
        assert_eq!(media(&shown, b, Media::Image), "");

        let all = shown.system("all");
        assert_eq!(media(&shown, shown.copy(all, a), Media::Image), image);
        shown.files.clear();
        shown.set(b, Field::Image, "/r/given.png");
        shown.set(b, Field::Thumbnail, "");
        assert_eq!(media(&shown, b, Media::Image), "/r/given.png");
        assert_eq!(media(&shown, b, Media::ThumbnailOrImage), "/r/given.png");
        assert_eq!(media(&shown, b, Media::Thumbnail), "");
    }

    #[test]
    fn the_parent_gives_what_is_missing() {
        let shown = with_files(&[]);
        let snes = shown.system("snes");
        let [usa, eur, jap] = ["usa.zip", "eur.zip", "jap.zip"].map(|it| shown.game(snes, it));
        shown.set(eur, Field::ParentGame, "/r/snes/usa.zip");
        shown.set(jap, Field::ParentGame, "/r/snes/eur.zip");
        shown.set(usa, Field::Marquee, "/r/usa.png");
        assert_eq!(media(&shown, eur, Media::Marquee), "/r/usa.png");
        shown.set(eur, Field::Marquee, "/r/eur.png");
        assert_eq!(media(&shown, eur, Media::Marquee), "/r/eur.png");
        assert_eq!(media(&shown, eur, Media::Video), "");
        shown.set(usa, Field::ParentGame, "/r/snes/jap.zip");
        assert_eq!(media(&shown, usa, Media::Video), "");
    }

    #[test]
    fn the_image_viewer_shows_its_files() {
        let mut shown = with_files(&[]);
        let viewer = viewer(&shown);
        let path = |name: &str| format!("/r/imageviewer/{name}");
        let [jpg, pdf, song, film] =
            ["a.jpg", "b.pdf", "c.ogg", "d.mp4"].map(|it| shown.game(viewer, it));
        assert_eq!(media(&shown, jpg, Media::Image), path("a.jpg"));
        assert_eq!(media(&shown, jpg, Media::Thumbnail), path("a.jpg"));
        assert_eq!(media(&shown, jpg, Media::Video), "");
        assert_eq!(media(&shown, song, Media::Video), path("c.ogg"));
        assert_eq!(media(&shown, film, Media::Video), path("d.mp4"));
        assert_eq!(media(&shown, song, Media::Image), path("c.ogg"));
        shown.files.extend([BOOK.into(), SONG.into()]);
        assert_eq!(media(&shown, song, Media::Image), ":/mp3.jpg");
        assert_eq!(media(&shown, song, Media::Thumbnail), path("c.ogg"));
        assert_eq!(media(&shown, pdf, Media::Thumbnail), ":/pdf.jpg");
        shown.has_books = true;
        assert_eq!(media(&shown, pdf, Media::Image), path("b.pdf"));

        let folder = |name: &[u8]| shown.entry(viewer.0, Some(viewer.1), FOLDER, name);
        let (empty, films) = (folder(b"/r/imageviewer/e"), folder(b"/r/imageviewer/f"));
        shown.entry(viewer.0, Some(films), GAME, b"/r/imageviewer/f/g.avi");
        assert_eq!(media(&shown, empty, Media::Image), "");
        assert_eq!(media(&shown, empty, Media::Video), "");
        assert_eq!(media(&shown, films, Media::Image), path("f/g.avi"));
        assert_eq!(media(&shown, films, Media::Video), path("f/g.avi"));
        assert_eq!(media(&shown, films, Media::Thumbnail), "");

        // What is given comes first
        shown.has_local_medias = true;
        shown
            .files
            .insert(b"/r/imageviewer/images/c-image.png".to_vec());
        shown.set(song, Field::Video, "/r/given.mp4");
        assert_eq!(
            media(&shown, song, Media::Image),
            path("images/c-image.png")
        );
        assert_eq!(media(&shown, song, Media::Video), "/r/given.mp4");

        let game = shown.game(shown.system("snes"), "a.mp4");
        assert_eq!(media(&shown, game, Media::Video), "");
        assert_eq!(media(&shown, game, Media::Image), "");
    }

    #[test]
    fn a_game_that_is_a_picture() {
        let shown = with_files(&[]);
        let game = shown.game(shown.system("pico8"), "a.PNG");
        assert_eq!(media(&shown, game, Media::Image), "/r/pico8/a.PNG");
        assert_eq!(media(&shown, game, Media::Thumbnail), "");
        shown.set(game, Field::Image, "/r/given.png");
        assert_eq!(media(&shown, game, Media::Image), "/r/given.png");

        // A cartridge of PICO-8 is one too
        let file = std::env::temp_dir().join(format!("es-media-{}.p8", std::process::id()));
        std::fs::write(&file, b"\x89PNG\r\n\x1a\n").unwrap();
        let path = crate::os::path_bytes(&file).into_owned();
        let image = |system: &str| {
            let (system, root) = shown.system(system);
            let game = shown.entry(system, Some(root), GAME, &path);
            shown.games().media(game, Media::Image)
        };
        let found = ["pico8", "snes"].map(image);
        std::fs::remove_file(&file).unwrap();
        assert_eq!(found, [path.clone(), Vec::new()]);
    }

    #[test]
    fn what_a_game_has() {
        let has = |field, value: &str| {
            let shown = with_files(&["/r/a.png", "/r/a.pdf", "/r/a.mp4", "/r/snes/a.zip"]);
            let game = shown.game(shown.system("snes"), "b.zip");
            shown.set(game, field, value);
            let pictures = shown.games().pictures(game).len();
            (shown.games().has_medias(game), pictures)
        };
        assert_eq!(has(Field::Image, "/r/a.png"), (true, 1));
        assert_eq!(has(Field::Image, "/r/gone.png"), (false, 0));
        assert_eq!(has(Field::Thumbnail, "/r/a.png"), (true, 1));
        assert_eq!(has(Field::Video, "/r/a.mp4"), (true, 0));
        assert_eq!(has(Field::Manual, "/r/a.pdf"), (true, 0));
        assert_eq!(has(Field::Manual, "/r/gone.pdf"), (false, 0));
        assert_eq!(has(Field::Magazine, "/r/a.png"), (true, 0));
        assert_eq!(has(Field::FanArt, "/r/a.png"), (false, 1));
        assert_eq!(has(Field::FanArt, "/r/a.pdf"), (true, 0));
        assert_eq!(has(Field::ParentGame, "/r/snes/a.zip"), (false, 0));
    }
}
