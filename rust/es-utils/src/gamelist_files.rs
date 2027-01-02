//! The `gamelist.xml` of a system on the disk. ES writes it when it stops: until then each game that changes has a
//! recovery file of its own, that is read at the next start if ES did not stop as it should.

use crate::change::Changer;
use crate::disk::{state, to_path, walk};
use crate::files;
use crate::gamelist::{self, Files, Game};
use crate::gamelist_load::{self, Games, Source};
use crate::host::Level::{self, Error, Info, Warning};
use crate::numbers::integer;
use crate::path::{extension, is_absolute, parent};
use crate::replace::{replace, Kind};
use crate::system_paths::gamelist_path;
use crate::xml;
use crate::xml_tree::Tree;
use std::collections::HashSet;

pub struct System<'a> {
    pub name: &'a [u8],
    /// The folder of its games, as `es_systems.cfg` gives it
    pub folder: &'a [u8],
    /// The same one, as the tree of the games has it
    pub root: &'a [u8],
    /// Where ES keeps its data
    pub data: &'a [u8],
}

/// The lists of a system, and how to reach them
pub struct Lists<'a, H> {
    pub system: System<'a>,
    pub host: &'a H,
    pub disk: Changer<'a>,
}

/// What a list had, until its first error
struct Read {
    tree: Tree,
    /// The element `gameList`, or 0
    list: u32,
    error: Option<xml::Error>,
}

impl Read {
    fn new((tree, error): (Tree, Option<xml::Error>)) -> Self {
        let list = tree.child(0, b"gameList");
        Self { tree, list, error }
    }
}

/// Asks the disk, not the cache: another program can write a list while ES runs, and ES would then lose its games.
fn has(path: &[u8]) -> bool {
    state(path).exists
}

