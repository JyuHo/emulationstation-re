//! The files of the games of `RomM`: downloads them, puts the medias next to them, and removes what ES leaves behind.

use crate::disk::{state, to_path};
use crate::files::read_text;
use crate::path::{extension, file_name, parent, stem};
use crate::program;
use crate::replace::{replace, Kind};
use crate::romm_account::Config;
use crate::romm_catalog::Part;
use crate::romm_catalog_state::{get_known_game, get_remote_game, register_remote, RemoteGame};
use crate::romm_config::image_media;
use crate::romm_download::{
    content_request, media_path, media_suffix_name, playlist_entries, progress_percent,
};
use crate::romm_downloaded;
use crate::romm_medias::{Media, MEDIAS};
use crate::romm_server::{Cancel, Client, Host, Level, Query, Reply};
use crate::settings_page::{tr, Label};
use crate::text::trim;
use std::ffi::OsString;
use std::path::Path;
use std::sync::atomic::Ordering::SeqCst;

/// Instead of a percentage, when a package is being installed
const INSTALLING: i32 = -2;

const CANCELLED: Label = tr("DOWNLOAD CANCELLED");
const REJECTED: Label = tr("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN");
const FAILED: Label = tr("DOWNLOAD FAILED");
const NOT_ON_ROMM: Label = tr("THIS GAME IS NOT AVAILABLE ON ROMM");
const NOT_PAIRED: Label = tr("THIS DEVICE IS NOT PAIRED WITH ROMM");
const NO_FOLDER: Label = tr("UNABLE TO CREATE FOLDER");
const FOLDER_EXISTS: Label = tr("A FOLDER WITH THIS NAME ALREADY EXISTS");
const FILE_EXISTS: Label = tr("A FILE WITH THIS NAME ALREADY EXISTS");
const NOT_INSTALLED: Label = tr("INSTALLATION FAILED");

/// Told of the percentage, and of the bytes. The percentage is negative when it is not known.
pub type Progress<'a> = &'a mut dyn FnMut(i32, i64);

/// Nothing, or what to tell the player.
type Done = Result<(), Vec<u8>>;

fn exists(path: &[u8]) -> bool {
    state(path).exists
}

fn in_folder(folder: &[u8], name: &[u8]) -> Vec<u8> {
    [folder, b"/", name].concat()
}

fn size(parts: &[Part]) -> i64 {
    parts.iter().map(|part| part.size).sum()
}

/// Where the emulators of Switch of Batocera look for the updates and the DLC of a game.
fn switch_folder(path: &[u8]) -> Vec<u8> {
    in_folder(parent(parent(path)), b"switch_update")
}

/// Downloads a game that is on the server and not on this device, with its medias.
pub fn download(host: &dyn Host, path: &[u8], cancel: Cancel, progress: Progress) -> Done {
    let stop = |label: Label| host.translate(label.text);
    let game = get_remote_game(path).ok_or_else(|| stop(NOT_ON_ROMM))?;
    let config = Config::load(host);
    if !config.is_paired() {
        return Err(stop(NOT_PAIRED));
    }
    let folder = parent(path);
    if host.disk().create_folder(folder).is_err() {
        return Err([&stop(NO_FOLDER)[..], b" ", folder].concat());
    }

    let mut download = Download {
        host,
        client: config.client(host),
        game: &game,
        path,
        cancel,
        progress,
    };
    match &game.kind[..] {
        b"psn" if host.has_packages() => download.package()?,
        b"loose" => download.list_of_games()?,
        b"" | b"ps3addons" | b"switchaddons" => download.file()?,
        _ => download.files()?,
    }
    if !exists(path) {
        return Err(stop(FAILED));
    }
    if host.has_packages() && !download.is_cancelled() {
        match &game.kind[..] {
            b"ps3addons" => download.ps3_addons(),
            b"switchaddons" => download.switch_addons(),
            _ => {}
        }
    }
    download.medias(&config);
    Ok(())
}

struct Download<'a> {
    host: &'a dyn Host,
    client: Client<'a>,
    game: &'a RemoteGame,
    /// The file of the game for ES
    path: &'a [u8],
    cancel: Cancel<'a>,
    progress: Progress<'a>,
}

