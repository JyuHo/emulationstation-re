//! The games of ES, with their systems: what the names, the paths and the versions of the games are made from.
//!
//! The threads of ES share it. Its lock is never held while ES is asked something, as ES uses the library to answer.

use crate::game_fields::{Fields, State};
use crate::game_tree::{Id, Tree};
use crate::game_version_rules::Versions;
use crate::metadata;
use std::collections::HashMap;
use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::{Arc, Mutex, PoisonError, RwLock, RwLockReadGuard, RwLockWriteGuard};

/// The address of what C++ knows an entry by. Rust only gives it back.
pub type Value = usize;

/// The number of a system. It is never the one of another.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
#[repr(transparent)]
pub struct SystemId(u32);

/// What does not change in a system, but for its folder
#[derive(Clone, Debug, Default)]
pub struct System {
    pub value: Value,
    pub name: Vec<u8>,
    /// The one of its games
    pub start_path: Vec<u8>,
    pub extensions: Vec<Vec<u8>>,
    /// Its games have the names of the roms of MAME.
    pub is_arcade: bool,
    /// Its games are pictures, songs and books.
    pub is_image_viewer: bool,
    pub is_collection: bool,
    pub root: Option<Id>,
}

#[derive(Default)]
pub struct Shelf {
    pub tree: Tree<Value>,
    systems: HashMap<SystemId, System>,
    last: u32,
}

/// What ES says of a game or of a system, that is not in the library
pub trait Services: metadata::Host {
    /// The system that shows this one as a folder
    fn group(&self, system: SystemId) -> Option<SystemId>;
    fn is_in_group(&self, system: SystemId) -> bool;
    fn shows_file_names(&self, system: SystemId) -> bool;
    /// The name of the system that has the collections of the user
    fn collections_name(&self) -> Vec<u8>;

    /// The name of a rom of MAME, or its own name
    fn arcade_name(&self, rom: &[u8]) -> Vec<u8>;
    /// The rom that this one is a clone of, or nothing
    fn clone_of(&self, rom: &[u8]) -> Vec<u8>;

    /// The medias that are beside a game stand for the missing ones.
    fn uses_local_medias(&self) -> bool;
    fn draws_books(&self) -> bool;
    fn has_resource(&self, name: &[u8]) -> bool;

    /// The versions of a game are shown as one game.
    fn groups_versions(&self) -> bool;
    fn asks_version(&self, system: &[u8]) -> bool;
    fn detect_language(&self, game: Id);
    fn language(&self) -> Vec<u8>;
    fn has_states(&self, game: Id) -> bool;
    fn has_achievements(&self, system: SystemId) -> bool;
}

#[derive(Default)]
pub struct Library {
    shelf: RwLock<Shelf>,
    /// The versions of the games of each system, that are searched again after a change
    pub(crate) versions: Mutex<HashMap<SystemId, Versions>>,
    changes: AtomicU32,
}

