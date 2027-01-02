//! The challenges and the rankings, with a site whose answers are written in advance

use super::challenges::{load, synchronize, Folders, List, Ranking, Source};
use super::rankings::{Best, BestPlayers, Players};
use super::*;
use crate::challenge_history::{entries, Rival};
use crate::challenge_run::Goal;
use crate::http::{IN_PROGRESS, IO_ERROR, SUCCESS};
use std::fs;
use std::sync::Mutex;

const NAME: &str = "global.online.name";
const KEY_TEXT: &str = "7K3F-9QMT-C0DE-A1B2-X8YZ";

/// What was asked: the address, the headers and the content
type Asked = (String, Vec<String>, String);

#[derive(Default)]
struct Site {
    settings: Vec<(&'static str, &'static str)>,
    /// The page, the status and the content
    answers: Mutex<Vec<(&'static str, i32, String)>>,
    asked: Mutex<Vec<Asked>>,
    logged: Mutex<Vec<String>>,
    /// A file that something else removes meanwhile
    removed: Option<PathBuf>,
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
        b"refused".to_vec()
    }
    fn header(&self, _name: &[u8]) -> Vec<u8> {
        Vec::new()
    }
}

fn string(text: &[u8]) -> String {
    String::from_utf8_lossy(text).into_owned()
}

impl Host for Site {
    fn log(&self, level: Level, text: &[u8]) {
        assert!(matches!(level, Level::Warning));
        self.logged.lock().unwrap().push(string(text));
    }
    fn translate(&self, text: &str) -> Vec<u8> {
        text.as_bytes().to_vec()
    }
    fn setting(&self, name: &str) -> Vec<u8> {
        let mut settings = self.settings.iter();
        let found = settings.find(|(known, _)| *known == name);
        found.map_or("", |(_, value)| value).as_bytes().to_vec()
    }
    fn change_setting(&self, name: &str, _value: &[u8]) {
        panic!("{name} changes");
    }

    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a> {
        assert!(request.is_verified && !request.is_quiet && request.file.is_empty());
        let address = string(request.address);
        // only the server of the player compresses
        assert_eq!(request.is_compressed, address.starts_with("http://mine/"));
        if let Some(file) = &self.removed {
            // a folder takes its name
            let _ = fs::remove_file(file);
            let _ = fs::create_dir(file);
        }
        let headers = request.headers.iter().map(|line| string(line)).collect();
        let mut answers = self.answers.lock().unwrap();
        let next = answers.iter().position(|(page, ..)| address == *page);
        let answer = next.map(|place| answers.remove(place));
        let asked = (address, headers, string(request.content));
        self.asked.lock().unwrap().push(asked);
        let (_, status, content) = answer.unwrap_or(("", IN_PROGRESS, String::new()));
        Box::new(Answer(status, content))
    }

    fn connect(
        &self,
        _address: &[u8],
        _token: &[u8],
        _stops: &AtomicBool,
    ) -> Result<Box<dyn Socket>, (i64, Vec<u8>)> {
        Err((0, Vec::new()))
    }
    fn program(&self, _versus: &Versus) -> Vec<u8> {
        Vec::new()
    }
    fn definitions(&self) -> PathBuf {
        PathBuf::new()
    }
    fn find_game(&self, _versus: &Versus) -> Option<Game> {
        None
    }
    fn files(&self, _versus: &Versus, _game: Option<&Game>) -> Files {
        Files::default()
    }
}

impl Site {
    fn new(settings: &[(&'static str, &'static str)]) -> Self {
        Site {
            settings: [settings, &[("global.versus.server", "http://site")]].concat(),
            ..Site::default()
        }
    }

    fn answer(&self, page: &'static str, status: i32, content: &str) {
        let answer = (page, status, content.to_owned());
        self.answers.lock().unwrap().push(answer);
    }

    fn asked(&self) -> Vec<Asked> {
        std::mem::take(&mut *self.asked.lock().unwrap())
    }

    fn logged(&self) -> Vec<String> {
        std::mem::take(&mut *self.logged.lock().unwrap())
    }
}

/// A folder for one test, removed at the end
struct Place(PathBuf);

impl Place {
    fn new(name: &str) -> Self {
        let name = format!("es-online-{name}-{}", std::process::id());
        let folder = std::env::temp_dir().join(name);
        let _ = fs::remove_dir_all(&folder);
        for name in ["mine", "official"] {
            fs::create_dir_all(folder.join(name)).unwrap();
        }
        Place(folder)
    }

    fn write(&self, file: &str, content: &str) {
        fs::write(self.0.join(file), content).unwrap();
    }

    fn path(&self, file: &str) -> Vec<u8> {
        crate::os::path_bytes(&self.0.join(file)).into_owned()
    }