impl Download<'_> {
    fn is_cancelled(&self) -> bool {
        self.cancel.is_some_and(|cancel| cancel.load(SeqCst))
    }

    fn log(&self, level: Level, pieces: &[&[u8]]) {
        self.host.log(level, &pieces.concat());
    }

    /// What to tell the player, with what it is about.
    fn stop(&self, label: Label, about: &[u8]) -> Vec<u8> {
        [&self.host.translate(label.text)[..], b"\n", about].concat()
    }

    fn failure(&self, reply: &Reply) -> Vec<u8> {
        if reply.is_cancelled {
            self.host.translate(CANCELLED.text)
        } else if reply.is_unauthorized() {
            self.host.translate(REJECTED.text)
        } else {
            self.stop(FAILED, &reply.detail())
        }
    }

    /// One of the files of the game. The progress is told with the sizes of the ones before it and of all of them.
    fn fetch(&mut self, part: &Part, file: &[u8], sizes: Option<(i64, i64)>) -> Result<(), Reply> {
        let _ = self.host.disk().create_folder(parent(file));
        // a game of a list has its own number
        let rom = if part.rom_id > 0 && self.game.kind == b"loose" {
            part.rom_id
        } else {
            self.game.rom_id
        };
        let progress = &mut self.progress;
        let mut follow = |_, bytes| {
            if let Some((done, total)) = sizes {
                progress(progress_percent(done + bytes, total), done + bytes);
            }
        };
        let path = content_request(rom, file_name(&part.path), part.id);
        let query = Query {
            path: &path,
            file,
            ..Query::default()
        };
        let reply = self.client.ask(&query, self.cancel, Some(&mut follow));
        self.host.disk().forget(file);
        if reply.is_ok() && exists(file) {
            Ok(())
        } else {
            Err(reply)
        }
    }

    /// All the files of the game, in a folder.
    fn fetch_all(&mut self, folder: &[u8]) -> Result<(), Reply> {
        let total = size(&self.game.parts);
        let mut done = 0;
        for part in &self.game.parts {
            self.fetch(part, &in_folder(folder, &part.path), Some((done, total)))?;
            done += part.size;
        }
        Ok(())
    }

    /// The file that the game is, or that lists its other ones.
    fn fetch_game(&mut self, has_progress: bool) -> Done {
        let path = content_request(self.game.rom_id, &self.game.file_name, self.game.file_id);
        let query = Query {
            path: &path,
            file: self.path,
            ..Query::default()
        };
        let progress = &mut self.progress;
        let mut follow = |percent, bytes| {
            if has_progress {
                progress(percent, bytes);
            }
        };
        let reply = self.client.ask(&query, self.cancel, Some(&mut follow));
        self.host.disk().forget(self.path);
        if reply.is_ok() {
            Ok(())
        } else {
            Err(self.failure(&reply))
        }
    }

    fn file(&mut self) -> Done {
        let start = format!("RomM: downloading rom {} to ", self.game.rom_id);
        self.log(Level::Info, &[start.as_bytes(), self.path]);
        self.fetch_game(true)
    }

    /// A game of several files. They wait in a folder until all of them are there: a download that stops leaves nothing.
    fn files(&mut self) -> Done {
        let system = parent(self.path);
        let target = in_folder(system, &self.game.folder_name);
        // never into a folder of the player, nor over the files of one
        if exists(&target) {
            return Err(self.stop(FOLDER_EXISTS, &target));
        }
        let parts = &self.game.parts;
        if self.game.kind_is(b"sheet") {
            let is_there = |part: &&Part| exists(&in_folder(system, &part.path));
            if let Some(part) = parts.iter().find(is_there) {
                return Err(self.stop(FILE_EXISTS, &part.path));
            }
        }

        let disk = self.host.disk();
        let waiting = [&target[..], b".rommpart"].concat();
        disk.remove_all(&waiting); // left by a download that was interrupted
        let start = format!("RomM: downloading rom {} ", self.game.rom_id);
        let count = format!("({} files) to ", parts.len());
        self.log(
            Level::Info,
            &[start.as_bytes(), count.as_bytes(), &target[..]],
        );
        let result = self
            .fetch_all(&waiting)
            .map_err(|reply| self.failure(&reply))
            .and_then(|()| self.show(&waiting, &target));
        disk.remove_all(&waiting);
        result
    }

    /// Puts the files of the game where ES finds them, and last the one that shows the game.
    fn show(&self, waiting: &[u8], target: &[u8]) -> Done {
        let disk = self.host.disk();
        let system = parent(self.path);
        let game = self.game;
        if game.kind_is(b"sheet") {
            let sheet = file_name(self.path);
            let (sheets, tracks): (Vec<_>, Vec<_>) =
                game.parts.iter().partition(|part| part.path == sheet);
            for part in tracks.into_iter().chain(sheets) {
                let file = in_folder(system, &part.path);
                let _ = disk.create_folder(parent(&file));
                let _ = disk.rename(&in_folder(waiting, &part.path), &file, false);
                if !exists(&file) {
                    return Err(self.stop(FAILED, &file));
                }
            }
            return Ok(());
        }

        let playlist = game.kind_is(b"m3u").then(|| self.playlist(waiting));
        let _ = disk.rename(waiting, target, false);
        if !state(target).is_folder {
            return Err(self.stop(FAILED, target));
        }
        if let Some(text) = playlist {
            let is_written = replace(to_path(self.path), &text, Kind::Usual).is_ok();
            disk.forget(self.path);
            if !is_written {
                return Err(self.stop(FAILED, self.path));
            }
        }
        Ok(())
    }

    /// The playlist that shows the game, next to its folder. The one of the game itself is not kept in this folder: ES
    /// would show a second game.
    fn playlist(&self, waiting: &[u8]) -> Vec<u8> {
        let game = self.game;
        let mut entries = Vec::new();
        if let Some(own) = game.playlist_part() {
            let file = in_folder(waiting, own);
            entries = playlist_entries(&read_text(to_path(&file)), &game.folder_name, own);
            let _ = self.host.disk().remove(&file);
        }
        if entries.is_empty() {
            let discs = game.discs.iter();
            entries.extend(discs.map(|disc| in_folder(&game.folder_name, disc)));
        }
        entries
            .iter()
            .flat_map(|entry| [entry, &b"\n"[..]].concat())
            .collect()
    }

    /// A playlist of games that `RomM` also has apart. They go next to it, and the ones that are there are kept.
    fn list_of_games(&mut self) -> Done {
        let system = parent(self.path);
        let game = self.game;
        let count = format!(" ({} games) to ", game.parts.len());
        self.log(
            Level::Info,
            &[
                b"RomM: downloading playlist ",
                &game.file_name,
                count.as_bytes(),
                system,
            ],
        );
        let mut new_files = Vec::new();
        let result = self.list_files(system, &mut new_files);
        if result.is_err() {
            for file in new_files {
                let _ = self.host.disk().remove(&file);
            }
        }
        result
    }

    fn list_files(&mut self, system: &[u8], new_files: &mut Vec<Vec<u8>>) -> Done {
        let total = size(&self.game.parts);
        let mut done = 0;
        for part in &self.game.parts {
            let file = in_folder(system, file_name(&part.path));
            if !exists(&file) {
                self.fetch(part, &file, Some((done, total)))
                    .map_err(|reply| self.failure(&reply))?;
                new_files.push(file);
            }
            done += part.size;
        }
        self.fetch_game(false)
    }

    /// An empty folder next to the game, for what must be installed.
    fn package_folder(&self, end: &[u8]) -> Vec<u8> {
        let name = [stem(self.path), end].concat();
        let folder = in_folder(parent(self.path), &name);
        let disk = self.host.disk();
        disk.remove_all(&folder);
        let _ = disk.create_folder(&folder);
        folder
    }

    /// A game of the PS3 store: the installer puts it in the emulator, and writes the file that ES shows.
    fn package(&mut self) -> Done {
        let folder = self.package_folder(b".rommpart");
        let result = self.fetch_all(&folder);
        let result = result.map_err(|reply| self.failure(&reply)).and_then(|()| {
            (self.progress)(INSTALLING, size(&self.game.parts));
            let (is_done, output) = install(self.host, &[b"install", &folder, self.path]);
            let name = self.host.ps3_installer().as_bytes();
            self.log(
                Level::Info,
                &[b"RomM: ", name, b" ", self.path, b": ", &output],
            );
            if is_done && exists(self.path) {
                return Ok(());
            }
            let last = output.rsplit(|byte| *byte == b'\n').next();
            Err(self.stop(NOT_INSTALLED, last.unwrap_or_default()))
        });
        if result.is_err() {
            self.host.disk().remove_all(&folder);
        }
        result
    }

    /// The updates and the DLC of a PS3 game. It can be played without them.
    fn ps3_addons(&mut self) {
        let folder = self.package_folder(b".rommaddons");
        for part in &self.game.parts {
            if let Err(reply) = self.fetch(part, &in_folder(&folder, &part.path), None) {
                self.tell_missing(part, &reply);
                self.host.disk().remove_all(&folder);
                return;
            }
        }
        (self.progress)(INSTALLING, 0);
        let (is_done, output) = install(self.host, &[b"install-addons", &folder]);
        let level = if is_done { Level::Info } else { Level::Warning };
        let start = format!("RomM: {} install-addons ", self.host.ps3_installer());
        self.log(level, &[start.as_bytes(), self.path, b": ", &output]);
        self.host.disk().remove_all(&folder);
    }

    /// The updates and the DLC of a Switch game, where its emulators look for them. It can be played without them.
    fn switch_addons(&mut self) {
        let folder = switch_folder(self.path);
        let mut done = self.game.size - size(&self.game.parts);
        for part in &self.game.parts {
            let file = in_folder(&folder, &part.path);
            if !exists(&file) {
                if let Err(reply) = self.fetch(part, &file, Some((done, self.game.size))) {
                    self.tell_missing(part, &reply);
                    if reply.is_cancelled {
                        return;
                    }
                }
            }
            done += part.size;
        }
    }

    fn tell_missing(&self, part: &Part, reply: &Reply) {
        self.log(
            Level::Warning,
            &[
                b"RomM: ",
                &part.path,
                b" not downloaded for ",
                self.path,
                b" : ",
                &reply.detail(),
            ],
        );
    }

    /// The medias that the player wants with a game. They go in the cache: `place_medias` moves them.
    fn medias(&self, config: &Config) {
        let cache = config.cache_folder(self.host);
        let game = self.game;
        for (place, media) in MEDIAS.iter().enumerate() {
            let name = &game.media_file[place];
            if name.is_empty() || !config.fetches_with_rom(media.media) {
                continue;
            }
            let folder = in_folder(&cache, media.folder.as_bytes());
            let file = in_folder(&folder, name);
            if exists(&file) {
                continue;
            }
            if self.is_cancelled() {
                return;
            }
            let _ = self.host.disk().create_folder(&folder);
            let query = Query {
                path: &media_path(&game.media_url[place]),
                file: &file,
                ..Query::default()
            };
            let reply = self.client.ask(&query, self.cancel, None);
            if !reply.is_ok() && !reply.is_cancelled {
                let what = format!("{} not downloaded for rom {}", media.key, game.rom_id);
                let detail = reply.detail();
                self.log(
                    Level::Warning,
                    &[b"RomM: ", what.as_bytes(), b" : ", &detail],
                );
            }
        }
    }
}

