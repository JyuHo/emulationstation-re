//! The fields of a game, that the threads of ES share, with the folder that their paths start from.

use crate::metadata::{Host, Id, Import, Metadata};
use crate::xml_tree::Tree;
use std::cell::RefCell;
use std::ops::Deref;
use std::sync::{Arc, PoisonError, RwLock};

/// What a game has at a moment
#[derive(Clone, Default)]
pub struct State {
    metadata: Metadata,
    /// The one of the system, once the game was read from a list
    folder: Option<Arc<[u8]>>,
}

impl Deref for State {
    type Target = Metadata;

    fn deref(&self) -> &Metadata {
        &self.metadata
    }
}

impl State {
    /// The value, with the whole path of a file.
    pub fn whole(&self, id: Id, host: &impl Host) -> Vec<u8> {
        if self.metadata.get(id).is_empty() {
            return Vec::new();
        }
        self.metadata.whole(id, self.folder.as_deref(), host)
    }
}

/// The games of a system have the same folder: it is only kept once.
fn shared(folder: &[u8]) -> Arc<[u8]> {
    thread_local! {
        static LAST: RefCell<Arc<[u8]>> = RefCell::new(Arc::default());
    }
    LAST.with_borrow_mut(|last| {
        if **last != *folder {
            *last = folder.into();
        }
        Arc::clone(last)
    })
}

/// A reader keeps what it was given, even if the game changes afterwards.
#[derive(Default)]
pub struct Fields(RwLock<Arc<State>>);

impl Fields {
    pub fn now(&self) -> Arc<State> {
        Arc::clone(&self.0.read().unwrap_or_else(PoisonError::into_inner))
    }

    fn change<R>(&self, change: impl FnOnce(&mut State) -> R) -> R {
        let mut state = self.0.write().unwrap_or_else(PoisonError::into_inner);
        change(Arc::make_mut(&mut state))
    }

    /// False if the game already had this value.
    pub fn set(&self, id: Id, value: &[u8], home: &[u8]) -> bool {
        self.change(|state| {
            let folder = state.folder.as_deref();
            state.metadata.set(id, value, folder, home)
        })
    }

    pub fn set_changed(&self, was_changed: bool) {
        self.change(|state| state.metadata.was_changed = was_changed);
    }

    pub fn set_scraped(&self, scraper: &[u8], time: i64) {
        self.change(|state| state.metadata.set_scraped(scraper, time));
    }

    /// Takes all the fields of another game.
    pub fn copy(&self, other: &Self) {
        let other = other.now();
        *self.0.write().unwrap_or_else(PoisonError::into_inner) = other;
    }

    /// Reads the element of a game in the list of a system. True if the game changed of parent.
    pub fn load(
        &self,
        (tree, node): (&Tree, u32),
        folder: &[u8],
        checks_medias: bool,
        host: &impl Host,
    ) -> bool {
        self.change(|state| {
            state.folder = Some(shared(folder));
            let metadata = &mut state.metadata;
            metadata.load(tree, node, folder, checks_medias, host)
        })
    }

    /// Takes what a scraper found.
    pub fn import(&self, source: &Self, import: Import, host: &impl Host) {
        let source = source.now();
        self.change(|state| {
            let folders = (state.folder.as_deref(), source.folder.as_deref());
            let metadata = &mut state.metadata;
            metadata.import(&source.metadata, import, folders.0, folders.1, host);
        });
    }

    /// The folder of the system, or nothing.
    pub fn folder(&self) -> Option<Arc<[u8]>> {
        self.now().folder.clone()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Disk;

    impl Host for Disk {
        fn home(&self) -> &[u8] {
            b"/home/me"
        }
        fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            [folder, b"|", path].concat()
        }
        fn exists(&self, _path: &[u8]) -> bool {
            true
        }
        fn time(&self, _text: &[u8]) -> i64 {
            0
        }
        fn date(&self, _time: i64) -> Vec<u8> {
            Vec::new()
        }
    }

    fn loaded(folder: &[u8]) -> Fields {
        let mut tree = Tree::default();
        let node = tree.append(0, b"game");
        let image = tree.append(node, b"image");
        tree.set_text(image, b"./a.png");
        let fields = Fields::default();
        assert!(!fields.load((&tree, node), folder, false, &Disk));
        fields
    }

    #[test]
    fn a_reader_keeps_what_it_has() {
        let fields = Fields::default();
        assert!(fields.set(Id::Name, b"One", b""));
        let before = fields.now();
        assert!(fields.set(Id::Name, b"Two", b""));
        assert!(!fields.set(Id::Name, b"Two", b""));
        assert_eq!(
            (before.name(), fields.now().name()),
            (&b"One"[..], &b"Two"[..])
        );
        fields.set_changed(false);
        assert!(before.was_changed && !fields.now().was_changed);
    }

    #[test]
    fn paths_start_from_the_folder_of_the_system() {
        let new = Fields::default();
        new.set(Id::Image, b"/r/b.png", b"");
        assert_eq!(new.now().whole(Id::Image, &Disk), b"/r/b.png");
        assert!(new.folder().is_none());

        let (fields, other) = (loaded(b"/r"), loaded(b"/r"));
        assert_eq!(fields.now().whole(Id::Image, &Disk), b"/r|./a.png");
        assert_eq!(fields.now().whole(Id::Video, &Disk), b"");
        assert!(fields.set(Id::Video, b"/r/v.mp4", b"/home/me"));
        assert_eq!(fields.now().get(Id::Video), b"./v.mp4");
        assert!(Arc::ptr_eq(
            &fields.folder().unwrap(),
            &other.folder().unwrap()
        ));
        assert_eq!(loaded(b"/s").folder().as_deref(), Some(&b"/s"[..]));
    }

    #[test]
    fn a_copy_has_its_own_life() {
        let (fields, copy) = (loaded(b"/r"), Fields::default());
        copy.copy(&fields);
        assert_eq!(copy.folder(), fields.folder());
        copy.set(Id::Image, b"", b"");
        assert_eq!(fields.now().get(Id::Image), b"./a.png");
        copy.copy(&copy);

        let found = Fields::default();
        found.set(Id::Image, b"/r/new.png", b"");
        let import = Import {
            names: true,
            descriptions: true,
            skipped: 0,
        };
        fields.import(&found, import, &Disk);
        assert_eq!(fields.now().get(Id::Image), b"./new.png");
    }
}
