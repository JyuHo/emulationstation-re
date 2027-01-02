//! Looks for an opponent while the player does something else, then asks them if they want to play now. One search at a
//! time.

use super::search::Search;
use super::{say, Host, Progress};
use crate::settings_page::tr;
use std::io;
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::Arc;
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

const LONGEST: Duration = Duration::from_secs(60 * 60);
/// To answer the question: the server waits 35 seconds
const PATIENCE: Duration = Duration::from_secs(25);

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Reply {
    None,
    Yes,
    No,
    /// Written by who waits for the answer
    Late,
}

/// What the player sees of it
pub trait Screen: Send {
    /// The interface stops during a game, and when it sleeps: the player cannot answer
    fn is_away(&self) -> bool;
    fn notify(&self, text: &[u8]);
    /// Opens the page of the question. When the player accepts, it goes on with the search
    fn ask(&self);
    fn reply(&self) -> Reply;
    /// It is too late, if there is no reply yet. Gives the one before
    fn close(&self) -> Reply;
}

#[derive(Default)]
struct Shared {
    is_cancelled: AtomicBool,
    is_over: AtomicBool,
}

pub struct Wait {
    id: Vec<u8>,
    shared: Arc<Shared>,
    thread: Option<JoinHandle<()>>,
}

/// The search stops, for the server, as soon as the player is away
struct Background<'a> {
    screen: &'a dyn Screen,
    is_over: &'a dyn Fn() -> bool,
}

impl Progress for Background<'_> {
    fn is_cancelled(&self) -> bool {
        (self.is_over)() || self.screen.is_away()
    }

    fn tell(&self, _text: &[u8]) {}
}

impl Shared {
    fn is_cancelled(&self) -> bool {
        self.is_cancelled.load(SeqCst)
    }

    fn work(&self, host: &dyn Host, screen: &dyn Screen, search: &Search) {
        let end = Instant::now() + LONGEST;
        let is_over = || self.is_cancelled() || Instant::now() > end;
        let progress = Background {
            screen,
            is_over: &is_over,
        };
        let mut reason = Vec::new();
        while !is_over() && reason.is_empty() {
            if screen.is_away() {
                thread::sleep(Duration::from_millis(200));
                continue;
            }
            match search.find(&progress) {
                Ok(()) => return self.ask(host, screen, search),
                Err(why) => reason = why,
            }
        }
        if self.is_cancelled() {
            return;
        }
        if reason.is_empty() {
            reason = say(host, tr("Nobody for an hour: the search has stopped."));
        }
        screen.notify(&reason);
    }

    fn ask(&self, host: &dyn Host, screen: &dyn Screen, search: &Search) {
        screen.ask();
        let end = Instant::now() + PATIENCE;
        while screen.reply() == Reply::None && Instant::now() < end && !self.is_cancelled() {
            thread::sleep(Duration::from_millis(50));
        }
        let reply = screen.close();
        if reply == Reply::None && !self.is_cancelled() {
            let late = tr("You did not answer: the search has stopped.");
            screen.notify(&say(host, late));
        }
        if reply != Reply::Yes {
            search.leave();
        }
    }
}

impl Wait {
    pub fn start(
        host: &'static dyn Host,
        screen: Box<dyn Screen>,
        search: Arc<Search>,
    ) -> io::Result<Self> {
        let shared = Arc::new(Shared::default());
        let own = Arc::clone(&shared);
        let id = search.versus().id.clone();
        let work = move || {
            own.work(host, &*screen, &search);
            own.is_over.store(true, SeqCst);
        };
        let thread = thread::Builder::new().name("versus search".into());
        Ok(Wait {
            id,
            shared,
            thread: Some(thread.spawn(work)?),
        })
    }

    pub fn is_for(&self, id: &[u8]) -> bool {
        self.id == id && !self.shared.is_cancelled() && !self.shared.is_over.load(SeqCst)
    }

    /// Does not wait for its end
    pub fn cancel(&self) {
        self.shared.is_cancelled.store(true, SeqCst);
    }
}

impl Drop for Wait {
    fn drop(&mut self) {
        self.cancel();
        if let Some(thread) = self.thread.take() {
            // a panic there was already printed
            drop(thread.join());
        }
    }
}
