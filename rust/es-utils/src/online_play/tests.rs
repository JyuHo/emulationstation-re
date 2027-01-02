use super::agreement::{host, join, load};
use super::news::Reporter;
use super::search::Search;
use super::wait::{Reply, Screen, Wait};
use super::*;
use crate::http::{IN_PROGRESS, IO_ERROR};
use crate::versus::tests::DEFINITION;
use crate::versus_room::Code;
use crate::versus_watch::{Messages, Watch};
use std::collections::VecDeque;
use std::fs;
use std::sync::atomic::{AtomicUsize, Ordering::SeqCst};
use std::sync::{Arc, Mutex};

const CODE: &[u8] = b"7K3F-9QMT";
const MATCHED: &str = r#"{"state":"matched","opponent":"Ana","code":"7K3F-9QMT","role":"host","relay":"madrid","ping":42}"#;

type Queue = Arc<Mutex<VecDeque<Message>>>;

/// One end of a relay made of two lists
struct Wire {
    inbox: Queue,
    other: Queue,
}

impl Socket for Wire {
    fn send(&mut self, message: &[u8]) -> bool {
        let mut other = self.other.lock().unwrap();
        other.push_back(Message::Packets(message.to_vec()));
        true
    }

    fn keep_alive(&mut self) {}

    fn receive(&mut self) -> Message {
        let next = self.inbox.lock().unwrap().pop_front();
        next.unwrap_or(Message::Nothing)
    }

    fn wait(&self, _other: Option<RawFd>, _time: Duration) {
        thread::sleep(Duration::from_millis(1));
    }
}

/// A site whose answers are written in advance. Without one, it does not answer.
struct FakeHost {
    folder: PathBuf,
    /// The page, the status and the content
    answers: Mutex<VecDeque<(&'static str, i32, String)>>,
    asked: Mutex<Vec<String>>,
    logged: Mutex<Vec<String>>,
    /// What the host and the guest receive
    ends: [Queue; 2],
    refusal: Mutex<Option<i64>>,
    files: Mutex<(bool, bool)>,
}

struct Answer(i32, String);

impl Sent for Answer {
    fn status(&self) -> i32 {
        self.0
    }
    fn percent(&self) -> i32 {
        -1
    }
    fn position(&self) -> i64 {
        -1
    }
    fn content(&self) -> Vec<u8> {
        self.1.clone().into_bytes()
    }
    fn error(&self) -> Vec<u8> {
        b"wrong".to_vec()
    }
    fn header(&self, _name: &[u8]) -> Vec<u8> {
        Vec::new()
    }
}

impl Host for FakeHost {
    fn log(&self, _level: Level, text: &[u8]) {
        let line = String::from_utf8_lossy(text).into_owned();
        self.logged.lock().unwrap().push(line);
    }
    fn translate(&self, text: &str) -> Vec<u8> {
        text.as_bytes().to_vec()
    }
    fn setting(&self, name: &str) -> Vec<u8> {
        let value: &[u8] = match name {
            "global.netplay.nickname" => b" Zoe ",
            "global.versus.server" => b"http://site",
            _ => b"",
        };
        value.to_vec()
    }
    fn change_setting(&self, _name: &str, _value: &[u8]) {}

    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a> {
        assert!(request.is_verified && !request.is_compressed && !request.is_quiet);
        assert_eq!(request.headers, [b"Content-Type: application/json"]);
        let address = String::from_utf8_lossy(request.address).into_owned();
        let page = address.strip_prefix("http://site").unwrap().to_owned();
        let mut answers = self.answers.lock().unwrap();
        let is_next = answers.front().is_some_and(|(next, ..)| *next == page);
        let answer = is_next.then(|| answers.pop_front()).flatten();
        let body = String::from_utf8_lossy(request.content);
        self.asked.lock().unwrap().push(format!("{page} {body}"));
        let (status, content) = answer.map_or((IN_PROGRESS, String::new()), |(_, status, text)| {
            (status, text)
        });
        Box::new(Answer(status, content))
    }

