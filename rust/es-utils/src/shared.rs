//! What several components use, a picture or a font: it is only opened once, as long as something uses it. All of them
//! leave the graphics card when another program needs it.

use std::cell::RefCell;
use std::collections::BTreeMap;
use std::rc::{self, Rc};
use std::sync::{self, Arc};

/// What gives back the memory of the graphics card.
pub trait Resource {
    /// Returns whether it was loaded.
    fn unload(&self) -> bool;
    fn reload(&self);
}

/// A counted pointer to a resource.
pub trait Handle: Clone {
    type Weak;
    fn downgrade(&self) -> Self::Weak;
    fn upgrade(weak: &Self::Weak) -> Option<Self>;
    fn is_same(&self, other: &Self) -> bool;
    fn unload(&self) -> bool;
    fn reload(&self);
}

impl<T: Resource> Handle for Rc<T> {
    type Weak = rc::Weak<T>;

    fn downgrade(&self) -> Self::Weak {
        Rc::downgrade(self)
    }

    fn upgrade(weak: &Self::Weak) -> Option<Self> {
        weak.upgrade()
    }

    fn is_same(&self, other: &Self) -> bool {
        Rc::ptr_eq(self, other)
    }

    fn unload(&self) -> bool {
        (**self).unload()
    }

    fn reload(&self) {
        (**self).reload();
    }
}

impl<T: Resource + ?Sized> Handle for Arc<T> {
    type Weak = sync::Weak<T>;

    fn downgrade(&self) -> Self::Weak {
        Arc::downgrade(self)
    }

    fn upgrade(weak: &Self::Weak) -> Option<Self> {
        weak.upgrade()
    }

    fn is_same(&self, other: &Self) -> bool {
        Arc::ptr_eq(self, other)
    }

    fn unload(&self) -> bool {
        (**self).unload()
    }

    fn reload(&self) {
        (**self).reload();
    }
}

struct Entry<W> {
    resource: W,
    was_loaded: bool,
    /// The next time that the others leave
    stays: bool,
}

/// All those of a kind. They are not kept: they close with the last component that uses them.
pub struct Shared<K, H: Handle> {
    known: RefCell<BTreeMap<K, H::Weak>>,
    all: RefCell<Vec<Entry<H::Weak>>>,
}

impl<K: Ord, H: Handle> Default for Shared<K, H> {
    fn default() -> Self {
        Self {
            known: RefCell::default(),
            all: RefCell::default(),
        }
    }
}

impl<K: Ord, H: Handle> Shared<K, H> {
    /// The one that is already open.
    pub fn find(&self, key: &K) -> Option<H> {
        self.known.borrow().get(key).and_then(H::upgrade)
    }

    /// For the next ones that ask it.
    pub fn share(&self, key: K, resource: &H) {
        self.known.borrow_mut().insert(key, resource.downgrade());
        self.follow(resource);
    }

    /// It leaves the graphics card with the others.
    pub fn follow(&self, resource: &H) {
        self.all.borrow_mut().push(Entry {
            resource: resource.downgrade(),
            was_loaded: false,
            stays: false,
        });
    }

    /// Forgets those that are closed.
    pub fn clean_up(&self) {
        let mut known = self.known.borrow_mut();
        known.retain(|_, resource| H::upgrade(resource).is_some());
    }

    /// Those that components share.
    pub fn all_shared(&self) -> Vec<H> {
        let known = self.known.borrow();
        known.values().filter_map(H::upgrade).collect()
    }

    /// It does not leave the graphics card the next time.
    pub fn keep_once(&self, resource: &H) {
        let mut all = self.all.borrow_mut();
        let entry = all
            .iter_mut()
            .find(|entry| H::upgrade(&entry.resource).is_some_and(|found| found.is_same(resource)));
        if let Some(entry) = entry {
            entry.stays = true;
        }
    }

    fn each(&self, mut act: impl FnMut(&H, &mut Entry<H::Weak>)) {
        self.all.borrow_mut().retain_mut(|entry| {
            let Some(resource) = H::upgrade(&entry.resource) else {
                return false;
            };
            act(&resource, entry);
            true
        });
    }

    pub fn unload_all(&self) {
        self.each(|resource, entry| {
            if !std::mem::take(&mut entry.stays) {
                entry.was_loaded = resource.unload();
            }
        });
    }

    /// Those that were loaded before `unload_all`.
    pub fn reload_all(&self) {
        self.each(|resource, entry| {
            if std::mem::take(&mut entry.was_loaded) {
                resource.reload();
            }
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::Cell;

    #[derive(Default)]
    struct Picture {
        is_loaded: Cell<bool>,
    }

    impl Resource for Picture {
        fn unload(&self) -> bool {
            self.is_loaded.replace(false)
        }

        fn reload(&self) {
            self.is_loaded.set(true);
        }
    }

    fn loaded() -> Rc<Picture> {
        let picture = Rc::<Picture>::default();
        picture.reload();
        picture
    }

    #[test]
    fn open_once() {
        let shared = Shared::default();
        let first = loaded();
        shared.share("a", &first);
        assert!(shared.find(&"a").is_some_and(|found| found.is_same(&first)));
        assert!(shared.find(&"b").is_none());
        assert_eq!(shared.all_shared().len(), 1);
        drop(first);
        assert!(shared.find(&"a").is_none());
        assert_eq!(shared.known.borrow().len(), 1);
        shared.clean_up();
        assert!(shared.known.borrow().is_empty());
    }

    #[test]
    fn leave_the_card() {
        let shared = Shared::<&str, _>::default();
        let [shown, hidden, splash, closed] = std::array::from_fn(|_| loaded());
        hidden.unload();
        for picture in [&shown, &hidden, &splash, &closed] {
            shared.follow(picture);
        }
        drop(closed);
        shared.keep_once(&splash);
        let states = || [&shown, &hidden, &splash].map(|picture| picture.is_loaded.get());

        shared.unload_all();
        assert_eq!(states(), [false, false, true]);
        assert_eq!(shared.all.borrow().len(), 3);
        shared.reload_all();
        assert_eq!(states(), [true, false, true]);
        // Only once
        shared.unload_all();
        assert_eq!(states(), [false; 3]);
        shared.reload_all();
        assert_eq!(states(), [true, false, true]);
        // It left on its own since
        shown.unload();
        shared.reload_all();
        assert_eq!(states(), [false, false, true]);
    }
}