impl Library {
    pub fn read(&self) -> RwLockReadGuard<'_, Shelf> {
        self.shelf.read().unwrap_or_else(PoisonError::into_inner)
    }

    pub fn write(&self) -> RwLockWriteGuard<'_, Shelf> {
        self.shelf.write().unwrap_or_else(PoisonError::into_inner)
    }

    /// To call after any change that can give another parent to a game
    pub fn forget_versions(&self) {
        self.changes.fetch_add(1, Ordering::SeqCst);
    }

    pub(crate) fn changes(&self) -> u32 {
        self.changes.load(Ordering::SeqCst)
    }

    pub fn add_system(&self, system: System) -> SystemId {
        let mut shelf = self.write();
        shelf.last += 1;
        let id = SystemId(shelf.last);
        shelf.systems.insert(id, system);
        id
    }

    pub fn set_root(&self, system: SystemId, root: Id) {
        if let Some(system) = self.write().systems.get_mut(&system) {
            system.root = Some(root);
        }
    }

    pub fn remove_system(&self, system: SystemId) {
        self.write().systems.remove(&system);
        let mut versions = self.versions.lock().unwrap_or_else(PoisonError::into_inner);
        versions.remove(&system);
    }

    /// Reads something of a system. Nothing if there is none.
    pub fn system<R>(&self, id: Option<SystemId>, read: impl FnOnce(&System) -> R) -> Option<R> {
        self.read().systems.get(&id?).map(read)
    }

    pub fn value(&self, game: Id) -> Option<Value> {
        self.read().tree.value(game)
    }

    /// The system that shows the game: a collection, for one of its games
    pub fn system_of(&self, game: Id) -> Option<SystemId> {
        self.read().tree.entry(game)?.system
    }

    /// The game of the system, for the one of a collection
    pub fn source(&self, game: Id) -> Id {
        let shelf = self.read();
        let entry = shelf.tree.entry(game);
        entry.and_then(|entry| entry.source).unwrap_or(game)
    }

    pub fn kind(&self, game: Id) -> u8 {
        self.read().tree.entry(game).map_or(0, |entry| entry.kind)
    }

    /// Those of the game of the system, for the one of a collection
    pub fn fields(&self, game: Id) -> Option<Arc<Fields>> {
        let source = self.source(game);
        self.read().tree.entry(source)?.fields.clone()
    }

    pub(crate) fn state(&self, game: Id) -> Option<Arc<State>> {
        self.fields(game).map(|fields| fields.now())
    }
}

