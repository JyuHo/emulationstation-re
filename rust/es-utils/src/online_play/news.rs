//! Tells the server what happens in a match, in the background: it counts for the ranking when both players say the same.
//! One match at a time.

use super::{server, Host};
use crate::settings_page::tr;
use crate::text::replace;
use crate::versus_ranking::{self, Gain, Progress, Standing};
use crate::versus_watch::Follower;
use std::io;
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

/// A player who says nothing for a minute has left
const PAUSE: Duration = Duration::from_secs(20);
const RETRY: Duration = Duration::from_secs(10);
/// The server refuses who insists
const MOST_FAILURES: usize = 4;

/// Shows a message to the player
pub type Notify = Box<dyn Fn(&[u8]) + Send>;

#[derive(Clone, Default, PartialEq, Eq)]
struct News {
    progress: Progress,
    has_left: bool,
}

struct Shared {
    stops: AtomicBool,
    /// None once the emulator is closed: then the news are the last ones
    match_: Mutex<(Option<Follower>, News)>,
}

pub struct Reporter {
    shared: Arc<Shared>,
    thread: Option<JoinHandle<()>>,
}

impl Shared {
    fn state(&self) -> MutexGuard<'_, (Option<Follower>, News)> {
        self.match_.lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn read(&self) -> News {
        let (follower, news) = &mut *self.state();
        if let Some(follower) = follower {
            news.progress = follower.progress();
        }
        news.clone()
    }

    /// What the server knows then. None when it does not answer
    fn send(&self, host: &dyn Host, ticket: &[u8], news: &News) -> Option<Standing> {
        let Progress { results, stage } = &news.progress;
        let request = versus_ranking::news(ticket, results, *stage, news.has_left);
        let stops = || self.stops.load(SeqCst);
        let answer = server::ask(host, "/v1/news", &request, &stops).ok()?;
        versus_ranking::standing(&answer)
    }

    /// Something new at once, and otherwise from time to time
    fn work(&self, host: &dyn Host, ticket: &[u8]) -> Option<Gain> {
        let mut sent = News::default();
        let mut next = Instant::now();
        let mut failures = 0;
        while !self.stops.load(SeqCst) && failures < MOST_FAILURES {
            let news = self.read();
            if Instant::now() < next && (news == sent || failures > 0) {
                thread::sleep(Duration::from_millis(200));
                continue;
            }
            let pause = match self.send(host, ticket, &news) {
                Some(Standing::Over(gain)) => return Some(gain),
                Some(Standing::Unknown) => return None,
                Some(Standing::Open(_)) => {
                    failures = 0;
                    // once the player has left, the server makes its answer wait
                    if news.has_left {
                        Duration::from_secs(1)
                    } else {
                        PAUSE
                    }
                }
                None => {
                    failures += 1;
                    RETRY
                }
            };
            sent = news;
            next = Instant::now() + pause;
        }
        None
    }
}

fn tell(host: &dyn Host, gain: Gain) -> Vec<u8> {
    let points = host.translate(tr("%i points").text);
    let mut text = [&host.translate(tr("RANKING").text), &b": "[..]].concat();
    let rating = gain.rating.to_string();
    replace(&points, b"%i", rating.as_bytes(), |piece| {
        text.extend_from_slice(piece)
    });
    text.extend_from_slice(format!(" ({:+})", gain.change).as_bytes());
    text
}

impl Reporter {
    /// `ticket` is the one of the search.
    pub fn start(
        host: &'static dyn Host,
        ticket: &[u8],
        follower: Follower,
        notify: Notify,
    ) -> io::Result<Self> {
        let shared = Arc::new(Shared {
            stops: AtomicBool::new(false),
            match_: Mutex::new((Some(follower), News::default())),
        });
        let (own, ticket) = (Arc::clone(&shared), ticket.to_vec());
        let work = move || {
            let gain = own.work(host, &ticket);
            if let Some(gain) = gain.filter(|gain| gain.counted != 0 && !own.stops.load(SeqCst)) {
                notify(&tell(host, gain));
            }
        };
        let thread = thread::Builder::new().name("versus news".into());
        Ok(Reporter {
            thread: Some(thread.spawn(work)?),
            shared,
        })
    }

    /// The emulator is closed. The player is told later what it changed: the other one may still have something to say
    pub fn leave(&self) {
        self.shared.read();
        let (follower, news) = &mut *self.shared.state();
        *follower = None;
        news.has_left = true;
    }
}

impl Drop for Reporter {
    fn drop(&mut self) {
        self.shared.stops.store(true, SeqCst);
        if let Some(thread) = self.thread.take() {
            // a panic there was already printed
            drop(thread.join());
        }
    }
}
