//! The search of a game on a site: its requests, one after the other until one of them finds something.

use crate::host::{Level, Request, Sent};
use crate::http::{IN_PROGRESS, SUCCESS};
use crate::metadata::Id;
use crate::scraper_flow::{search_handle_step, SearchHandleStep};
use crate::scraper_host::Host;
use crate::scraper_medias::Progress;
use crate::scraper_requests::{effective_status, Asked, Dependencies, Step, Tries};
use crate::scraper_result::Field;
use crate::settings_page::{tr, Label};
use crate::text::remove_html_tags;
use std::collections::VecDeque;

/// A site has too many requests.
const TOO_MANY: Label = tr("Requests limit exceeded");

/// What a site says of a game.
#[derive(Debug, Default, PartialEq)]
pub struct Found {
    /// The name of the site
    pub scraper: &'static str,
    /// The fields are added to the ones that the game already has.
    pub keeps_game: bool,
    pub fields: Vec<Field>,
    /// The addresses, and the extensions of the files if they are known
    pub medias: Vec<(Id, Vec<u8>, Vec<u8>)>,
    /// The keys for the buttons of a pad
    pub p2k: Vec<u8>,
    /// Stored instead of the name of the result, for a site that only gives medias
    pub kept_name: Vec<u8>,
}

/// What is sent to a site.
#[derive(Clone, Default)]
pub struct Ask {
    pub address: Vec<u8>,
    pub headers: Vec<Vec<u8>>,
    /// Sent with POST, unless it is empty
    pub content: Vec<u8>,
    pub is_verified: bool,
    pub is_compressed: bool,
    /// An error is an usual answer.
    pub is_quiet: bool,
}

impl Ask {
    pub fn new(address: Vec<u8>) -> Self {
        Ask {
            address,
            ..Ask::default()
        }
    }

    pub fn send<'a>(&self, host: &'a dyn Host) -> Box<dyn Sent + 'a> {
        host.send(&Request {
            address: &self.address,
            file: b"",
            headers: self.headers.clone(),
            content: &self.content,
            is_verified: self.is_verified,
            is_compressed: self.is_compressed,
            is_quiet: self.is_quiet,
        })
    }

    /// Waits for the answer, or for what is wrong.
    pub fn wait(&self, host: &dyn Host) -> Result<Vec<u8>, Vec<u8>> {
        let sent = self.send(host);
        loop {
            match sent.status() {
                IN_PROGRESS => host.sleep(20),
                SUCCESS => return Ok(sent.content()),
                _ => return Err(sent.error()),
            }
        }
    }
}

/// What a site does once its answers are read.
#[derive(Debug, PartialEq, Eq)]
pub enum Next {
    Ends,
    /// It has other requests of its own.
    GoesOn,
}

/// What a site makes of its answers.
pub trait Site<'a>: Send {
    fn is_not_found(&self, status: i32) -> bool {
        status == 404
    }

    /// Looks at the main answer, that can name other ones to ask for.
    fn look(&mut self, _host: &'a dyn Host, _answer: &[u8], _more: &mut Dependencies) {}

    /// Reads all the answers. The error is for the player.
    fn read(
        &mut self,
        host: &'a dyn Host,
        answers: &Dependencies,
        found: &mut Vec<Found>,
    ) -> Result<Next, Vec<u8>>;

    /// Goes on with its own requests.
    fn update(&mut self, _host: &'a dyn Host, _found: &mut Vec<Found>) -> Next {
        Next::Ends
    }

    /// What the player reads of an error, if it is not what the site says.
    fn error(&self, _host: &dyn Host, _status: i32, _text: &[u8]) -> Option<Vec<u8>> {
        None
    }
}

/// The status of a request that had its answer, when what it says is wrong
const ANSWERED: i32 = SUCCESS;

/// A request to a site, and the ones that its answer asks for.
struct Running<'a> {
    host: &'a dyn Host,
    ask: Ask,
    sent: Box<dyn Sent + 'a>,
    tries: Tries,
    answers: Dependencies,
    site: Box<dyn Site<'a> + 'a>,
    is_read: bool,
}