/// The games, with what ES knows more about them
pub struct Games<'a, S> {
    pub library: &'a Library,
    pub services: &'a S,
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;
    use crate::game_tree::{Entry, FOLDER, GAME};
    use std::cell::RefCell;
    use std::collections::HashSet;

    /// A library whose systems and games are easy to make
    #[derive(Default)]
    pub struct Shown {
        pub library: Library,
        pub groups: HashMap<SystemId, SystemId>,
        pub file_names: Vec<SystemId>,
        pub clones: HashMap<Vec<u8>, Vec<u8>>,
        pub is_alone: bool,
        pub asking: Vec<u8>,
        pub with_states: Vec<Id>,
        pub with_achievements: Vec<SystemId>,
        pub detected: RefCell<Vec<Id>>,
        /// The files and the resources that exist
        pub files: HashSet<Vec<u8>>,
        pub has_local_medias: bool,
        pub has_books: bool,
    }

    impl metadata::Host for Shown {
        fn home(&self) -> &[u8] {
            b"/home/me"
        }
        fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            match path.strip_prefix(b"./") {
                Some(inside) => [folder, b"/", inside].concat(),
                None => path.into(),
            }
        }
        fn exists(&self, path: &[u8]) -> bool {
            self.files.contains(path)
        }
        fn time(&self, _text: &[u8]) -> i64 {
            0
        }
        fn date(&self, _time: i64) -> Vec<u8> {
            Vec::new()
        }
    }

    impl Services for Shown {
        fn group(&self, system: SystemId) -> Option<SystemId> {
            self.groups.get(&system).copied()
        }
        fn is_in_group(&self, system: SystemId) -> bool {
            self.groups.contains_key(&system)
        }
        fn shows_file_names(&self, system: SystemId) -> bool {
            self.file_names.contains(&system)
        }
        fn collections_name(&self) -> Vec<u8> {
            b"collections".to_vec()
        }
        fn arcade_name(&self, rom: &[u8]) -> Vec<u8> {
            [b"MAME:", rom].concat()
        }
        fn clone_of(&self, rom: &[u8]) -> Vec<u8> {
            self.clones.get(rom).cloned().unwrap_or_default()
        }
        fn uses_local_medias(&self) -> bool {
            self.has_local_medias
        }
        fn draws_books(&self) -> bool {
            self.has_books
        }
        fn has_resource(&self, name: &[u8]) -> bool {
            self.files.contains(name)
        }
        fn groups_versions(&self) -> bool {
            !self.is_alone
        }
        fn asks_version(&self, system: &[u8]) -> bool {
            self.asking == system
        }
        fn detect_language(&self, game: Id) {
            self.detected.borrow_mut().push(game);
        }
        fn language(&self) -> Vec<u8> {
            b"fr_FR".to_vec()
        }
        fn has_states(&self, game: Id) -> bool {
            self.with_states.contains(&game)
        }
        fn has_achievements(&self, system: SystemId) -> bool {
            self.with_achievements.contains(&system)
        }
    }

    impl Shown {
        pub fn games(&self) -> Games<'_, Self> {
            Games {
                library: &self.library,
                services: self,
            }
        }

        /// A system with its folder
        pub fn system(&self, name: &str) -> (SystemId, Id) {
            self.add(System {
                name: name.into(),
                start_path: format!("/r/{name}").into(),
                extensions: vec![b".7z".to_vec(), b".zip".to_vec()],
                ..System::default()
            })
        }

        pub fn add(&self, system: System) -> (SystemId, Id) {
            let path = system.start_path.clone();
            let id = self.library.add_system(system);
            let root = self.entry(id, None, FOLDER, &path);
            self.library.set_root(id, root);
            (id, root)
        }

        pub fn entry(&self, system: SystemId, folder: Option<Id>, kind: u8, path: &[u8]) -> Id {
            let fields = Fields::default();
            fields.set(metadata::Id::Name, crate::path::file_name(path), b"");
            let mut shelf = self.library.write();
            let id = shelf.tree.add(Entry {
                kind,
                path: path.into(),
                system: Some(system),
                fields: Some(Arc::new(fields)),
                ..Entry::default()
            });
            if let Some(folder) = folder {
                shelf.tree.add_child(folder, id, true);
            }
            drop(shelf);
            self.library.forget_versions();
            id
        }

        pub fn game(&self, (system, root): (SystemId, Id), name: &str) -> Id {
            let start = self
                .library
                .system(Some(system), |it| it.start_path.clone());
            let path = [&start.unwrap()[..], b"/", name.as_bytes()].concat();
            self.entry(system, Some(root), GAME, &path)
        }

        /// A game in a collection
        pub fn copy(&self, (system, root): (SystemId, Id), game: Id) -> Id {
            let mut shelf = self.library.write();
            let id = shelf.tree.add(Entry {
                kind: GAME,
                source: Some(game),
                system: Some(system),
                ..Entry::default()
            });
            shelf.tree.add_child(root, id, true);
            id
        }

        pub fn set(&self, game: Id, id: metadata::Id, value: &str) {
            let fields = self.library.fields(game).unwrap();
            fields.set(id, value.as_bytes(), b"/home/me");
            self.library.forget_versions();
        }
    }

    #[test]
    fn a_system_that_is_gone_gives_nothing() {
        let shown = Shown::default();
        let (snes, root) = shown.system("snes");
        let name = |id| shown.library.system(Some(id), |system| system.name.clone());
        assert_eq!(name(snes).as_deref(), Some(&b"snes"[..]));
        shown.library.remove_system(snes);
        let (gb, _) = shown.system("gb");
        assert_ne!(snes, gb);
        assert_eq!(name(snes), None);
        assert_eq!(shown.library.system_of(root), Some(snes));
    }

    #[test]
    fn a_collection_gives_the_game_of_the_system() {
        let shown = Shown::default();
        let (snes, all) = (shown.system("snes"), shown.system("all"));
        let game = shown.game(snes, "a.zip");
        let copy = shown.copy(all, game);
        assert_eq!(shown.library.source(copy), game);
        assert_eq!(shown.library.source(game), game);
        assert_eq!(shown.library.system_of(copy), Some(all.0));
        shown.set(copy, metadata::Id::Name, "A");
        assert_eq!(shown.library.state(game).unwrap().name(), b"A");
        assert_eq!(shown.library.kind(copy), GAME);
    }
}
