//! The scrape of a whole list of games in the background.

use crate::host::Level;
use crate::metadata::Id;
use crate::scraper::Kind;
use crate::scraper_flow::{is_fatal_error, progress, thread_count};
use crate::scraper_host::Host;
use crate::scraper_medias::{Game, Media, Medias, Progress};
use crate::scraper_search_run::{Found, Search};
use crate::scraper_sites::{Query, Sites};
use crate::settings_page::{tr, Label};
use std::collections::BTreeMap;
use std::ops::Range;
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::{Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};

const ICON: &str = "\u{F03E} ";
const SCRAPING: Label = tr("SCRAPING");
const FINISHED: Label = tr("SCRAPING FINISHED");
const APPLY: Label = tr("UPDATE GAMELISTS TO APPLY CHANGES.");
const FAILED: Label = tr("SCRAPE FAILED");
const ERROR: Label = tr("AN ERROR OCCURRED");

/// The games of the list, and what the player sees of them. A game is its place in the list.
pub trait Games: Send {
    fn count(&self) -> usize;
    /// With its system
    fn name(&self, game: usize) -> Vec<u8>;
    /// Gives what a site is asked to `ask`.
    fn query(&self, game: usize, ask: &mut dyn FnMut(&Query));
    /// The folder of its system
    fn root(&self, game: usize) -> Vec<u8>;
    /// What the game already has
    fn field(&self, game: usize, id: Id) -> Vec<u8>;
    /// The files of the game can be replaced, if the player wants it too.
    fn replaces(&self, game: usize) -> bool;

    fn keep(&self, game: usize, found: &Found);
    fn keep_nothing(&self, game: usize);

    fn show(&self, title: &[u8], game: &[u8], percent: i32);
    /// A message that the player has to close
    fn fail(&self, text: &[u8]);
    /// A message that goes away
    fn end(&self, text: &[u8]);
}