impl Running<'_> {
    fn send(&mut self) {
        self.sent = self.ask.send(self.host);
    }

    fn update(&mut self, found: &mut Vec<Found>) -> Progress {
        if self.is_read {
            return match self.site.update(self.host, found) {
                Next::GoesOn => Progress::Goes,
                Next::Ends => Progress::Ended,
            };
        }
        let progress = self.look(found);
        let Progress::Failed(status, text) = progress else {
            return progress;
        };
        let other = self.site.error(self.host, status, &text);
        Progress::Failed(status, other.unwrap_or(text))
    }

    fn look(&mut self, found: &mut Vec<Found>) -> Progress {
        match self.tries.wait(self.host.now()) {
            Step::AskAgain => {
                let line = b"REQ_429_TOOMANYREQUESTS : Retrying";
                self.host.log(Level::Debug, line);
                self.send();
                return Progress::Goes;
            }
            Step::Look => {}
            _ => return Progress::Goes,
        }
        let status = self.sent.status();
        let retry_after = self.sent.header(b"Retry-After");
        let effective = effective_status(status, self.site.is_not_found(status));
        match self.tries.next(self.host.now(), effective, &retry_after) {
            Step::Read => self.read(found),
            Step::Leave => Progress::Ended,
            Step::TooMany => {
                let text = self.host.translate(TOO_MANY.text);
                Progress::Failed(429, text)
            }
            Step::Fail => Progress::Failed(status, remove_html_tags(&self.sent.error())),
            _ => Progress::Goes,
        }
    }

    /// An answer can need other ones, that are asked one after the other. The first one is read at the end.
    fn read(&mut self, found: &mut Vec<Found>) -> Progress {
        let answer = self.sent.content();
        if self.answers.store(&answer) {
            self.site.look(self.host, &answer, &mut self.answers);
        }
        if let Some(address) = self.answers.take_next() {
            self.ask.address = address;
            self.send();
            return Progress::Goes;
        }
        match self.site.read(self.host, &self.answers, found) {
            Ok(Next::Ends) => Progress::Ended,
            Ok(Next::GoesOn) => {
                self.is_read = true;
                Progress::Goes
            }
            Err(text) => Progress::Failed(ANSWERED, text),
        }
    }
}

/// The search of a game on a site. All its requests are sent at once.
pub struct Search<'a> {
    host: &'a dyn Host,
    asked: Asked,
    left: VecDeque<Running<'a>>,
    found: Vec<Found>,
    progress: Progress,
}

impl<'a> Search<'a> {
    /// `is_manual`: the player waits for the answer.
    pub fn new(host: &'a dyn Host, is_manual: bool) -> Self {
        Search {
            host,
            asked: if is_manual {
                Asked::OneGame
            } else {
                Asked::Games
            },
            left: VecDeque::new(),
            found: Vec::new(),
            progress: Progress::Goes,
        }
    }

    pub fn ask(&mut self, ask: Ask, site: impl Site<'a> + 'a) {
        self.ask_as(self.asked, ask, site);
    }

    /// The same, for a request that waits as long as it has to.
    pub fn ask_patiently(&mut self, ask: Ask, site: impl Site<'a> + 'a) {
        self.ask_as(Asked::Games, ask, site);
    }

    fn ask_as(&mut self, asked: Asked, ask: Ask, site: impl Site<'a> + 'a) {
        self.left.push_back(Running {
            host: self.host,
            sent: ask.send(self.host),
            ask,
            tries: Tries::new(asked),
            answers: Dependencies::new(),
            site: Box::new(site),
            is_read: false,
        });
    }

    pub fn found(&self) -> &[Found] {
        &self.found
    }

    pub fn take_first(&mut self) -> Option<Found> {
        (!self.found.is_empty()).then(|| self.found.swap_remove(0))
    }

    pub fn progress(&self) -> &Progress {
        &self.progress
    }