/// Runs the installer of the PS3 games. Gives whether it succeeded, and what it wrote.
fn install(host: &dyn Host, arguments: &[&[u8]]) -> (bool, Vec<u8>) {
    let arguments: Vec<OsString> = arguments
        .iter()
        .map(|argument| to_path(argument).into())
        .collect();
    let mut output = Vec::new();
    let installer = Path::new(host.ps3_installer());
    let code = program::run(installer, &arguments, true, |line| {
        output.extend_from_slice(line);
        output.push(b'\n');
    });
    (code == Some(0), trim(&output).to_vec())
}

/// The name of a media next to a game, from the media and its extension. Nothing is for the image that ES shows.
pub type SaveAs<'a> = &'a dyn Fn(Option<usize>, &[u8]) -> Vec<u8>;
/// Keeps the file of a media in the metadata of a game.
pub type Keep<'a> = &'a mut dyn FnMut(Option<usize>, &[u8]);

/// Moves the medias of a game from the cache to the folders where the scraper of ES puts them.
pub fn place_medias(host: &dyn Host, path: &[u8], save_as: SaveAs, keep: Keep) {
    let Some(game) = get_known_game(path) else {
        return;
    };
    let config = Config::load(host);
    let disk = host.disk();
    let cache = config.cache_folder(host);
    let cached = |media: usize| {
        let name = &game.media_file[media];
        let folder = in_folder(&cache, MEDIAS[media].folder.as_bytes());
        let file = in_folder(&folder, name);
        (!name.is_empty() && exists(&file)).then_some(file)
    };
    let image = image_media(&config.image);
    let has_large_cover = cached(Media::CoverLarge as usize).is_some();
    let mut shown = None;
    for (place, media) in MEDIAS.iter().enumerate() {
        let Some(file) = cached(place) else {
            continue;
        };
        if media.media == Media::Cover && has_large_cover {
            let _ = disk.remove(&file);
            continue;
        }
        let is_large_cover = media.media == Media::CoverLarge;
        let field = (!is_large_cover).then_some(place);
        let extension = extension(&file, true);
        let mut target = save_as(field, extension);
        if !media.suffix.is_empty() {
            target = media_suffix_name(&target, media.suffix.as_bytes(), extension);
        }
        let _ = disk.create_folder(parent(&target));
        // a copy for another disk
        if disk.rename(&file, &target, true).is_err() {
            if disk.copy(&file, &target).is_err() {
                continue;
            }
            let _ = disk.remove(&file);
        }
        if !media.is_image_only || is_large_cover {
            keep(field, &target);
        }
        if image == Some(media.media) {
            shown = Some(target);
        }
    }
    if let Some(shown) = shown {
        keep(None, &shown);
    }
}

