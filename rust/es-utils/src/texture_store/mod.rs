//! The pictures on the screen: they are read by threads when they are shown, and leave the memory when there are too
//! many of them.

pub mod api;
mod one_at_a_time;
mod picture;
mod queue;
mod read;

use crate::path::{media, Media};
use crate::pictures::{Limit, Pair};
use crate::shared::Resource;
use crate::texture_memory::{to_release, Memory};
use api::{Host, Level, Pixels};
use one_at_a_time::OneAtATime;
use picture::{Picture, Shared};
use queue::Queue;
use std::collections::{BTreeMap, HashMap};
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::time::{Duration, Instant};

type Key = u64;

/// The pictures that exist.
struct Shelf<H: Host> {
    next: u64,
    /// Those of a file, that can be read again. The number is the place in `order`.
    files: HashMap<Key, (u64, Arc<Picture<H>>)>,
    /// From the one that was not shown for the longest time
    order: BTreeMap<u64, Key>,
    /// Those that have to stay in memory
    kept: HashMap<Key, Arc<Picture<H>>>,
    last_cleanup: Option<Instant>,
}

impl<H: Host> Shelf<H> {
    fn number(&mut self) -> u64 {
        self.next += 1;
        self.next
    }

    /// It is the last one to leave the memory.
    fn put_first(&mut self, key: Key) {
        let next = self.number();
        if let Some((place, _)) = self.files.get_mut(&key) {
            self.order.remove(place);
            self.order.insert(next, key);
            *place = next;
        }
    }

    fn all(&self) -> impl Iterator<Item = &Arc<Picture<H>>> {
        let files = self.files.values().map(|(_, picture)| picture);
        files.chain(self.kept.values())
    }

    fn memory(&self, memory: Memory) -> usize {
        self.all().map(|picture| picture.memory(memory)).sum()
    }
}

/// All the pictures of ES.
pub struct Store<H: Host> {
    shared: Arc<Shared<H>>,
    shelf: Mutex<Shelf<H>>,
    queue: Queue<H>,
    /// Shown instead of a picture that is not read yet
    blank: Mutex<Option<Picture<H>>>,
}

/// How a picture is shown, and read.
#[derive(Clone, Copy, Debug)]
pub struct Options {
    pub is_repeated: bool,
    pub is_smooth: bool,
    /// It stays in memory
    pub is_kept: bool,
    /// By a thread, when it is shown
    pub is_read_later: bool,
}

/// A picture that a component shows.
pub struct Texture<H: Host> {
    store: Arc<Store<H>>,
    key: Key,
    picture: Arc<Picture<H>>,
    is_kept: bool,
}

impl<H: Host> Store<H> {
    pub fn new(host: H) -> Arc<Self> {
        let shared = Shared {
            host,
            extracted: OneAtATime::default(),
        };
        let shelf = Shelf {
            next: 0,
            files: HashMap::new(),
            order: BTreeMap::new(),
            kept: HashMap::new(),
            last_cleanup: None,
        };
        Arc::new(Self {
            shared: Arc::new(shared),
            shelf: Mutex::new(shelf),
            queue: Queue::new(),
            blank: Mutex::new(None),
        })
    }

