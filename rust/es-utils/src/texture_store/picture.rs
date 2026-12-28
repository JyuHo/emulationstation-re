//! A picture: its pixels in the memory of ES, then on the graphics card.

use super::api::{Host, Level, New, Pixels};
use super::one_at_a_time::OneAtATime;
use crate::pictures::{drawing_pixels, drawing_size, Limit, Pair};
use crate::texture_memory::{needs_smaller_copies, used, Memory, Stored};
use crate::textures;
use std::mem;
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::time::{Duration, Instant};

/// What all the pictures share.
pub struct Shared<H> {
    pub host: H,
    /// The archives, documents and videos that a thread reads
    pub extracted: OneAtATime,
}

const NO_LIMIT: Limit = Limit {
    size: (0.0, 0.0),
    covers: false,
};

struct State {
    pixels: Option<Pixels>,
    /// The pixels are those of a video, that changes them
    is_external: bool,
    /// On the card, or 0
    id: u32,
    has_smaller_copies: bool,
    limit: Limit,
    size: Pair<i32>,
    /// The size in the file
    own: Pair<f32>,
    is_drawing: bool,
    /// The size a drawing (SVG) is drawn at the next time
    next: Pair<f32>,
}

/// It can be read by a thread while it is shown.
pub struct Picture<H: Host> {
    shared: Arc<Shared<H>>,
    path: Vec<u8>,
    is_smooth: bool,
    is_repeated: bool,
    state: Mutex<State>,
    /// Held while the picture is read, without `state`: what draws does not wait for it
    reading: Mutex<()>,
    next_try: Mutex<Option<Instant>>,
    is_required: Mutex<bool>,
}

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

fn is_same(a: Limit, b: Limit) -> bool {
    a.size == b.size && a.covers == b.covers
}

impl State {
    fn is_loaded(&self) -> bool {
        self.pixels.is_some() || self.id != 0
    }
}

impl<H: Host> Picture<H> {
    /// Without a path, its pixels are given.
    pub fn new(shared: &Arc<Shared<H>>, path: &[u8], is_repeated: bool, is_smooth: bool) -> Self {
        let state = State {
            pixels: None,
            is_external: false,
            id: 0,
            has_smaller_copies: false,
            limit: NO_LIMIT,
            size: (0, 0),
            own: (0.0, 0.0),
            is_drawing: false,
            next: (0.0, 0.0),
        };
        Self {
            shared: Arc::clone(shared),
            path: path.to_vec(),
            is_smooth,
            is_repeated,
            state: Mutex::new(state),
            reading: Mutex::new(()),
            next_try: Mutex::new(None),
            is_required: Mutex::new(false),
        }
    }

    pub fn path(&self) -> &[u8] {
        &self.path
    }

    pub(super) fn shared(&self) -> &Shared<H> {
        &self.shared
    }

    pub fn is_repeated(&self) -> bool {
        self.is_repeated
    }

    pub fn is_loaded(&self) -> bool {
        lock(&self.state).is_loaded()
    }

    /// The size it is kept in, then the one of its file.
    pub fn sizes(&self) -> (Pair<i32>, Pair<f32>) {
        let state = lock(&self.state);
        (state.size, state.own)
    }

    pub fn is_drawing(&self) -> bool {
        lock(&self.state).is_drawing
    }

    pub fn set_drawing(&self, is_drawing: bool) {
        lock(&self.state).is_drawing = is_drawing;
    }

    /// It stays in memory, even if there are too many pictures.
    pub fn is_required(&self) -> bool {
        *lock(&self.is_required)
    }

    pub fn set_required(&self, is_required: bool) {
        *lock(&self.is_required) = is_required;
    }

    /// A picture that cannot be read is asked again at every frame: it is only tried again after a while.
    pub fn delay_next_try(&self) {
        *lock(&self.next_try) = Some(Instant::now() + Duration::from_secs(5));
    }