    fn connect(
        &self,
        address: &[u8],
        token: &[u8],
        _stops: &AtomicBool,
    ) -> Result<Box<dyn Socket>, (i64, Vec<u8>)> {
        assert!(address.starts_with(b"ws://site/v1/relay?room=") && token.is_empty());
        if let Some(status) = *self.refusal.lock().unwrap() {
            return Err((status, b"refused".to_vec()));
        }
        let own = usize::from(address.ends_with(b"side=join"));
        Ok(Box::new(Wire {
            inbox: Arc::clone(&self.ends[own]),
            other: Arc::clone(&self.ends[1 - own]),
        }))
    }

    fn program(&self, _versus: &Versus) -> Vec<u8> {
        crate::os::path_bytes(&self.folder.join("core.so")).into_owned()
    }
    fn definitions(&self) -> PathBuf {
        self.folder.join("versus")
    }
    fn find_game(&self, _versus: &Versus) -> Option<Game> {
        Some(self.game())
    }
    fn files(&self, _versus: &Versus, game: Option<&Game>) -> Files {
        let (are_right, are_different) = *self.files.lock().unwrap();
        Files {
            are_right: are_right && game.is_some(),
            are_different,
            advice: b"find the right one".to_vec(),
        }
    }
}

static COUNT: AtomicUsize = AtomicUsize::new(0);

impl FakeHost {
    fn new(answers: &[(&'static str, i32, &str)]) -> &'static Self {
        let number = COUNT.fetch_add(1, SeqCst);
        let name = format!("es-online-play-{}-{number}", std::process::id());
        let folder = std::env::temp_dir().join(name);
        fs::create_dir_all(folder.join("versus")).unwrap();
        fs::write(folder.join("core.so"), "core").unwrap();
        fs::write(folder.join("kof98.zip"), "game").unwrap();
        fs::write(folder.join("versus/kof98.json"), DEFINITION).unwrap();
        let answers = answers.iter();
        let answers = answers.map(|(page, status, text)| (*page, *status, (*text).to_owned()));
        Box::leak(Box::new(FakeHost {
            folder,
            answers: Mutex::new(answers.collect()),
            asked: Mutex::default(),
            logged: Mutex::default(),
            ends: [Queue::default(), Queue::default()],
            refusal: Mutex::default(),
            files: Mutex::new((true, false)),
        }))
    }

    fn game(&self) -> Game {
        Game {
            id: 1,
            path: crate::os::path_bytes(&self.folder.join("kof98.zip")).into_owned(),
        }
    }

    fn both_are_there(&self) {
        for end in &self.ends {
            let both = Message::Text(b"both".to_vec());
            end.lock().unwrap().push_back(both);
        }
    }

    /// Only the names of the pages
    fn pages(&self) -> Vec<String> {
        let asked = self.asked.lock().unwrap();
        let page = |line: &String| line.split(' ').next().unwrap().to_owned();
        asked.iter().map(page).collect()
    }
}

impl Drop for FakeHost {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.folder);
    }
}

/// A player who gives up when they read a text, or never
#[derive(Default)]
struct Page {
    gives_up_at: &'static str,
    has_given_up: AtomicBool,
    told: Mutex<Vec<String>>,
}

impl Page {
    fn until(text: &'static str) -> Self {
        Page {
            gives_up_at: text,
            ..Page::default()
        }
    }
}

impl Progress for Page {
    fn is_cancelled(&self) -> bool {
        self.has_given_up.load(SeqCst)
    }