enum Work<'a> {
    Searches(Search<'a>),
    Downloads(Box<(Found, Medias<'a>)>),
}

/// Looks for one game at a time.
struct Worker<'a> {
    number: usize,
    game: usize,
    work: Work<'a>,
}

enum Step {
    Goes,
    Ended(Option<Found>),
    Failed(i32, Vec<u8>),
}

struct List<'a, 'h> {
    host: &'a dyn Host,
    sites: &'a Sites<'h>,
    kind: Kind,
    games: Box<dyn Games + 'a>,
    /// The games that wait
    left: Range<usize>,
    workers: Vec<Worker<'a>>,
}

/// The status and the text of a step that is over.
fn outcome(progress: &Progress) -> Option<(i32, &[u8])> {
    match progress {
        Progress::Goes => None,
        Progress::Ended => Some((200, b"done")),
        Progress::Failed(status, text) => Some((*status, text)),
    }
}

impl<'a> List<'a, '_> {
    fn log(&self, level: Level, pieces: &[&[u8]]) {
        self.host.log(level, &pieces.concat());
    }

    fn text(&self, label: Label) -> Vec<u8> {
        self.host.translate(label.text)
    }

    /// Starts to look for the next game, if there is one. `workers`: how many of them work, with this one.
    fn next(&mut self, number: usize, workers: usize) -> Result<Option<Worker<'a>>, Vec<u8>> {
        let Some(game) = self.left.next() else {
            return Ok(None);
        };
        let name = self.games.name(game);
        let thread = format!("[Thread {number}] ProcessNextGame : ");
        self.log(Level::Info, &[thread.as_bytes(), &name]);

        let mut search = Err(Vec::new());
        let (sites, kind) = (self.sites, self.kind);
        let mut ask = |query: &Query| search = sites.search(kind, query);
        self.games.query(game, &mut ask);
        let work = Work::Searches(search?);

        let total = self.games.count();
        let progress = progress(total as i32, self.left.len(), workers);
        let place = format!(" {}/{total}", progress.current);
        let title = [ICON.as_bytes(), &self.text(SCRAPING), place.as_bytes()].concat();
        self.games.show(&title, &name, progress.percent);
        Ok(Some(Worker { number, game, work }))
    }

    fn download(&self, game: usize, found: &Found) -> (Medias<'a>, Vec<(Id, Vec<u8>)>) {
        // the last address is the one of a media that is there twice
        let medias = found.medias.iter();
        let medias: BTreeMap<u8, _> = medias.map(|media| (media.0 as u8, media)).collect();
        let medias = medias.into_values().map(|media| {
            let current = self.games.field(game, media.0);
            (media, current)
        });
        let medias: Vec<_> = medias.collect();
        let medias: Vec<_> = medias
            .iter()
            .map(|((id, url, format), current)| Media {
                id: *id,
                url,
                format,
                current,
            })
            .collect();

        let mut path = Vec::new();
        let mut keep = |query: &Query| path = query.path.to_vec();
        self.games.query(game, &mut keep);
        let (root, replaces) = (self.games.root(game), self.games.replaces(game));
        let place = Game {
            root: &root,
            path: &path,
        };
        let mut files = Vec::new();
        let mut give = |id: Id, file: &[u8]| files.push((id, file.to_vec()));
        let medias = Medias::new(self.host, &place, &medias, replaces, &mut give);
        (medias, files)
    }

    fn update(&self, worker: &mut Worker<'a>) -> Step {
        let thread = format!("[Thread {}] ", worker.number);
        if let Work::Searches(search) = &mut worker.work {
            let Some((status, text)) = outcome(search.update()) else {
                return Step::Goes;
            };
            let line = format!("{thread}ThreadedScraper::SearchResponse : {status} ");
            self.log(Level::Info, &[line.as_bytes(), text]);
            if let Progress::Failed(status, text) = search.progress() {
                return Step::Failed(*status, text.clone());
            }
            let Some(mut found) = search.take_first() else {
                return Step::Ended(None);
            };
            if found.medias.iter().all(|(_, url, _)| url.is_empty()) {
                return Step::Ended(Some(found));
            }
            if !found.kept_name.is_empty() {
                let name = std::mem::take(&mut found.kept_name);
                found.fields.push((Id::Name, name));
            }
            let (medias, files) = self.download(worker.game, &found);
            add(&mut found, files);
            worker.work = Work::Downloads(Box::new((found, medias)));
        }

        let Work::Downloads(download) = &mut worker.work else {
            return Step::Goes;
        };
        let (found, medias) = &mut **download;
        let mut files = Vec::new();
        let progress = medias.update(&mut |id, file| files.push((id, file.to_vec())));
        add(found, files);
        let Some((_, text)) = outcome(&progress) else {
            return Step::Goes;
        };
        self.log(
            Level::Info,
            &[thread.as_bytes(), b"ResolveResponse : ", text],
        );
        match progress {
            Progress::Failed(status, text) => Step::Failed(status, text),
            _ => Step::Ended(Some(std::mem::take(found))),
        }
    }

    fn keep(&self, game: usize, found: Option<Found>) {
        self.log(Level::Debug, &[b"ThreadedScraper::acceptResult >>"]);
        let has_name = |found: &Found| {
            let names = found.fields.iter().filter(|(id, _)| *id == Id::Name);
            match names.last() {
                Some((_, name)) => !name.is_empty(),
                None => found.keeps_game && !self.games.field(game, Id::Name).is_empty(),
            }
        };
        match found.filter(has_name) {
            Some(found) => {
                self.games.keep(game, &found);
                self.log(Level::Debug, &[b"ThreadedScraper::acceptResult <<"]);
            }
            None => self.games.keep_nothing(game),
        }
    }

    /// Looks at each worker. Whether one of them was done with a game, or why nothing else can be looked for.
    fn turn(&mut self, is_stopped: &AtomicBool) -> Result<bool, Vec<u8>> {
        let mut is_done = false;
        let mut place = 0;
        while place < self.workers.len() && !is_stopped.load(SeqCst) {
            let mut worker = self.workers.remove(place);
            let next = match self.update(&mut worker) {
                Step::Goes => Some(worker),
                Step::Failed(status, text) if is_fatal_error(status) => return Err(text),
                step => {
                    if let Step::Ended(found) = step {
                        self.keep(worker.game, found);
                    } // the other errors are in the log
                    is_done = true;
                    self.next(worker.number, self.workers.len() + 1)?
                }
            };
            if let Some(next) = next {
                self.workers.insert(place, next);
                place += 1;
            }
        }
        Ok(is_done)
    }

    fn run(mut self, is_stopped: &AtomicBool) {
        while !is_stopped.load(SeqCst) {
            match self.turn(is_stopped) {
                Ok(_) if self.workers.is_empty() => {
                    self.log(Level::Debug, &[b"ThreadedScraper::finished"]);
                    break;
                }
                Ok(true) => {}
                Ok(false) => self.host.sleep(10),
                Err(text) => {
                    let text = [&self.text(FAILED), b" : ".as_slice(), &text].concat();
                    return self.games.fail(&text);
                }
            }
        }
        let (finished, apply) = (self.text(FINISHED), self.text(APPLY));
        let text = [ICON.as_bytes(), &finished, b". ", &apply].concat();
        self.games.end(&text);
    }
}