fn record(host: &dyn Host, path: &[u8], is_downloaded: bool) {
    let list = in_folder(&host.folder(), b"downloaded.txt");
    romm_downloaded::record(to_path(&list), path, is_downloaded);
}

/// Keeps that a game comes from `RomM`.
pub fn tell_downloaded(host: &dyn Host, path: &[u8]) {
    record(host, path, true);
}

/// Before ES removes the files of a game: removes the ones that it does not find, as it reads the lists of files once
/// they are gone.
pub fn before_removal(host: &dyn Host, path: &[u8]) {
    let Some(game) = get_known_game(path).filter(|_| exists(path)) else {
        return;
    };
    let remove_in = |folder: &[u8]| {
        for part in &game.parts {
            if part.path != file_name(path) {
                let _ = host.disk().remove(&in_folder(folder, &part.path));
            }
        }
    };
    match &game.kind[..] {
        b"sheet" => remove_in(parent(path)),
        b"switchaddons" if host.has_packages() => remove_in(&switch_folder(path)),
        b"psn" if host.has_packages() => {
            let (_, output) = install(host, &[b"uninstall", path]);
            let start = format!("RomM: {} uninstall ", host.ps3_installer());
            let line = [start.as_bytes(), path, b": ", &output[..]].concat();
            host.log(Level::Info, &line);
        }
        _ => {}
    }
}