    pub fn is_delayed(&self) -> bool {
        lock(&self.next_try).is_some_and(|next| Instant::now() < next)
    }

    fn has_smaller_copies(&self, state: &State) -> bool {
        // Not for what is updated at every frame, nor for what changes its place in the picture
        let is_kept =
            !self.path.is_empty() && !state.is_external && self.is_smooth && !self.is_repeated;
        needs_smaller_copies(&self.path, state.size, is_kept)
    }

    pub fn memory(&self, memory: Memory) -> usize {
        let state = lock(&self.state);
        let stored = Stored {
            size: state.size,
            has_pixels: state.pixels.is_some(),
            is_on_card: state.id != 0,
            has_smaller_copies: state.has_smaller_copies,
            needs_smaller_copies: self.has_smaller_copies(&state),
        };
        used(&stored, memory)
    }

    /// The next drawing uses it. Returns false if there is nothing to show.
    pub fn bind(&self) -> bool {
        let host = &self.shared.host;
        let mut state = lock(&self.state);
        if state.id != 0 {
            host.bind(state.id);
            return true;
        }
        let has_smaller_copies = self.has_smaller_copies(&state);
        let Some(pixels) = state.pixels.as_ref().filter(|_| state.size != (0, 0)) else {
            host.bind(0);
            return false;
        };
        let new = New {
            size: state.size,
            is_smooth: self.is_smooth,
            is_repeated: self.is_repeated,
            has_smaller_copies,
        };
        state.id = host.create(new, (**pixels).as_ref());
        if state.id == 0 {
            return false;
        }
        state.has_smaller_copies = has_smaller_copies;
        state.pixels = None;
        true
    }

    /// Leaves both memories, once it is read if a thread does it. Returns false if it was in none.
    pub fn unload(&self) -> bool {
        let _reading = lock(&self.reading);
        let is_loaded = self.is_loaded();
        if is_loaded {
            self.release();
        }
        is_loaded
    }

    /// Leaves the memory of the card.
    pub fn release_card(&self) {
        let mut state = lock(&self.state);
        let id = mem::take(&mut state.id);
        if id != 0 {
            self.shared.host.destroy(id);
            state.has_smaller_copies = false;
        }
    }

    pub fn release_pixels(&self) {
        lock(&self.state).pixels = None;
    }

    pub fn release(&self) {
        self.release_card();
        self.release_pixels();
    }

    /// The size it is shown in. A smaller one does not replace a larger one. It is kept even if the pictures are read in
    /// the size of their file: the drawings use it.
    pub fn set_limit(&self, limit: Limit) {
        let mut state = lock(&self.state);
        if textures::is_larger_limit(state.own, state.limit, limit) {
            state.limit = limit;
        }
    }

    pub(super) fn limit(&self) -> Limit {
        lock(&self.state).limit
    }

    pub fn has_enough_pixels(&self) -> bool {
        let state = lock(&self.state);
        !self.shared.host.saves_memory()
            || textures::has_enough_pixels(state.size, state.own, state.limit)
    }

    /// It is shown in this size: it is read again if it is too small. Returns false if nothing changes.
    pub fn grow(&self, asked: Pair<f32>) -> bool {
        let host = &self.shared.host;
        let mut state = lock(&self.state);
        let is_loaded = state.is_loaded();
        if state.is_drawing {
            let size = if is_loaded { state.own } else { state.next };
            if !textures::grow_drawing(size, asked, &mut state.next) {
                return false;
            }
        } else {
            let (size, own) = (state.size, state.own);
            if !host.saves_memory()
                || !textures::grow_picture(size, own, asked, host.screen(), &mut state.limit)
            {
                return false;
            }
        }
        // The first time it is read will use it
        if !is_loaded {
            return true;
        }

        let (width, height) = state.size;
        drop(state);
        let text = format!(
            "Requested image size too small. Reloading image from ({width}, {height}) to ({}, {})",
            asked.0, asked.1
        );
        host.log(Level::Debug, &text);
        self.release();
        self.load();
        self.is_loaded()
    }