impl<H: Files> Lists<'_, H> {
    fn log(&self, level: Level, line: &[&[u8]]) {
        self.host.log(level, &line.concat());
    }

    /// In the folder of the games, unless only the data of ES has one
    fn path(&self) -> Vec<u8> {
        let System {
            name, root, data, ..
        } = self.system;
        let path = |in_root, in_data| gamelist_path(root, name, data, in_root, in_data);
        let in_root = has(&path(true, false));
        path(in_root, has(&path(false, true)))
    }

    fn recovery_folder(&self) -> Vec<u8> {
        gamelist::recovery_folder(self.system.data, self.system.name)
    }

    /// `path`: the one of the game
    fn recovery_file(&self, path: &[u8]) -> Vec<u8> {
        let file = gamelist::recovery_relative(path, self.system.root, self.host.home());
        let file = if is_absolute(&file) {
            file
        } else {
            [&self.recovery_folder(), &b"/"[..], &file].concat()
        };
        self.host.canonical(&file, b"")
    }

    fn forget_recovery(&self) {
        self.disk.remove_all(&self.recovery_folder());
    }

    fn save(&self, tree: &Tree, path: &[u8], kind: Kind) -> bool {
        let is_saved = replace(to_path(path), &tree.to_xml(b"\t"), kind).is_ok();
        self.disk.forget(path);
        is_saved
    }

    /// Tells what is wrong in a list, if something is. `start`: of the lines of the log
    fn check(&self, read: &Read, path: &[u8], start: &str) -> bool {
        let start = start.as_bytes();
        if let Some(error) = read.error {
            let error = error.to_string();
            let line = [
                start,
                b"Error parsing XML file \"",
                path,
                b"\"!\n\t",
                error.as_bytes(),
            ];
            self.log(Error, &line);
        }
        if read.list == 0 {
            let what = b"Could not find <gameList> node in gamelist \"";
            self.log(Error, &[start, what, path, b"\"!"]);
        }
        read.error.is_none() && read.list != 0
    }

    /// `size`: of the list of the system, for a recovery file. It is only right for the list that ES had when it was written.
    fn load<G: Games>(
        &self,
        read: &Read,
        path: &[u8],
        source: Source,
        size: Option<u64>,
        (root, games): (G::Item, &mut G),
    ) {
        if !self.check(read, path, "") {
            return;
        }
        if let Some(size) = size {
            let parent = read.tree.attribute(read.list, b"parentHash");
            let parent = integer(parent.unwrap_or_default(), 0, u32::MAX.into());
            if u64::try_from(parent) != Ok(size) {
                self.log(Warning, &[b"gamelist size don't match !"]);
                return;
            }
        }
        let root = (root, self.system.root);
        gamelist_load::load(&read.tree, read.list, root, source, size.is_some(), games);
    }

    /// Reads the games of the system, then the ones that changed since. Gives the size of the list.
    pub fn read<G: Games>(&self, root: G::Item, source: Source, games: &mut G) -> u64 {
        let path = self.path();
        let size = files::info(to_path(&path)).map_or(0, |info| info.size);
        let mut files = Vec::new();
        if size != 0 {
            files.push((path, None));
        }
        let folder = self.recovery_folder();
        if state(&folder).is_folder {
            walk(&folder, false, self.disk.cache, &mut |item| {
                files.push((item.path.clone(), Some(size)));
            });
        }

        for (path, size) in files {
            let is_list = extension(&path, true).eq_ignore_ascii_case(b".xml");
            if is_list && state(&path).is_file {
                self.log(Info, &[b"Parsing XML file \"", &path, b"\"..."]);
                let read = Read::new(Tree::read(to_path(&path), false));
                self.load(&read, &path, source, size, (root, games));
            }
        }
        size
    }

    /// Reads a list that comes from another program.
    pub fn receive<G: Games>(&self, text: &[u8], root: G::Item, source: Source, games: &mut G) {
        self.log(Info, &[b"Parsing a list of games for ", self.system.name]);
        let read = Read::new(Tree::parse(text.to_vec(), false));
        self.load(&read, b"(received)", source, None, (root, games));
    }

    fn write(&self, tree: &Tree) {
        let path = self.path();
        let _ = self.disk.create_folder(parent(&path)); // the next line tells it
        if self.save(tree, &path, Kind::Usual) {
            self.forget_recovery();
        } else {
            let name = self.system.name;
            let start = b"Error saving gamelist.xml to \"";
            self.log(Error, &[start, &path, b"\" (for system ", name, b")!"]);
        }
    }

    /// Keeps a copy of a list that could not be read to its end: what is after the error would be lost.
    fn keep_damaged(&self, path: &[u8]) -> bool {
        if files::info(to_path(path)).map_or(0, |info| info.size) == 0 {
            return true;
        }
        let copy = gamelist::damaged_path(path);
        let _ = self.disk.remove(&copy);
        if self.disk.copy(path, &copy).is_err() {
            let start = b"Unable to keep the damaged gamelist in \"";
            self.log(Error, &[start, &copy, b"\": it is left as it is"]);
            return false;
        }
        let start = b"The damaged gamelist is kept in \"";
        self.log(Warning, &[start, &copy, b"\""]);
        true
    }

    /// Writes the games that changed in the list. What ES does not know in the list stays there.
    pub fn update(&self, games: &[Game]) {
        if games.is_empty() {
            self.forget_recovery();
            return;
        }
        let path = self.path();
        let mut read = Read::new(Default::default());
        if has(&path) {
            read = Read::new(Tree::read(to_path(&path), false));
            if !self.check(&read, &path, "") && !self.keep_damaged(&path) {
                return;
            }
        }
        if read.list == 0 {
            read.list = read.tree.append(0, b"gameList");
        }

        let Read { tree, list, .. } = &mut read;
        let count = gamelist::update(tree, *list, games, self.system.folder, self.host);
        if count == 0 {
            self.forget_recovery();
            return;
        }
        let number = count.to_string();
        let middle = b" entities in '";
        self.log(
            Info,
            &[b"Added/Updated ", number.as_bytes(), middle, &path, b"'"],
        );
        self.write(tree);
    }

    /// Changes the list if it is right, and keeps the old one in `gamelist.xml.old`. `change` tells if it did something.
    fn tidy(&self, change: impl FnOnce(&mut Tree, u32) -> bool) {
        let path = self.path();
        if !has(&path) {
            return;
        }
        let mut read = Read::new(Tree::read(to_path(&path), false));
        if !self.check(&read, &path, "CleanupGamelist : ") {
            return;
        }
        if !change(&mut read.tree, read.list) {
            self.forget_recovery();
            return;
        }
        let old = [&path, &b".old"[..]].concat();
        let _ = self.disk.remove(&old); // without this copy the new list is as good
        let _ = self.disk.copy(&path, &old);
        self.write(&read.tree);
    }

    /// The paths of all that is in the folder of the games, and whether it is a folder
    fn files(&self) -> Vec<(Vec<u8>, bool)> {
        let mut files = Vec::new();
        walk(self.system.folder, false, self.disk.cache, &mut |item| {
            files.push((item.path.clone(), item.is_folder));
        });
        files
    }

    /// Removes from the list what has no file any more.
    pub fn pack(&self) {
        let folder = self.system.folder;
        self.tidy(|tree, list| {
            let paths = self.files().into_iter();
            let files = paths.map(|(path, _)| self.host.canonical(&path, folder));
            gamelist::pack(tree, list, &files.collect(), folder, self.host)
        });
    }

    /// Writes the games that `changed`, removes those that are gone, adds the new ones, looks for the medias that are
    /// gone, and removes the medias that no game has.
    pub fn clean(&self, changed: &[Game], games: &[Game]) {
        let (folder, host) = (self.system.folder, self.host);
        self.tidy(|tree, list| {
            // what was found since ES started is only in memory and in the recovery files, that go away
            let count = gamelist::update(tree, list, changed, folder, host);
            let mut in_use = HashSet::new();
            let is_cleaned = gamelist::clean(tree, list, games, folder, host, |path| {
                in_use.insert(path.to_vec());
            });
            self.remove_medias(&in_use);
            count > 0 || is_cleaned
        });
    }

    fn remove_medias(&self, in_use: &HashSet<Vec<u8>>) {
        let folder = self.system.folder;
        for (path, is_folder) in self.files() {
            if is_folder
                || !gamelist::is_media(&path, folder)
                || in_use.contains(&self.host.canonical(&path, folder))
            {
                continue;
            }
            let start = b"CleanupGamelist : Remove unknown file ";
            self.log(Info, &[start, &path, b" to system ", self.system.name]);
            let _ = self.disk.remove(&path);
        }
    }

    /// Writes a list with a single game. False if there is nothing to write, or if it cannot be written. `size`: of the
    /// list of the system. With `is_whole`, the paths are not relative to the folder of the games.
    pub fn write_game(&self, game: &Game, path: &[u8], size: u64, is_whole: bool) -> bool {
        let mut tree = Tree::default();
        let list = tree.append(0, b"gameList");
        tree.add_attribute(list, b"parentHash", size.to_string().as_bytes());

        let folder = self.system.folder;
        let whole = is_whole.then_some(folder);
        if !gamelist::add(&mut tree, list, game, folder, whole, self.host) {
            return false;
        }
        let _ = self.disk.create_folder(parent(path)); // the next line tells it
        let is_saved = self.save(&tree, path, Kind::Temporary);
        if !is_saved {
            let name = self.system.name;
            let start = b"Error saving metadata to \"";
            self.log(Error, &[start, path, b"\" (for system ", name, b")!"]);
        }
        is_saved
    }

    /// Writes the recovery file of a game. `size`: of the list of the system
    pub fn keep_game(&self, game: &Game, size: u64) -> bool {
        self.write_game(game, &self.recovery_file(game.path), size, false)
    }

    /// Removes the recovery file of a game. False if it has none.
    pub fn forget_game(&self, path: &[u8]) -> bool {
        let file = self.recovery_file(path);
        has(&file) && self.disk.remove(&file).is_ok()
    }
}