/// Once ES removed the files of a game: the lists offer to download it again. False if it is not a game of `RomM`, or if
/// its file is still there.
pub fn after_removal(host: &dyn Host, path: &[u8]) -> bool {
    let Some(game) = get_known_game(path).filter(|_| !exists(path)) else {
        return false;
    };
    let disk = host.disk();
    let system = parent(path);
    if game.kind_is(b"m3u") && !game.folder_name.is_empty() {
        disk.remove_all(&in_folder(system, &game.folder_name)); // a download would refuse to write in it
    }
    if game.kind_is(b"loose") {
        for part in &game.parts {
            let _ = disk.remove(&in_folder(system, file_name(&part.path)));
        }
    }
    register_remote(path, game);
    record(host, path, false);
    let end = b" deleted from the device, offered for download again";
    host.log(Level::Info, &[b"RomM: ", path, end].concat());
    true
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_catalog_state::{begin, set_known, test_lock};
    use crate::romm_server::fake::FakeHost;
    use std::fs;
    use std::sync::atomic::AtomicBool;

    fn part(id: i32, path: &str, size: i64) -> Part {
        Part {
            id,
            path: path.into(),
            size,
            rom_id: 0,
        }
    }

    /// A game of the server, and its path
    fn game(host: &FakeHost, file: &str, kind: &str, parts: Vec<Part>) -> Vec<u8> {
        begin();
        let path = host.path(file);
        let mut game = RemoteGame {
            rom_id: 7,
            file_id: 9,
            size: 100,
            file_name: file_name(file.as_bytes()).to_vec(),
            kind: kind.into(),
            folder_name: b"Game".to_vec(),
            discs: vec![b"a.cue".to_vec(), b"b.cue".to_vec()],
            parts,
            ..RemoteGame::default()
        };
        if kind.is_empty() {
            game.media_url[0] = b"7/small.png".to_vec();
            game.media_file[0] = b"7.png".to_vec();
        }
        register_remote(&path, game.clone());
        set_known(&path, game, 7);
        path
    }

    /// Downloads a game, and gives what it told: the error, or the last progress.
    fn get(host: &FakeHost, path: &[u8]) -> String {
        let mut told = (0, 0);
        let mut progress = |percent, bytes| told = (percent, bytes);
        let result = download(host, path, None, &mut progress);
        assert!(host.answers.lock().unwrap().is_empty());
        match result {
            Ok(()) => format!("{told:?}"),
            Err(error) => String::from_utf8(error)
                .unwrap()
                .replace(&format!("{}/", host.folder.display()), ""),
        }
    }

    /// An answer that tells its progress once
    fn slow(host: &FakeHost, body: &str) {
        host.answer(200, body);
        let mut answers = host.answers.lock().unwrap();
        answers.back_mut().unwrap().positions = vec![4];
    }

    #[test]
    fn one_file_with_its_medias() {
        let _lock = test_lock();
        let host = FakeHost::paired("game-file", &[("romm.withrom.cover", "1")]);
        let path = game(&host, "roms/snes/Game.sfc", "", Vec::new());
        slow(&host, "rom");
        host.answer(404, "gone");
        assert_eq!(get(&host, &path), "(50, 4)");
        let cover = "/assets/romm/resources/7/small.png";
        assert_eq!(
            host.asked(),
            ["/api/roms/7/content/Game.sfc?file_ids=9", cover]
        );
        let lines = FakeHost::taken(&host.lines);
        let line = "Warning RomM: cover not downloaded for rom 7 : gone";
        assert!(lines.iter().any(|found| found == line), "{lines:?}");

        // the medias that are in the cache are kept
        host.answer(200, "rom");
        host.answer(200, "cover");
        assert_eq!(get(&host, &path), "(0, 0)");
        host.answer(200, "rom");
        assert_eq!(get(&host, &path), "(0, 0)");
        assert_eq!(host.files("roms"), ["roms/snes/Game.sfc: rom"]);

        // they go next to the game
        let mut kept = Vec::new();
        let save_as = |media: Option<usize>, extension: &[u8]| {
            let name = format!("images/Game-{media:?}");
            [&host.path(&name)[..], extension].concat()
        };
        place_medias(&host, &path, &save_as, &mut |media, _| kept.push(media));
        assert_eq!(kept, [Some(0)]);
        assert_eq!(host.files("images"), ["images/Game-Some(0).png: cover"]);
        assert!(host.files("cache").is_empty());
        place_medias(&host, b"/unknown", &save_as, &mut |_, _| panic!());
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn the_large_cover_and_the_image() {
        let _lock = test_lock();
        let host = FakeHost::paired("game-medias", &[("romm.image", "mix")]);
        let path = host.path("roms/Game.sfc");
        begin();
        let mut game = RemoteGame::default();
        let cache = Config::load(&host).cache_folder(&host);
        for (media, name) in [
            (Media::Cover, "small.png"),
            (Media::CoverLarge, "large.jpg"),
            (Media::Mix, "mix.png"),
            (Media::MixV2, "mix2.png"),
            (Media::Manual, "not there.pdf"),
        ] {
            game.media_file[media as usize] = name.into();
            if media != Media::Manual {
                let folder = in_folder(&cache, MEDIAS[media as usize].folder.as_bytes());
                fs::create_dir_all(to_path(&folder)).unwrap();
                fs::write(to_path(&in_folder(&folder, name.as_bytes())), name).unwrap();
            }
        }
        set_known(&path, game, 7);
        let mut kept = Vec::new();
        let save_as = |media: Option<usize>, extension: &[u8]| {
            let name = media.map_or("image".into(), |media| media.to_string());
            [&host.path(&format!("images/Game-{name}"))[..], extension].concat()
        };
        place_medias(&host, &path, &save_as, &mut |media, file| {
            kept.push((media, String::from_utf8(file_name(file).to_vec()).unwrap()));
        });
        let mix = Media::Mix as usize;
        let mix_name = kept.iter().find(|(media, _)| *media == Some(mix));
        let mix_name = mix_name.unwrap().1.clone();
        assert_eq!(kept.last(), Some(&(None, mix_name)), "the chosen image");
        assert!(kept.contains(&(None, "Game-image.jpg".into())), "{kept:?}");
        assert!(kept.iter().all(|(media, _)| *media != Some(0)));
        assert!(host.files("cache").is_empty(), "the small cover is removed");
        assert_eq!(host.files("images").len(), 3);
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn several_files() {
        let _lock = test_lock();
        let host = FakeHost::paired("game-files", &[]);
        let mut parts = vec![part(1, "a.cue", 10), part(2, "data/b.bin", 10)];
        parts[1].rom_id = 8;
        let path = game(&host, "roms/Game.m3u", "m3u", parts.clone());
        host.write("roms/Game.rommpart/old", "an interrupted download");
        host.answer(200, "a");
        slow(&host, "b");
        assert_eq!(get(&host, &path), "(70, 14)");
        assert_eq!(
            host.asked(),
            [
                "/api/roms/7/content/a.cue?file_ids=1",
                "/api/roms/7/content/b.bin?file_ids=2",
            ]
        );
        assert_eq!(
            host.files("roms"),
            [
                "roms/Game.m3u: Game/a.cue\nGame/b.cue\n",
                "roms/Game/a.cue: a",
                "roms/Game/data/b.bin: b",
            ]
        );
        assert_eq!(
            get(&host, &path),
            "a folder with this name already exists\nroms/Game"
        );

        // it is offered again once ES removed it, with its folder
        before_removal(&host, &path);
        assert!(!after_removal(&host, &path), "its file is there");
        tell_downloaded(&host, &path);
        fs::remove_file(to_path(&path)).unwrap();
        assert!(after_removal(&host, &path));
        assert!(host.files("roms").is_empty());
        assert_eq!(fs::read(host.folder.join("downloaded.txt")).unwrap(), b"");
        assert!(!after_removal(&host, b"/unknown"));

        // one that stops leaves nothing
        host.answer(200, "a");
        host.answer(403, "");
        assert_eq!(
            get(&host, &path),
            "authorization rejected, pair this device again"
        );
        assert!(!host.folder.join("roms/Game.rommpart").exists());

        // its own playlist
        parts.push(part(3, "data/own.m3u", 1));
        let path = game(&host, "roms/Game.m3u", "m3u", parts);
        host.answer(200, "a");
        host.answer(200, "b");
        host.answer(200, "b.bin\n");
        get(&host, &path);
        assert_eq!(
            host.files("roms"),
            [
                "roms/Game.m3u: Game/data/b.bin\n",
                "roms/Game/a.cue: a",
                "roms/Game/data/b.bin: b",
            ]
        );
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn a_sheet_and_its_tracks() {
        let _lock = test_lock();
        let host = FakeHost::paired("game-sheet", &[]);
        let parts = vec![part(1, "Game.cue", 1), part(2, "Game.bin", 1)];
        let path = game(&host, "roms/Game.cue", "sheet", parts);
        host.write("roms/Game.bin", "of the player");
        assert_eq!(
            get(&host, &path),
            "a file with this name already exists\nGame.bin"
        );
        fs::remove_file(host.folder.join("roms/Game.bin")).unwrap();
        host.answer(200, "sheet");
        host.answer(200, "track");
        assert_eq!(get(&host, &path), "(0, 0)");
        assert_eq!(
            host.files("roms"),
            ["roms/Game.bin: track", "roms/Game.cue: sheet"]
        );
        before_removal(&host, &path);
        assert_eq!(host.files("roms"), ["roms/Game.cue: sheet"]);
        fs::remove_file(to_path(&path)).unwrap();
        before_removal(&host, &path);

        // a track that cannot be written
        host.write("roms/Game.bin/a file", "");
        fs::rename(
            host.folder.join("roms/Game.bin"),
            host.folder.join("roms/Game.rommpart"),
        )
        .unwrap();
        host.answer(200, "sheet");
        host.answer(500, "broken");
        assert_eq!(get(&host, &path), "download failed\nbroken");
        assert!(host.files("roms").is_empty());
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn a_playlist_of_games() {
        let _lock = test_lock();
        let host = FakeHost::paired("game-list", &[]);
        let mut parts = vec![part(1, "x/a.chd", 10), part(2, "b.chd", 10)];
        parts[1].rom_id = 8;
        let path = game(&host, "roms/List.m3u", "loose", parts);
        host.write("roms/a.chd", "here");
        slow(&host, "b");
        host.answer(500, "");
        assert!(get(&host, &path).starts_with("download failed\n"));
        assert_eq!(host.files("roms"), ["roms/a.chd: here"]);
        assert_eq!(
            host.asked(),
            [
                "/api/roms/8/content/b.chd?file_ids=2",
                "/api/roms/7/content/List.m3u?file_ids=9",
            ]
        );
        slow(&host, "b");
        host.answer(200, "a.chd\nb.chd");
        assert_eq!(get(&host, &path), "(70, 14)");
        assert_eq!(host.files("roms").len(), 3);
        fs::remove_file(to_path(&path)).unwrap();
        assert!(after_removal(&host, &path));
        assert!(host.files("roms").is_empty());
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn what_stops_it() {
        let _lock = test_lock();
        let host = FakeHost::paired("game-stops", &[]);
        let path = game(&host, "a file/Game.sfc", "", Vec::new());
        assert_eq!(
            get(&host, b"/unknown"),
            "this game is not available on romm"
        );
        let folder = host.path("a file");
        fs::write(to_path(&folder), "").unwrap();
        let inside = host.path("a file/deeper/Game.sfc");
        register_remote(&inside, RemoteGame::default());
        assert_eq!(get(&host, &inside), "unable to create folder a file/deeper");
        host.answer(200, "not written");
        assert_eq!(get(&host, &path), "download failed");

        let cancel = AtomicBool::new(true);
        slow(&host, "");
        let stopped = download(&host, &path, Some(&cancel), &mut |_, _| ());
        assert_eq!(stopped, Err(b"download cancelled".to_vec()));
        fs::remove_file(host.folder.join("credentials.json")).unwrap();
        assert_eq!(get(&host, &path), "this device is not paired with romm");
        fs::remove_dir_all(&host.folder).unwrap();
    }

    /// As on Batocera. The installer writes what it was asked, then does it.
    #[cfg(unix)]
    #[test]
    fn packages() {
        let _lock = test_lock();
        let mut host = FakeHost::paired("game-packages", &[]);
        host.write(
            "installer",
            "#!/bin/sh\necho \"$1\" >> \"$(dirname \"$0\")/calls\"\n\
            [ \"$1\" = install ] && cat \"$2/Game.pkg\" > \"$3\" && rm -r \"$2\"\necho start\necho the end >&2\n\
            [ \"$1\" != install ] || ! grep -q bad \"$3\"\n",
        );
        let installer = host.folder.join("installer");
        crate::os::make_executable(&installer).unwrap();
        host.installer = Some(installer.to_str().unwrap().into());

        let path = game(
            &host,
            "roms/ps3/Game.psn",
            "psn",
            vec![part(1, "Game.pkg", 8)],
        );
        slow(&host, "package");
        assert_eq!(get(&host, &path), "(-2, 8)");
        assert_eq!(host.files("roms"), ["roms/ps3/Game.psn: package"]);
        before_removal(&host, &path);
        host.answer(200, "bad");
        assert!(get(&host, &path).starts_with("installation failed\n"));
        host.answer(500, "no");
        assert_eq!(get(&host, &path), "download failed\nno");
        assert!(!host.folder.join("roms/ps3/Game.rommpart").exists());

        // a game can be played without its add-ons
        let parts = vec![part(1, "a.pkg", 30), part(2, "dlc/b.pkg", 20)];
        let path = game(&host, "roms/ps3/Disc.iso", "ps3addons", parts.clone());
        host.answer(200, "disc");
        host.answer(200, "a");
        slow(&host, "b");
        assert_eq!(get(&host, &path), "(-2, 0)");
        host.answer(200, "disc");
        host.answer(500, "no");
        assert_eq!(get(&host, &path), "(0, 0)");
        assert!(!host.folder.join("roms/ps3/Disc.rommaddons").exists());
        let calls = fs::read_to_string(host.folder.join("calls")).unwrap();
        assert_eq!(calls, "install\nuninstall\ninstall\ninstall-addons\n");

        let path = game(&host, "roms/switch/Game.nsp", "switchaddons", parts);
        host.write("roms/switch_update/a.pkg", "here");
        host.answer(200, "game");
        slow(&host, "b");
        assert_eq!(get(&host, &path), "(84, 84)");
        let updates = host.files("roms/switch_update");
        assert_eq!(
            updates,
            [
                "roms/switch_update/a.pkg: here",
                "roms/switch_update/dlc/b.pkg: b"
            ]
        );
        before_removal(&host, &path);
        assert!(host.files("roms/switch_update").is_empty());
        fs::remove_dir_all(&host.folder).unwrap();
    }
}