    /// Replaces it with the pixels of a file.
    pub fn replace(&self, file: &[u8]) {
        self.release();
        self.read_picture(file, -1);
    }

    /// Shows the pixels of a video, that are kept by the caller until the next ones.
    pub fn show(&self, pixels: Pixels, size: Pair<i32>) {
        let host = &self.shared.host;
        let mut state = lock(&self.state);
        let has_new_size = state.size != size;
        state.size = size;
        state.own = (size.0 as f32, size.1 as f32);
        state.is_external = true;
        if state.id != 0 {
            let bytes = (*pixels).as_ref();
            if has_new_size || state.has_smaller_copies {
                host.destroy(state.id);
                let new = New {
                    size,
                    is_smooth: self.is_smooth,
                    is_repeated: self.is_repeated,
                    has_smaller_copies: false,
                };
                state.id = host.create(new, bytes);
                state.has_smaller_copies = false;
            } else {
                host.update(state.id, size, bytes);
            }
        }
        state.pixels = Some(pixels);
    }

    /// Reads a picture. The size it is shown in is read once, before.
    pub(super) fn read_picture(&self, file: &[u8], index: i32) -> bool {
        if file.is_empty() {
            return false;
        }
        let host = &self.shared.host;
        let _reading = lock(&self.reading);
        let screen = host.screen();
        let mut limit = Limit {
            size: (screen.0 as f32, screen.1 as f32),
            covers: false,
        };
        {
            let state = lock(&self.state);
            if state.is_loaded() {
                return true;
            }
            if host.saves_memory() && textures::is_limit_used(state.limit, screen) {
                limit = state.limit;
            }
        }

        let Some(decoded) = host.decode(file, index, limit) else {
            let path = String::from_utf8_lossy(&self.path);
            let text = format!("Could not initialize texture from memory, invalid data!  (file path: {path}, reported size: {})", file.len());
            host.log(Level::Error, &text);
            return false;
        };

        let mut state = lock(&self.state);
        if !state.is_loaded() {
            state.own = (decoded.own.0 as f32, decoded.own.1 as f32);
            state.size = decoded.size;
            state.is_drawing = false;
            state.is_external = false;
            state.pixels = Some(decoded.pixels);
        }
        true
    }

    /// Reads a drawing (SVG).
    pub(super) fn read_drawing(&self, file: &[u8]) -> bool {
        let host = &self.shared.host;
        let _reading = lock(&self.reading);
        if self.is_loaded() {
            return true;
        }

        let mut asked = (NO_LIMIT, (0.0, 0.0));
        let (mut own, mut size) = ((0.0, 0.0), (0, 0));
        let pixels = host.draw(file, &mut |of_file| {
            let state = lock(&self.state);
            asked = (state.limit, state.next);
            drop(state);
            let (limit, next) = asked;
            let limit = (limit.size.0 > 1.0 || limit.size.1 > 1.0).then_some(limit);
            own = drawing_size(of_file, (next != (0.0, 0.0)).then_some(next), limit);
            size = drawing_pixels(of_file, own, limit, host.screen());
            if size.0 == 0 || size.1 == 0 {
                host.log(Level::Error, "Error parsing SVG image size.");
                return None;
            }
            Some(size)
        });
        let Some(pixels) = pixels else {
            return false;
        };

        let mut state = lock(&self.state);
        if !state.is_loaded() {
            state.own = own;
            // A size that was asked since then stays for the next time
            if state.next == asked.1 && is_same(state.limit, asked.0) {
                state.next = own;
            }
            state.size = size;
            state.pixels = Some(Box::new(pixels));
        }
        true
    }
}

impl<H: Host> Drop for Picture<H> {
    fn drop(&mut self) {
        self.release_card();
    }
}