#[cfg(all(test, unix))]
mod tests {
    use super::*;
    use crate::disk::Cache;
    use crate::gamelist_load::Found;
    use crate::metadata::{Host, Id, Metadata};
    use crate::os::path_bytes;
    use crate::path::{normalize, resolve};
    use std::cell::RefCell;
    use std::fs;
    use std::path::PathBuf;

    #[derive(Default)]
    struct Log(RefCell<Vec<String>>);

    impl Host for Log {
        fn home(&self) -> &[u8] {
            b"/home/me"
        }
        fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            resolve(path, folder, self.home()).0
        }
        fn exists(&self, path: &[u8]) -> bool {
            to_path(path).exists()
        }
        fn time(&self, _: &[u8]) -> i64 {
            0
        }
        fn date(&self, _: i64) -> Vec<u8> {
            Vec::new()
        }
    }

    impl Files for Log {
        fn canonical(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            normalize(&self.resolve(path, folder)).into_owned()
        }
        fn log(&self, _: Level, line: &[u8]) {
            self.0
                .borrow_mut()
                .push(String::from_utf8_lossy(line).into());
        }
    }

    /// The names that the lists give, with a star if they come from a recovery file
    #[derive(Default)]
    struct Loaded(Vec<String>);

    impl Games for Loaded {
        type Item = ();

        fn find(&self, _: &[u8]) -> Option<((), bool)> {
            Some(((), false))
        }
        fn add(&mut self, (): (), _: &[u8], _: &[u8], _: bool) -> Option<()> {
            None
        }
        fn has_extension(&self, _: &[u8]) -> bool {
            true
        }
        fn exists(&self, _: &[u8]) -> bool {
            true
        }
        fn resolve(&self, path: &[u8]) -> Vec<u8> {
            path.into()
        }
        fn load(&mut self, (): (), found: &Found) {
            let Found { tree, node, .. } = *found;
            let name = String::from_utf8_lossy(tree.text(tree.child(node, b"name")));
            let star = if found.is_recovered { "*" } else { "" };
            self.0.push(format!("{name}{star}"));
        }
        fn log(&self, _: bool, _: &[u8]) {}
    }

    struct Place(PathBuf, Cache);

    impl Place {
        fn new(name: &str) -> Self {
            let path = std::env::temp_dir().join(format!("es-lists-{name}-{}", std::process::id()));
            fs::create_dir_all(path.join("nes/images")).unwrap();
            Self(path, Cache::default())
        }

        /// The place, and the log of what `act` did with its lists
        fn with<T>(&self, act: impl FnOnce(&Lists<Log>) -> T) -> (T, Vec<String>) {
            let folder = [&path_bytes(&self.0)[..], b"/nes"].concat();
            let log = Log::default();
            let result = act(&Lists {
                system: System {
                    name: b"nes",
                    folder: &folder,
                    root: &folder,
                    data: &path_bytes(&self.0),
                },
                host: &log,
                disk: Changer {
                    cache: Some(&self.1),
                },
            });
            (result, log.0.into_inner())
        }

        fn read(&self) -> Vec<String> {
            let mut games = Loaded::default();
            self.with(|lists| lists.read((), Source::List, &mut games));
            games.0
        }

        fn write(&self, name: &str, text: &str) {
            fs::write(self.0.join(name), text).unwrap();
        }

        fn text(&self, name: &str) -> String {
            fs::read_to_string(self.0.join(name)).unwrap_or_default()
        }

        fn path(&self, name: &str) -> Vec<u8> {
            path_bytes(&self.0.join(name)).into_owned()
        }
    }

    impl Drop for Place {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    fn named(name: &str) -> Metadata {
        let mut fields = Metadata::default();
        fields.set(Id::Name, name.as_bytes(), None, b"");
        fields
    }

    fn game<'a>(fields: &'a Metadata, path: &'a [u8]) -> Game<'a> {
        Game {
            fields,
            path,
            canonical: path,
            name: b"usual",
            is_folder: false,
        }
    }

    const LIST: &str = "<gameList><game><path>./a.zip</path><name>A</name></game></gameList>";

    #[test]
    fn a_recovery_file_goes_with_its_list() {
        let place = Place::new("recovery");
        place.write("nes/gamelist.xml", LIST);
        let (fields, path) = (named("B"), place.path("nes/sub/b.zip"));
        let size = LIST.len() as u64;
        let keep = |size| place.with(|lists| lists.keep_game(&game(&fields, &path), size));
        assert!(keep(size).0);
        assert!(place.0.join("recovery/nes/sub/b.xml").exists());
        assert_eq!(place.read(), ["A", "B*"]);

        // the list was changed by hand since
        assert!(keep(size + 1).0);
        assert_eq!(place.read(), ["A"]);

        assert!(place.with(|lists| lists.forget_game(&path)).0);
        assert!(!place.with(|lists| lists.forget_game(&path)).0);
        assert_eq!(place.read(), ["A"]);
    }

    #[test]
    fn a_game_with_only_its_usual_name_is_not_written() {
        let place = Place::new("usual");
        let (fields, path) = (named("usual"), place.path("nes/b.zip"));
        assert!(!place.with(|l| l.keep_game(&game(&fields, &path), 0)).0);
        assert!(!place.0.join("recovery").exists());
        place.with(|lists| lists.update(&[game(&fields, &path)]));
        assert!(!place.0.join("nes/gamelist.xml").exists());
    }

    #[test]
    fn the_list_of_the_data_of_es_is_used_if_it_is_alone() {
        let place = Place::new("data");
        fs::create_dir_all(place.0.join("gamelists/nes")).unwrap();
        place.write("gamelists/nes/gamelist.xml", LIST);
        assert_eq!(place.read(), ["A"]);
        let (fields, path) = (named("B"), place.path("nes/b.zip"));
        place.with(|lists| lists.update(&[game(&fields, &path)]));
        assert!(place
            .text("gamelists/nes/gamelist.xml")
            .contains("<name>B</name>"));
        place.write("nes/gamelist.xml", "<gameList/>");
        assert!(place.read().is_empty());
    }

    #[test]
    fn a_list_written_by_another_program_keeps_its_games() {
        let place = Place::new("other");
        assert!(!place.1.state(&place.path("nes/gamelist.xml")).exists);
        place.write("nes/gamelist.xml", LIST);
        let (fields, path) = (named("B"), place.path("nes/b.zip"));
        place.with(|lists| lists.update(&[game(&fields, &path)]));
        assert_eq!(place.read(), ["A", "B"]);
    }

    #[test]
    fn a_damaged_list_is_kept_aside() {
        let place = Place::new("damaged");
        let damaged = LIST.replace("</gameList>", "<game");
        place.write("nes/gamelist.xml", &damaged);
        assert!(place.read().is_empty());
        let (fields, path) = (named("B"), place.path("nes/b.zip"));
        let games = [game(&fields, &path)];
        for list in [&damaged, "<other/>"] {
            place.write("nes/gamelist.xml", list);
            let ((), log) = place.with(|lists| lists.update(&games));
            assert!(log.iter().any(|line| line.contains("is kept in")));
            assert_eq!(place.text("nes/gamelist.xml.damaged"), *list);
            assert!(place.text("nes/gamelist.xml").contains("<name>B</name>"));
        }
        // neither packed nor cleaned
        place.write("nes/gamelist.xml", &damaged);
        place.with(|lists| lists.pack());
        place.with(|lists| lists.clean(&games, &games));
        assert_eq!(place.text("nes/gamelist.xml"), damaged);
        assert!(!place.0.join("nes/gamelist.xml.old").exists());
    }

    #[test]
    fn the_recovery_files_go_away_once_the_list_is_written() {
        let place = Place::new("written");
        place.write("nes/a.zip", "");
        let (fields, path) = (named("A"), place.path("nes/a.zip"));
        type Act = fn(&Lists<Log>, &[Game]);
        let acts: [Act; 4] = [
            |lists, _| lists.update(&[]),
            |lists, games| lists.update(games),
            |lists, _| lists.pack(),
            |lists, games| lists.clean(&[], games),
        ];
        for act in acts {
            place.write("nes/gamelist.xml", LIST);
            let games = [game(&fields, &path)];
            assert!(place.with(|lists| lists.keep_game(&games[0], 0)).0);
            place.with(|lists| act(lists, &games));
            assert!(!place.0.join("recovery/nes").exists());
            assert!(!place.0.join("nes/gamelist.xml.old").exists());
        }
    }

    #[test]
    fn what_is_gone_is_removed() {
        let place = Place::new("gone");
        for name in ["a.zip", "images/a.png", "images/b.png", "images/notes.txt"] {
            place.write(&format!("nes/{name}"), "");
        }
        let list = "<gameList><game><path>./a.zip</path><image>./images/a.png</image></game>\
            <game><path>./b.zip</path></game></gameList>";
        place.write("nes/gamelist.xml", list);
        place.with(|lists| lists.pack());
        let packed = place.text("nes/gamelist.xml");
        assert!(packed.contains("a.zip") && !packed.contains("b.zip"));
        assert_eq!(place.text("nes/gamelist.xml.old"), list);
        assert!(place.0.join("nes/images/b.png").exists());

        let (fields, path) = (named("New name"), place.path("nes/a.zip"));
        let games = [game(&fields, &path)];
        place.with(|lists| lists.clean(&games, &games));
        let cleaned = place.text("nes/gamelist.xml");
        assert!(cleaned.contains("<name>New name</name>"));
        assert_eq!(place.text("nes/gamelist.xml.old"), packed);
        let left = |name: &str| place.0.join("nes/images").join(name).exists();
        assert!(!left("b.png") && left("notes.txt"));
    }

    #[test]
    fn an_empty_list_has_nothing_to_keep() {
        let place = Place::new("empty");
        place.write("nes/gamelist.xml", "");
        let (fields, path) = (named("B"), place.path("nes/b.zip"));
        place.with(|lists| lists.update(&[game(&fields, &path)]));
        assert!(place.text("nes/gamelist.xml").contains("<name>B</name>"));
        assert!(!place.0.join("nes/gamelist.xml.damaged").exists());
    }

    #[test]
    fn only_lists_are_read() {
        let place = Place::new("only");
        fs::create_dir_all(place.0.join("recovery/nes/folder.xml")).unwrap();
        let recovered = LIST.replace("<gameList>", "<gameList parentHash=\"0\">");
        place.write("recovery/nes/a.txt", &recovered);
        place.write("recovery/nes/a.XML", &recovered);
        assert_eq!(place.read(), ["A*"]);
    }

    #[test]
    fn the_log_tells_what_is_wrong() {
        let place = Place::new("log");
        let errors = |list: &str| {
            place.write("nes/gamelist.xml", list);
            let mut games = Loaded::default();
            let (_, log) = place.with(|lists| lists.read((), Source::List, &mut games));
            log.into_iter().filter(|line| !line.starts_with("Parsing"))
        };
        assert_eq!(errors(LIST).count(), 0);
        let line = errors("<other/>").next().unwrap();
        assert!(line.starts_with("Could not find <gameList>"), "{line}");
        let line = errors("<gameList").next().unwrap();
        assert!(line.starts_with("Error parsing XML file"), "{line}");

        // a file is in the place of the folder
        let (fields, path) = (named("B"), place.path("nes/b.zip"));
        let game = game(&fields, &path);
        let write = |name| place.with(|l| l.write_game(&game, &place.path(name), 0, false));
        assert_eq!(write("nes/info/game.xml"), (true, Vec::new()));
        let (is_written, log) = write("nes/gamelist.xml/game.xml");
        assert!(!is_written);
        assert!(log[0].starts_with("Error saving metadata to"));
    }
}