    pub fn update(&mut self) -> &Progress {
        let (is_ended, is_failed) = match self.progress {
            Progress::Goes => (false, false),
            Progress::Ended => (true, false),
            Progress::Failed(..) => (false, true),
        };
        let first = self.left.front_mut().filter(|_| !is_ended);
        let progress = first.map_or(Progress::Goes, |first| first.update(&mut self.found));
        let status = match progress {
            Progress::Goes => 0,
            Progress::Failed(..) => 1,
            Progress::Ended => 2,
        };
        let has_found = !self.found.is_empty();
        match search_handle_step(is_ended, is_failed, self.left.len(), status, has_found) {
            SearchHandleStep::Wait => {}
            SearchHandleStep::Fail => {
                if let Progress::Failed(status, text) = progress {
                    self.progress = Progress::Failed(status, remove_html_tags(&text));
                }
                self.left.clear();
            }
            SearchHandleStep::Pop => {
                self.left.pop_front();
            }
            SearchHandleStep::Clear => self.left.clear(),
            SearchHandleStep::PopAndDone
            | SearchHandleStep::ClearAndDone
            | SearchHandleStep::Done => {
                self.left.clear();
                self.progress = Progress::Ended;
            }
        }
        &self.progress
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::scraper_host::fake::{Answer, FakeHost};

    fn answer(status: i32, body: &'static str) -> Answer {
        Answer {
            status,
            body,
            headers: &[],
        }
    }

    /// Asks for the pages that its first answer names, and reads them.
    #[derive(Default)]
    struct Pages {
        /// How many times it goes on by itself.
        turns: u32,
    }

    impl<'a> Site<'a> for Pages {
        fn look(&mut self, _host: &'a dyn Host, answer: &[u8], more: &mut Dependencies) {
            for page in answer.split(|byte| *byte == b',').skip(1) {
                more.add(page, &[b"http://a/", page].concat());
            }
        }
        fn read(
            &mut self,
            host: &'a dyn Host,
            answers: &Dependencies,
            found: &mut Vec<Found>,
        ) -> Result<Next, Vec<u8>> {
            let text = [answers.response(b""), answers.response(b"2")].join(&b'+');
            host.log(Level::Info, &text);
            if text.starts_with(b"wrong") {
                return Err(b"<b>wrong</b> answer".to_vec());
            }
            if self.turns > 0 {
                return Ok(Next::GoesOn);
            }
            found.extend((!text.starts_with(b"none")).then(Found::default));
            Ok(Next::Ends)
        }
        fn update(&mut self, _host: &'a dyn Host, found: &mut Vec<Found>) -> Next {
            self.turns -= 1;
            if self.turns > 0 {
                return Next::GoesOn;
            }
            found.push(Found::default());
            Next::Ends
        }
        fn error(&self, _host: &dyn Host, status: i32, _text: &[u8]) -> Option<Vec<u8>> {
            (status == 401).then(|| b"no key".to_vec())
        }
    }

    /// Sends as many requests as there are numbers, and follows the search, one second at a time.
    fn follow(is_manual: bool, turns: &[u32], answers: &[Answer]) -> (String, Vec<String>) {
        let name = format!("search-{is_manual}-{turns:?}-{}", answers.len());
        let host = FakeHost::new(&name, &[], answers);
        let mut search = Search::new(&host, is_manual);
        for (place, turns) in turns.iter().enumerate() {
            let address = format!("http://a/search{place}").into_bytes();
            search.ask(Ask::new(address), Pages { turns: *turns });
        }
        let mut seconds = 0;
        while *search.update() == Progress::Goes && seconds < 1000 {
            host.sleep(1000);
            seconds += 1;
        }
        search.update(); // nothing changes after the end
        let end = match search.progress() {
            Progress::Goes => "goes".into(),
            Progress::Ended => "ended".into(),
            Progress::Failed(status, text) => {
                format!("{status} {}", String::from_utf8_lossy(text))
            }
        };
        let end = format!("{end}, {} found, {seconds} s", search.found().len());
        drop(search);
        (end, host.take_events())
    }

    #[test]
    fn until_something_is_found() {
        let answers = [
            answer(404, ""),
            answer(200, "one,2,3"),
            answer(200, "three"),
            answer(200, "page2"),
            answer(200, "page3"),
        ];
        let (end, events) = follow(true, &[0, 0, 0], &answers);
        assert!(end.starts_with("ended, 1 found"), "{end}");
        let expected = [
            "get http://a/search0",
            "get http://a/search1",
            "get http://a/search2",
            "closed",
            "get http://a/2",
            "closed",
            "get http://a/3",
            "closed",
            "Info one,2,3+page2",
            "closed",
            "closed",
        ];
        assert_eq!(events, expected);
        let (end, _) = follow(true, &[0], &[answer(200, "none")]);
        assert!(end.starts_with("ended, 0 found"), "{end}");
        let (end, _) = follow(true, &[], &[]);
        assert_eq!(end, "ended, 0 found, 0 s");
    }

    #[test]
    fn sites_that_go_on_by_themselves() {
        let (end, events) = follow(true, &[3, 0], &[answer(200, "a"), answer(200, "b")]);
        assert!(end.starts_with("ended, 1 found"), "{end}");
        assert_eq!(events.iter().filter(|event| *event == "Info a+").count(), 1);
        assert!(!events.contains(&"Info b+".into()));
    }

    #[test]
    fn errors() {
        for (status, body, expected) in [
            (500, "<p>Out of order</p>", "500 Out of order"),
            (401, "{}", "401 no key"),
            (200, "wrong", "200 wrong answer"),
        ] {
            let (end, _) = follow(true, &[0, 0], &[answer(status, body), answer(200, "b")]);
            assert!(end.starts_with(&format!("{expected}, 0 found")), "{end}");
        }
    }

    #[test]
    fn too_many_requests() {
        let busy = [429; 5].map(|status| answer(status, "busy"));
        // for a whole system, the same request is sent again, and the game is left out at the end
        let (end, events) = follow(false, &[0], &busy);
        assert!(end.starts_with("ended, 0 found, 73 s"), "{end}");
        let again = events
            .iter()
            .filter(|event| *event == "get http://a/search0");
        assert_eq!(again.count(), 5);
        let retries = events.iter().filter(|event| event.contains("Retrying"));
        assert_eq!(retries.count(), 4);
        // a player does not wait that long
        let (end, _) = follow(true, &[0], &busy);
        assert!(end.starts_with("429 [Requests limit exceeded]"), "{end}");
    }

    #[test]
    fn waiting_for_an_answer() {
        let host = FakeHost::new("wait", &[], &[answer(200, "yes"), answer(500, "no")]);
        let ask = Ask::new(b"http://a/token".to_vec());
        assert_eq!(ask.wait(&host), Ok(b"yes".to_vec()));
        assert_eq!(ask.wait(&host), Err(b"no".to_vec()));
    }
}
