//! The threads that read the pictures, so that the screen does not wait for them.

use super::api::Host;
use super::picture::Picture;
use std::collections::VecDeque;
use std::sync::{Arc, Condvar, Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};

struct State<H: Host> {
    /// The last one that was asked is read first
    waiting: VecDeque<Arc<Picture<H>>>,
    read: Vec<Arc<Picture<H>>>,
    is_paused: bool,
    is_closed: bool,
}

struct Shared<H: Host> {
    state: Mutex<State<H>>,
    changed: Condvar,
}

pub struct Queue<H: Host> {
    shared: Arc<Shared<H>>,
    /// Started with the first picture
    threads: Mutex<Vec<JoinHandle<()>>>,
}

impl<H: Host> Shared<H> {
    fn lock(&self) -> MutexGuard<'_, State<H>> {
        self.state.lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn work(&self) {
        let mut state = self.lock();
        loop {
            let has_nothing = |state: &mut State<H>| {
                !state.is_closed && (state.is_paused || state.waiting.is_empty())
            };
            let waited = self.changed.wait_while(state, has_nothing);
            state = waited.unwrap_or_else(PoisonError::into_inner);
            if state.is_closed {
                return;
            }
            let Some(picture) = state.waiting.pop_front() else {
                continue;
            };
            if picture.is_loaded() {
                continue;
            }
            state.read.push(Arc::clone(&picture));
            drop(state);
            if !picture.load() {
                picture.delay_next_try();
            }
            state = self.lock();
            state.read.retain(|other| !Arc::ptr_eq(other, &picture));
        }
    }
}

impl<H: Host> State<H> {
    fn remove(&mut self, picture: &Arc<Picture<H>>) {
        self.waiting.retain(|other| !Arc::ptr_eq(other, picture));
    }
}

impl<H: Host> Queue<H> {
    pub fn new() -> Self {
        let state = State {
            waiting: VecDeque::new(),
            read: Vec::new(),
            is_paused: false,
            is_closed: false,
        };
        let shared = Shared {
            state: Mutex::new(state),
            changed: Condvar::new(),
        };
        Self {
            shared: Arc::new(shared),
            threads: Mutex::default(),
        }
    }

    fn threads(&self) -> MutexGuard<'_, Vec<JoinHandle<()>>> {
        self.threads.lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn start(&self) {
        let mut threads = self.threads();
        if !threads.is_empty() {
            return;
        }
        let count = thread::available_parallelism().map_or(2, |count| (count.get() / 2).max(2));
        for _ in 0..count {
            let shared = Arc::clone(&self.shared);
            let thread = thread::Builder::new().name("pictures".into());
            threads.extend(thread.spawn(move || shared.work()));
        }
    }

    /// Reads a picture as soon as possible, unless it is already read or cannot be.
    pub fn add(&self, picture: &Arc<Picture<H>>) {
        let mut state = self.shared.lock();
        let is_read = |state: &State<H>| state.read.iter().any(|other| Arc::ptr_eq(other, picture));
        if state.is_closed || picture.is_loaded() || picture.is_delayed() || is_read(&state) {
            return;
        }
        state.remove(picture);
        state.waiting.push_front(Arc::clone(picture));
        drop(state);
        self.shared.changed.notify_one();
        self.start();
    }

    pub fn remove(&self, picture: &Arc<Picture<H>>) {
        self.shared.lock().remove(picture);
    }

    pub fn clear(&self) {
        self.shared.lock().waiting.clear();
    }

    pub fn len(&self) -> usize {
        let state = self.shared.lock();
        state.waiting.len() + state.read.len()
    }

    /// No other picture is read until the end of the pause.
    pub fn pause(&self, is_paused: bool) {
        self.shared.lock().is_paused = is_paused;
        self.shared.changed.notify_all();
    }

    /// Waits for the pictures that are being read, and does not read any other.
    pub fn close(&self) {
        let mut state = self.shared.lock();
        state.is_closed = true;
        state.waiting.clear();
        drop(state);
        self.shared.changed.notify_all();
        for thread in self.threads().drain(..) {
            let _ = thread.join();
        }
    }
}