    fn tell(&self, text: &[u8]) {
        let text = String::from_utf8_lossy(text).into_owned();
        if text == self.gives_up_at {
            self.has_given_up.store(true, SeqCst);
        }
        self.told.lock().unwrap().push(text);
    }
}

fn kof() -> Versus {
    Versus::read(DEFINITION.as_bytes()).unwrap()
}

fn code() -> Code {
    Code::read(CODE).unwrap()
}

fn text(reason: &[u8]) -> &str {
    std::str::from_utf8(reason).unwrap()
}

/// A search that has already measured the connection
fn search(fake: &'static FakeHost) -> Arc<Search> {
    Arc::new(Search::measured(fake, Arc::new(kof()), fake.game()))
}

#[test]
fn what_the_server_answers() {
    let fake = FakeHost::new(&[
        ("/v1/a", 200, "fine"),
        ("/v1/b", 429, ""),
        ("/v1/c", 500, ""),
        ("/v1/d", IO_ERROR, ""),
    ]);
    let ask = |page| server::ask(fake, page, b"{}", &|| false);
    assert_eq!(ask("/v1/a").unwrap(), b"fine");
    let wait = "Too many searches. Wait a minute, then try again.";
    assert_eq!(text(&ask("/v1/b").unwrap_err()), wait);
    for page in ["/v1/c", "/v1/d"] {
        assert_eq!(text(&ask(page).unwrap_err()), "The server does not answer");
    }
    assert!(server::ask(fake, "/v1/e", b"{}", &|| true)
        .unwrap_err()
        .is_empty());
    let logged = fake.logged.lock().unwrap();
    let lines = [
        "Versus: /v1/b: 429 wrong",
        "Versus: /v1/c: 500 wrong",
        "Versus: /v1/d: 3 wrong",
    ];
    assert_eq!(*logged, lines);
}

#[test]
fn a_player_who_gives_up_reads_nothing() {
    // the server does not answer: v4.0.0 said so, even to who gave up at that moment
    let fake = FakeHost::new(&[]);
    let page = Page::default();
    let search = search(fake);
    thread::scope(|scope| {
        let work = scope.spawn(|| search.find(&page));
        while fake.pages().is_empty() {
            thread::sleep(Duration::from_millis(1));
        }
        page.has_given_up.store(true, SeqCst);
        assert!(work.join().unwrap().unwrap_err().is_empty());
    });
    // there is nothing to leave
    assert_eq!(fake.pages(), ["/v1/search"]);

    let page = Page::until("LOOKING FOR A PLAYER");
    assert!(search.find(&page).unwrap_err().is_empty());
    assert_eq!(fake.pages().len(), 1);
}

#[test]
fn the_server_forgets_then_finds() {
    let fake = FakeHost::new(&[
        (
            "/v1/search",
            200,
            r#"{"ticket":"11111111111111111111111111111111"}"#,
        ),
        ("/v1/wait", 200, r#"{"state":"waiting"}"#),
        ("/v1/wait", 200, r#"{"state":"unknown"}"#),
        (
            "/v1/search",
            200,
            r#"{"ticket":"22222222222222222222222222222222"}"#,
        ),
        ("/v1/wait", 200, MATCHED),
        ("/v1/accept", 200, r#"{"state":"waiting"}"#),
        ("/v1/accept", 200, r#"{"state":"refused"}"#),
        ("/v1/leave", 200, ""),
    ]);
    let (search, page) = (search(fake), Page::default());
    search.find(&page).unwrap();
    let opponent = search.opponent().unwrap();
    assert_eq!(text(&server::label(&opponent)), "Ana (42 ms)");
    assert!(!search.accept(&page).unwrap());
    assert!(fake.answers.lock().unwrap().is_empty());
    let asked = fake.asked.lock().unwrap();
    assert_eq!(
        asked[4],
        r#"/v1/wait {"ticket":"22222222222222222222222222222222"}"#
    );
    assert_eq!(
        asked[7],
        r#"/v1/leave {"ticket":"22222222222222222222222222222222"}"#
    );
}

#[test]
fn a_wrong_ticket() {
    let fake = FakeHost::new(&[("/v1/search", 200, "{}")]);
    let error = search(fake).find(&Page::default()).unwrap_err();
    assert_eq!(text(&error), "The server does not answer");
}

#[test]
fn both_players_meet() {
    let fake = FakeHost::new(&[]);
    fake.both_are_there();
    let (versus, game, code) = (kof(), fake.game(), code());
    let patience = Duration::from_secs(10);
    let page = Page::default();
    thread::scope(|scope| {
        let code = &code;
        let guest = scope.spawn(move || join(fake, code, patience, &Page::default()));
        let waiting = scope.spawn(|| host(fake, &versus, &game, code, patience, &page));
        let joined = guest.join().unwrap();
        assert!(joined.error.is_empty() && joined.question.is_empty());
        assert_eq!(joined.game, Some(fake.game()));
        let (found, theirs) = joined.found.unwrap();
        assert_eq!(theirs.id, b"kof98");
        // RetroArch goes to the bridge, which goes to the tunnel
        let (port, bridge) = found.guest.as_ref().unwrap();
        assert_eq!(bridge.as_ref().unwrap().port(), found.port);
        assert!(*port != 0 && *port != found.port);

        thread::sleep(Duration::from_millis(100));
        assert!(!waiting.is_finished());
        found.accept();
        let met = waiting.join().unwrap().ok().unwrap();
        assert!(met.port != 0 && met.guest.is_none());
        assert_eq!(
            (&met.nickname[..], &met.password),
            (&b"Zoe"[..], &found.password)
        );
    });
}

#[test]
fn a_hello_just_before_the_end() {
    let fake = FakeHost::new(&[]);
    let hello = crate::versus_tunnel::Hello {
        is_ready: false,
        prints: Prints { game: 1, core: 2 },
        game: b"other",
    };
    let messages = [
        Message::Packets(hello.write()),
        Message::Closed(vec![15, 163]),
    ];
    fake.ends[1].lock().unwrap().extend(messages);
    let patience = Duration::from_secs(10);
    let joined = join(fake, &code(), patience, &Page::default());
    assert!(joined.found.is_none() && text(&joined.error).ends_with("other"));
    // 4003
    fake.ends[1]
        .lock()
        .unwrap()
        .push_back(Message::Closed(vec![15, 163]));
    let joined = join(fake, &code(), patience, &Page::default());
    assert_eq!(text(&joined.error), "Nobody came. Start the match again.");
}

#[test]
fn why_a_host_cannot_play() {
    let fake = FakeHost::new(&[]);
    let play = |milliseconds| {
        let patience = Duration::from_millis(milliseconds);
        let found = host(
            fake,
            &kof(),
            &fake.game(),
            &code(),
            patience,
            &Page::default(),
        );
        String::from_utf8(found.err().unwrap()).unwrap()
    };
    assert_eq!(play(60), "Nobody came. Start the match again.");
    *fake.refusal.lock().unwrap() = Some(503);
    let full = "The server cannot carry more matches today. Try again tomorrow.";
    assert_eq!(play(10_000), full);
    *fake.files.lock().unwrap() = (false, false);
    assert!(play(60).contains("find the right one"));
    let logged = fake.logged.lock().unwrap();
    assert_eq!(*logged, ["Versus: relay: 503 refused"]);
}

#[test]
fn the_definitions() {
    let fake = FakeHost::new(&[]);
    let write = |name: &str, text: &str| fs::write(fake.definitions().join(name), text).unwrap();
    write("z.JSON", &DEFINITION.replace("\"KOF\"", "\"A\""));
    write("bad.json", "{");
    write("note.txt", "{");
    let names = load(fake).into_iter().map(|versus| versus.name);
    assert_eq!(names.collect::<Vec<_>>(), [&b"A"[..], b"KOF"]);
    let logged = fake.logged.lock().unwrap();
    assert!(logged.len() == 1 && logged[0].contains("/bad.json: "));
}

#[test]
fn what_a_match_changes() {
    let over = r#"{"state":"over","counted":1,"rating":1016,"change":16}"#;
    let fake = FakeHost::new(&[
        ("/v1/news", 200, r#"{"state":"open"}"#),
        ("/v1/news", 200, over),
    ]);
    let duel = kof().duel.unwrap();
    let watch = Watch::start(&duel, 9, 0, Messages::default()).unwrap();
    let told = Arc::new(Mutex::new(Vec::new()));
    let own = Arc::clone(&told);
    let notify = Box::new(move |text: &[u8]| own.lock().unwrap().push(text.to_vec()));
    let reporter = Reporter::start(fake, b"one", watch.follower(), notify).unwrap();
    let until = |is_done: &dyn Fn() -> bool| {
        let end = Instant::now() + Duration::from_secs(10);
        while !is_done() && Instant::now() < end {
            thread::sleep(Duration::from_millis(5));
        }
    };
    until(&|| fake.pages().len() == 1);
    reporter.leave();
    watch.finish();
    until(&|| !told.lock().unwrap().is_empty());
    assert_eq!(*told.lock().unwrap(), [b"RANKING: 1016 points (+16)"]);
    assert!(fake.asked.lock().unwrap()[1].contains("true"));
}

#[test]
fn es_closes_during_a_match() {
    // the server never answers
    let fake = FakeHost::new(&[]);
    let duel = kof().duel.unwrap();
    let watch = Watch::start(&duel, 9, 0, Messages::default()).unwrap();
    let notify = Box::new(|_: &[u8]| panic!("nothing has changed"));
    let reporter = Reporter::start(fake, b"one", watch.follower(), notify).unwrap();
    while fake.pages().is_empty() {
        thread::sleep(Duration::from_millis(1));
    }
    let start = Instant::now();
    drop(reporter);
    assert!(start.elapsed() < Duration::from_secs(5));
    watch.finish();
}

/// Somebody who answers at once, or is not there
struct Somebody {
    answer: Reply,
    /// As `Reply`, by its number
    given: Arc<Mutex<Reply>>,
    told: Arc<Mutex<Vec<Vec<u8>>>>,
}

impl Screen for Somebody {
    fn is_away(&self) -> bool {
        false
    }
    fn notify(&self, text: &[u8]) {
        self.told.lock().unwrap().push(text.to_vec());
    }
    fn ask(&self) {
        *self.given.lock().unwrap() = self.answer;
    }
    fn reply(&self) -> Reply {
        *self.given.lock().unwrap()
    }
    fn close(&self) -> Reply {
        let mut given = self.given.lock().unwrap();
        let before = *given;
        if before == Reply::None {
            *given = Reply::Late;
        }
        before
    }
}

/// What the player reads, and if the search left the server
fn wait_for(answer: Reply, state: &str, is_cancelled: bool) -> (Vec<Vec<u8>>, bool) {
    let fake = FakeHost::new(&[
        (
            "/v1/search",
            200,
            r#"{"ticket":"11111111111111111111111111111111"}"#,
        ),
        ("/v1/wait", 200, state),
        ("/v1/leave", 200, ""),
    ]);
    let told = Arc::new(Mutex::new(Vec::new()));
    let screen = Box::new(Somebody {
        answer,
        given: Arc::new(Mutex::new(Reply::None)),
        told: Arc::clone(&told),
    });
    let wait = Wait::start(fake, screen, search(fake)).unwrap();
    if is_cancelled {
        while fake.pages().len() < 3 {
            thread::sleep(Duration::from_millis(1));
        }
        assert!(wait.is_for(b"kof98") && !wait.is_for(b"kof99"));
        wait.cancel();
        assert!(!wait.is_for(b"kof98"));
    }
    while wait.is_for(b"kof98") {
        thread::sleep(Duration::from_millis(1));
    }
    drop(wait);
    let told = told.lock().unwrap().clone();
    (told, fake.pages().contains(&"/v1/leave".to_owned()))
}

#[test]
fn a_search_in_the_background() {
    let start = Instant::now();
    assert_eq!(wait_for(Reply::Yes, MATCHED, false), (vec![], false));
    assert_eq!(wait_for(Reply::No, MATCHED, false), (vec![], true));
    assert!(start.elapsed() < Duration::from_secs(10));
}

#[test]
fn a_cancelled_search_in_the_background() {
    let waiting = r#"{"state":"waiting"}"#;
    let (told, has_left) = wait_for(Reply::No, waiting, true);
    assert!(told.is_empty() && has_left);
}