    fn load(&self, site: &Site) -> List {
        let folders = Folders {
            cache: &self.path("cache"),
            player: &self.path("mine"),
            official: &self.path("official"),
        };
        load(site, &folders)
    }
}

impl Drop for Place {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

fn definition(id: &str, goal: &str) -> String {
    format!(
        r#"{{"format":1,"id":"{id}","name":"N","system":"gb","core":"gambatte","games":["Tap"],
        "goal":"{goal}","score":{{"address":"c0a0","length":2}},
        "playing":{{"address":"c0a5","value":1}},"finished":{{"address":"d40","value":5}}}}"#
    )
}

fn names(list: &List) -> Vec<(String, Source)> {
    let name = |(item, source): &(crate::challenge::Challenge, Source)| (string(&item.id), *source);
    list.challenges.iter().map(name).collect()
}

fn named(names: &[(&str, Source)]) -> Vec<(String, Source)> {
    let name = |(name, source): &(&str, Source)| ((*name).to_owned(), *source);
    names.iter().map(name).collect()
}

const MINE: [(&str, &str); 3] = [
    ("challenges.url", " http://mine// "),
    ("challenges.token", " secret "),
    ("challenges.player", " Me "),
];

#[test]
fn the_list_of_a_server_is_kept() {
    let place = Place::new("list");
    place.write("mine/shared.json", &definition("shared", "score"));
    place.write("mine/own.JSON", &definition("own", "score"));
    place.write("mine/.hidden.json", &definition("hidden", "score"));
    place.write("mine/notes.txt", "no");
    place.write("official/es.json", &definition("es", "score"));
    place.write("official/wrong.json", "{}");

    // without a server
    let list = place.load(&Site::new(&[]));
    let (player, official, server) = (Source::Player, Source::Official, Source::Server);
    assert_eq!(
        names(&list),
        named(&[("own", player), ("shared", player), ("es", official)])
    );
    assert!(list.error.is_empty());

    // its definition is the right one
    let site = Site::new(&MINE);
    let json = format!(
        r#"{{"challenges":[{},{{"id":"bad"}}]}}"#,
        definition("shared", "score")
    );
    site.answer("http://mine/challenges", SUCCESS, &json);
    let all = named(&[("shared", server), ("own", player), ("es", official)]);
    let list = place.load(&site);
    assert_eq!(names(&list), all);
    assert!(list.error.is_empty());
    let headers = ["Accept: application/json", "Authorization: Bearer secret"];
    let headers = headers.map(str::to_owned).to_vec();
    assert_eq!(
        site.asked(),
        [("http://mine/challenges".to_owned(), headers, String::new())]
    );
    let logged = site.logged();
    assert_eq!(logged.len(), 2);
    assert!(logged[0].starts_with("Challenges: http://mine//: bad: "));
    let wrong = string(&place.path("official/wrong.json"));
    assert!(logged[1].starts_with(&format!("Challenges: {wrong}: ")));

    // the last list is there when it does not answer
    site.answer("http://mine/challenges", IO_ERROR, "");
    let list = place.load(&site);
    assert_eq!((names(&list), &list.error[..]), (all, &b"refused"[..]));
    let logged = site.logged();
    assert_eq!(logged[0], "Challenges: /challenges: refused");
    let kept = string(&place.path("cache/challenges/"));
    assert!(logged[1].starts_with(&format!("Challenges: {kept}")) && logged[1].contains(": bad: "));

    // but not the one of another address
    let site = Site::new(&[("challenges.url", "ftp://mine")]);
    let list = place.load(&site);
    assert_eq!(names(&list).len(), 3);
    assert!(names(&list).iter().all(|(_, source)| *source != server));
    let start = "The address of the server must start with https:// or http://";
    assert_eq!(string(&list.error), start);
    assert!(site.asked().is_empty());
}

/// The best run that counts is not the first one of the file
const RUNS: &str = r#"{"runs":[
    {"challenge":"one","key":"low","time":5,"score":100,"seconds":9,"sent":true},
    {"challenge":"one","key":"best","time":7,"score":300,"seconds":60,"finished":true},
    {"challenge":"one","key":"cheat","time":8,"score":900,"seconds":1,"refused":"continue"}]}"#;

fn one(goal: &str) -> crate::challenge::Challenge {
    let mut all = crate::challenge::read(definition("one", goal).as_bytes());
    all.remove(0).unwrap()
}

/// Is the best run marked?
fn is_sent(place: &Place) -> bool {
    let file = place.0.join("runs.json");
    let runs = entries(&file, b"one", Goal::Highest);
    runs.iter().any(|run| run.key == b"best" && run.sent)
}

impl Place {
    fn synchronize(&self, site: &Site, source: Source) -> Ranking {
        synchronize(site, &self.path("runs.json"), &one("score"), source)
    }
}