fn add(found: &mut Found, files: Vec<(Id, Vec<u8>)>) {
    let files = files.into_iter().filter(|(_, file)| !file.is_empty());
    found.fields.extend(files);
}

/// The text for the player if the first games cannot be looked for.
fn start_list<'a, 'h>(
    host: &'a dyn Host,
    sites: &'a Sites<'h>,
    kind: Kind,
    games: Box<dyn Games + 'a>,
) -> Result<List<'a, 'h>, Vec<u8>> {
    let error = |text: Vec<u8>| [host.translate(ERROR.text), b" :\r\n".to_vec(), text].concat();
    let threads = sites.threads(kind).map_err(error)?;
    let mut list = List {
        host,
        sites,
        kind,
        left: 0..games.count(),
        games,
        workers: Vec::new(),
    };
    for number in 0..usize::try_from(thread_count(threads)).unwrap_or(1) {
        let next = list.next(number, number + 1).map_err(error)?;
        list.workers.extend(next);
    }
    Ok(list)
}

static THREAD: Mutex<Option<JoinHandle<()>>> = Mutex::new(None);
static IS_RUNNING: AtomicBool = AtomicBool::new(false);
static IS_STOPPED: AtomicBool = AtomicBool::new(false);

fn thread() -> MutexGuard<'static, Option<JoinHandle<()>>> {
    THREAD.lock().unwrap_or_else(PoisonError::into_inner)
}

pub fn is_running() -> bool {
    IS_RUNNING.load(SeqCst)
}

/// Looks for the games in the background, unless another list goes on. The error is for the player.
pub fn start(
    host: &'static dyn Host,
    sites: &'static Sites<'static>,
    kind: Kind,
    games: Box<dyn Games>,
) -> Result<(), Vec<u8>> {
    if is_running() {
        return Ok(());
    }
    let list = start_list(host, sites, kind, games)?;
    IS_STOPPED.store(false, SeqCst);
    IS_RUNNING.store(true, SeqCst);
    *thread() = Some(thread::spawn(move || {
        list.run(&IS_STOPPED);
        IS_RUNNING.store(false, SeqCst);
    }));
    Ok(())
}

/// The list ends as soon as it can.
pub fn stop() {
    IS_STOPPED.store(true, SeqCst);
}

/// At the end of ES: nothing uses the games after that.
pub fn stop_and_wait() {
    stop();
    let thread = thread().take();
    if let Some(thread) = thread {
        let _ = thread.join();
    }
}

#[cfg(test)]
mod tests;