    fn shelf(&self) -> MutexGuard<'_, Shelf<H>> {
        self.shelf.lock().unwrap_or_else(PoisonError::into_inner)
    }

    /// Without a path, the pixels are given later: it is always kept.
    pub fn open(
        self: &Arc<Self>,
        path: &[u8],
        options: Options,
        limit: Option<Limit>,
    ) -> Texture<H> {
        let picture = Picture::new(&self.shared, path, options.is_repeated, options.is_smooth);
        if let Some(limit) = limit.filter(|_| !path.is_empty()) {
            picture.set_limit(limit);
        }
        let picture = Arc::new(picture);
        let is_kept = options.is_kept || path.is_empty();

        let mut shelf = self.shelf();
        let key = shelf.number();
        if is_kept {
            shelf.kept.insert(key, Arc::clone(&picture));
        } else {
            shelf.files.insert(key, (key, Arc::clone(&picture)));
            shelf.order.insert(key, key);
        }
        drop(shelf);

        if options.is_read_later && !is_kept {
            picture.set_drawing(media(path) == Media::Svg);
        } else {
            picture.load();
        }
        Texture {
            store: Arc::clone(self),
            key,
            picture,
            is_kept,
        }
    }

    pub fn memory(&self, memory: Memory) -> usize {
        self.shelf().memory(memory)
    }

    /// Goes back to this size, without the pictures that were not shown for long.
    fn release(&self, shelf: &Shelf<H>, memory: Memory, limit: usize) {
        let pictures: Vec<_> = shelf.order.values().rev().collect();
        let pictures: Vec<_> = pictures.iter().map(|key| &shelf.files[key].1).collect();
        let size = |picture: &&Arc<Picture<H>>| {
            let stays = picture.is_required() || !picture.is_loaded();
            if stays {
                0
            } else {
                picture.memory(memory)
            }
        };
        let sizes: Vec<usize> = pictures.iter().map(size).collect();
        for index in to_release(&sizes, shelf.memory(memory), limit) {
            let picture = pictures[index];
            let name = String::from_utf8_lossy(picture.path());
            let (width, height) = picture.sizes().0;
            let text = format!("Cleanup memory\tReleased : {name}, {width}x{height}");
            self.shared.host.log(Level::Debug, &text);
            if memory != Memory::Pixels {
                picture.release_card();
            }
            picture.release_pixels();
        }
    }

    /// To call at each frame: it does something twice in a second.
    pub fn clean_up(&self) {
        let now = Instant::now();
        let mut shelf = self.shelf();
        let is_recent = |last: Instant| now - last < Duration::from_millis(500);
        if shelf.last_cleanup.is_some_and(is_recent) {
            return;
        }
        shelf.last_cleanup = Some(now);
        self.release(&shelf, Memory::Used, self.shared.host.max_memory());
        // A program of 32 bits has much less memory
        if cfg!(target_pointer_width = "32") {
            self.release(&shelf, Memory::Pixels, 250 * 1024 * 1024);
        }
    }

    /// Forgets the pictures that are not read yet. They are asked again when they are shown.
    pub fn clear_queue(&self) {
        *self.blank() = None;
        self.queue.clear();
    }

    pub fn queue_length(&self) -> usize {
        self.queue.len()
    }

    pub fn pause(&self, is_paused: bool) {
        self.queue.pause(is_paused);
    }

    /// The end of ES: waits for the threads.
    pub fn close(&self) {
        self.queue.close();
    }

    fn blank(&self) -> MutexGuard<'_, Option<Picture<H>>> {
        self.blank.lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn bind_blank(&self) {
        const SIZE: i32 = 8;
        let mut blank = self.blank();
        let picture = blank.get_or_insert_with(|| {
            let picture = Picture::new(&self.shared, &[], false, false);
            picture.show(Box::new([0; (SIZE * SIZE * 4) as usize]), (SIZE, SIZE));
            picture
        });
        picture.bind();
    }
}

impl<H: Host> Texture<H> {
    /// It is shown soon: it is read if it is not in memory, and stays there longer than the others.
    pub fn ask(&self) {
        if self.is_kept {
            if !self.picture.is_loaded() {
                self.picture.load();
            }
            return;
        }
        self.store.shelf().put_first(self.key);
        if !self.picture.is_loaded() {
            self.store.queue.add(&self.picture);
        }
    }

    /// The next drawing uses it, or nothing if it is not read yet. Returns whether it is there.
    pub fn bind(&self) -> bool {
        if self.is_kept {
            self.picture.bind();
            return true;
        }
        self.ask();
        let is_there = self.picture.bind();
        if !is_there {
            self.store.bind_blank();
        }
        is_there
    }

    /// It is not shown any more: it is not read if it still waits.
    pub fn cancel(&self) {
        self.store.queue.remove(&self.picture);
    }

    /// It is also shown in this size: it is read again now if it is too small.
    pub fn show_in(&self, limit: Limit) {
        if !self.store.shared.host.saves_memory() || (limit.size.0 <= 1.0 && limit.size.1 <= 1.0) {
            return;
        }
        self.picture.set_limit(limit);
        if self.picture.is_loaded() && !self.picture.has_enough_pixels() {
            self.picture.release();
            self.picture.load();
        }
    }

    pub fn grow(&self, asked: Pair<f32>) {
        self.picture.grow(asked);
    }

    /// Shows the content of a file. Only for a picture without a path, or that is kept.
    pub fn replace(&self, file: &[u8]) {
        if self.is_kept {
            self.picture.replace(file);
        }
    }

    /// Shows the pixels of a video. As above.
    pub fn show(&self, pixels: Pixels, size: Pair<i32>) {
        if self.is_kept {
            self.picture.show(pixels, size);
        }
    }

    /// The size it is kept in, then the one of its file, or 0 if it is not read yet.
    pub fn sizes(&self) -> (Pair<i32>, Pair<f32>) {
        if self.picture.is_loaded() {
            self.picture.sizes()
        } else {
            ((0, 0), (0.0, 0.0))
        }
    }

    pub fn is_loaded(&self) -> bool {
        self.picture.is_loaded()
    }

    pub fn is_repeated(&self) -> bool {
        self.picture.is_repeated()
    }

    pub fn is_drawing(&self) -> bool {
        self.picture.is_drawing()
    }

    /// Not for the pictures that are kept.
    pub fn set_required(&self, is_required: bool) {
        self.picture.set_required(is_required);
    }

    pub fn memory(&self, memory: Memory) -> usize {
        self.picture.memory(memory)
    }
}

impl<H: Host> Resource for Texture<H> {
    fn unload(&self) -> bool {
        self.picture.unload()
    }

    fn reload(&self) {
        self.ask();
    }
}

impl<H: Host> Drop for Texture<H> {
    fn drop(&mut self) {
        let mut shelf = self.store.shelf();
        shelf.kept.remove(&self.key);
        if let Some((place, _)) = shelf.files.remove(&self.key) {
            shelf.order.remove(&place);
        }
    }
}