fn rival(player: &str, score: i64, finished: bool) -> Rival {
    Rival {
        player: player.as_bytes().to_vec(),
        score,
        finished,
    }
}

const SCORES: &str =
    r#"{"scores":[{"player":"Ana","score":5},{"player":"Bob","score":9,"finished":true}]}"#;
const PAGE: &str = "http://mine/challenges/one/scores";

#[test]
fn the_server_of_the_player_keeps_the_scores() {
    let place = Place::new("scores");
    place.write("runs.json", RUNS);

    // a file of the player has no ranking
    let site = Site::new(&MINE);
    assert_eq!(place.synchronize(&site, Source::Player), Ranking::default());
    assert!(site.asked().is_empty());

    // they have no name there
    let scores = vec![rival("Bob", 9, true), rival("Ana", 5, false)];
    let nobody = Site::new(&MINE[..1]);
    nobody.answer(PAGE, SUCCESS, SCORES);
    let ranking = place.synchronize(&nobody, Source::Server);
    let choose = "Choose a player name in the settings to send your scores";
    assert_eq!(
        (&ranking.scores, string(&ranking.error)),
        (&scores, choose.to_owned())
    );
    assert_eq!(nobody.asked().len(), 1);

    // the run is refused, and the ranking is there
    site.answer(PAGE, IO_ERROR, "");
    site.answer(PAGE, SUCCESS, SCORES);
    let ranking = place.synchronize(&site, Source::Server);
    assert_eq!(
        (&ranking.scores, &ranking.error[..]),
        (&scores, &b"refused"[..])
    );
    assert_eq!(
        site.logged(),
        ["Challenges: /challenges/one/scores: refused"]
    );
    assert!(!is_sent(&place));
    site.asked();

    site.answer(PAGE, SUCCESS, "");
    site.answer(PAGE, SUCCESS, "<html>");
    let ranking = place.synchronize(&site, Source::Server);
    assert!(ranking.scores.is_empty() && ranking.own.is_none());
    assert_eq!(
        string(&ranking.error),
        "The ranking of the server cannot be read"
    );
    assert!(is_sent(&place));
    let asked = site.asked();
    let sent = r#"{"key":"best","player":"Me","score":300,"seconds":60,"finished":true,"time":7}"#;
    assert_eq!((&asked[0].2[..], &asked[1].2[..]), (sent, ""));
    assert_eq!(asked[0].1.last().unwrap(), "Content-Type: application/json");
    assert_eq!(asked[1].1.len(), 2);

    // only once, and the lowest time is the best one
    site.answer(PAGE, SUCCESS, SCORES);
    let history = place.path("runs.json");
    let ranking = synchronize(&site, &history, &one("time"), Source::Server);
    assert_eq!(ranking.scores[0], rival("Ana", 5, false));
    assert!(ranking.error.is_empty());
    assert_eq!(site.asked().len(), 1);
}

const OFFICIAL: &str = "http://site/v1/scores";

#[test]
fn the_challenges_of_es_have_their_ranking() {
    let place = Place::new("official");
    place.write("runs.json", RUNS);
    let answer = |place: u32, score| {
        format!(
            r#"{{"players":[{{"name":"Ana","score":400}}],"you":{{"place":{place},"score":{score}}}}}"#
        )
    };

    // without a profile, the run stays here
    let site = Site::new(&[]);
    site.answer(OFFICIAL, SUCCESS, r#"{"players":[]}"#);
    let ranking = place.synchronize(&site, Source::Official);
    assert_eq!(ranking, Ranking::default());
    assert_eq!(site.asked()[0].2, r#"{"challenge":"one"}"#);

    let site = Site::new(&[(NAME, "Zoe"), (KEY, KEY_TEXT)]);
    // the server has another score, or no place
    for (rank, score) in [(2, 200), (0, 300)] {
        site.answer(OFFICIAL, SUCCESS, &answer(rank, score));
        let ranking = place.synchronize(&site, Source::Official);
        assert_eq!(ranking.scores, [rival("Ana", 400, false)]);
        assert!(!is_sent(&place));
    }
    let question = &site.asked()[0].2;
    assert!(question.contains(r#""run":{"score":300,"seconds":60,"finished":true}"#));
    assert!(question.contains(r#""name":"Zoe""#));
    site.answer(OFFICIAL, SUCCESS, &answer(2, 300));
    let ranking = place.synchronize(&site, Source::Official);
    assert_eq!(ranking.own, Some((2, 300)));
    assert!(ranking.error.is_empty() && is_sent(&place));

    let unreadable = "The ranking of the server cannot be read";
    let silent = "The server does not answer";
    for (status, content, error) in [
        (SUCCESS, "<html>", unreadable),
        (SUCCESS, "", silent),
        (IO_ERROR, "", silent),
        (429, "", "Too many searches. Wait a minute, then try again."),
    ] {
        site.answer(OFFICIAL, status, content);
        let ranking = place.synchronize(&site, Source::Official);
        assert_eq!(string(&ranking.error), error);
    }
}

#[test]
fn a_history_that_cannot_be_written() {
    let place = Place::new("history");
    place.write("runs.json", RUNS);
    let site = Site {
        removed: Some(place.0.join("runs.json")),
        ..Site::new(&MINE)
    };
    site.answer(PAGE, SUCCESS, "");
    site.answer(PAGE, SUCCESS, SCORES);
    let ranking = place.synchronize(&site, Source::Server);
    // the next time, the run is sent again
    assert!(ranking.error.is_empty() && ranking.scores.len() == 2);
    let history = string(&place.path("runs.json"));
    let line = format!("Challenges: cannot write {history}");
    assert_eq!(site.logged(), [line]);
}

#[test]
fn the_players_who_wait() {
    const PLAYERS: &str = "http://site/v1/players";
    let site: &'static Site = Box::leak(Box::new(Site::new(&[])));
    let mut players = Players::new(site);
    assert_eq!(players.waiting(b"kof98"), 0);
    site.answer(PLAYERS, SUCCESS, r#"{"kof98":3}"#);
    // asks, then reads
    assert!(!players.update(16) && players.update(16));
    assert_eq!((players.waiting(b"kof98"), players.waiting(b"sf2")), (3, 0));
    assert!(!players.update(14_999));
    assert_eq!(site.asked().len(), 1);
    // it does not answer yet
    assert!(!players.update(1) && !players.update(1));
    let asked = site.asked();
    assert_eq!(asked.len(), 1);
    assert!(asked[0].1.is_empty() && asked[0].2.is_empty());
    assert_eq!(players.waiting(b"kof98"), 3);

    let mut players = Players::new(site);
    site.answer(PLAYERS, IO_ERROR, r#"{"kof98":3}"#);
    assert!(!players.update(0) && players.update(0));
    assert_eq!(players.waiting(b"kof98"), 0);
}

#[test]
fn the_best_players_of_a_game() {
    const RANKING: &str = "http://site/v1/ranking";
    let site: &'static Site = Box::leak(Box::new(Site::new(&[(NAME, "Zoe"), (KEY, KEY_TEXT)])));
    assert_eq!(*BestPlayers::ask(site, b"kof98").update(), Best::Asking);
    let asked = &site.asked()[0];
    assert_eq!(asked.1, ["Content-Type: application/json"]);
    assert!(asked.2.contains("kof98") && asked.2.contains("token"));

    site.answer(
        RANKING,
        SUCCESS,
        r#"{"players":[{"name":"Ana","rating":1600}]}"#,
    );
    let mut best = BestPlayers::ask(site, b"kof98");
    let Best::Ready(ranking) = best.update() else {
        panic!("no ranking");
    };
    assert_eq!(ranking.players[0].name, b"Ana");
    assert!(ranking.own.is_none());

    for (status, content) in [(SUCCESS, "<html>"), (IO_ERROR, r#"{"players":[]}"#)] {
        site.answer(RANKING, status, content);
        assert_eq!(*BestPlayers::ask(site, b"kof98").update(), Best::Failed);
    }

    // without a profile, nobody is asked about
    let site: &'static Site = Box::leak(Box::new(Site::new(&[])));
    BestPlayers::ask(site, b"kof98");
    assert!(!site.asked()[0].2.contains("token"));
}

#[test]
fn another_key_or_none() {
    let site = Site::new(&[]);
    let (forget, replace) = ("http://site/v1/forget", "http://site/v1/replace");
    site.answer(forget, SUCCESS, "");
    site.answer(replace, SUCCESS, "");
    site.answer(replace, IO_ERROR, "");
    let (old, new) = (KEY_TEXT.as_bytes(), b"0123-4567-89AB-CDEF-GHJK");
    assert!(server::forget(&site, old).is_ok());
    assert!(server::replace(&site, old, new).is_ok());
    let error = server::replace(&site, old, new).unwrap_err();
    assert_eq!(string(&error), "The server does not answer");
    let (old, new) = (
        online::Key::read(old).unwrap(),
        online::Key::read(new).unwrap(),
    );
    let asked = site.asked();
    let bodies: Vec<&str> = asked.iter().map(|(.., body)| &body[..]).collect();
    let forget = string(&crate::versus_search::forget(&old));
    let replace = string(&crate::versus_search::replace(&old, &new));
    assert_eq!(bodies, [&forget[..], &replace, &replace]);
}
