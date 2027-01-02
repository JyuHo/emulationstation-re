//! The challenges that the player can play, and their rankings. The ones of ES have theirs on the server of the matches;
//! the player can also choose a server of their own. These functions wait for the servers: none is for the thread of the
//! interface.

use super::{profile, say, server, Host, Reason};
use crate::challenge::{self, Challenge};
use crate::challenge_app::{
    cache_path, json_files, normalize_url, order_challenges, send_body, SentRun,
};
use crate::challenge_history::{entries, mark_sent, rivals, Entry, Rival};
use crate::challenge_ranking::{self, Player, Run};
use crate::disk::{self, to_path};
use crate::host::{Level, Request};
use crate::http::{IN_PROGRESS, SUCCESS};
use crate::settings_page::tr;
use crate::text::trim;
use std::fs;
use std::thread;
use std::time::{Duration, Instant};

/// The player looks at a waiting page meanwhile
const PATIENCE: Duration = Duration::from_secs(10);

/// Who gave a definition, and so where its scores go
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Source {
    /// A file of theirs: nowhere
    Player,
    /// ES: the server of the matches
    Official,
    /// The server of the player: there
    Server,
}

/// Where the definitions are, one in each `.json` file
pub struct Folders<'a> {
    /// The last list of a server goes there
    pub cache: &'a [u8],
    pub player: &'a [u8],
    pub official: &'a [u8],
}

#[derive(Default)]
pub struct List {
    /// The ones that can be played first
    pub challenges: Vec<(Challenge, Source)>,
    /// When the server does not answer
    pub error: Reason,
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Ranking {
    pub scores: Vec<Rival>,
    /// The place of the player, from 1, and their score. Only the server of the matches tells
    pub own: Option<(u32, i64)>,
    pub error: Reason,
}

fn setting(host: &dyn Host, name: &str) -> Vec<u8> {
    trim(&host.setting(name)).to_vec()
}

fn url(host: &dyn Host) -> Vec<u8> {
    setting(host, "challenges.url")
}

/// Asks the server of the player, or gives it `content`.
fn ask(host: &dyn Host, page: &[u8], content: &[u8]) -> Result<Vec<u8>, Reason> {
    let url = normalize_url(&url(host));
    if url.is_empty() {
        let wrong = tr("The address of the server must start with https:// or http://");
        return Err(say(host, wrong));
    }
    let mut headers = vec![b"Accept: application/json".to_vec()];
    let token = setting(host, "challenges.token");
    if !token.is_empty() {
        headers.push([b"Authorization: Bearer ", &token[..]].concat());
    }
    if !content.is_empty() {
        headers.push(b"Content-Type: application/json".to_vec());
    }
    let request = host.send(&Request {
        address: &[&url, page].concat(),
        file: b"",
        headers,
        content,
        is_verified: true, // the key of the player goes with it
        is_compressed: true,
        is_quiet: false,
    });
    let end = Instant::now() + PATIENCE;
    while request.status() == IN_PROGRESS {
        if Instant::now() > end {
            return Err(say(host, tr("The server does not answer")));
        }
        thread::sleep(Duration::from_millis(5));
    }
    if request.status() == SUCCESS {
        return Ok(request.content());
    }
    let error = request.error();
    log(host, &[page, &error]);
    Err(error)
}

/// `Challenges: this: that`
fn log(host: &dyn Host, pieces: &[&[u8]]) {
    let line = [b"Challenges: ", &pieces.join(&b": "[..])[..]].concat();
    host.log(Level::Warning, &line);
}

/// The right definitions of a text that comes from `origin`
fn read(host: &dyn Host, origin: &[u8], json: &[u8], source: Source, list: &mut List) {
    for challenge in challenge::read(json) {
        match challenge {
            Ok(challenge) => list.challenges.push((challenge, source)),
            Err(why) => log(host, &[origin, why.as_bytes()]),
        }
    }
}

fn read_folder(host: &dyn Host, folder: &[u8], source: Source, list: &mut List) {
    let files = disk::list(folder, None).into_iter().map(|item| item.path);
    let files: Vec<Vec<u8>> = files.filter(|file| !disk::is_hidden(file)).collect();
    for file in json_files(&files) {
        let json = fs::read(to_path(&file)).unwrap_or_default();
        read(host, &file, &json, source, list);
    }
}

/// Asks the server of the player, when there is one. The last list that it gave is used when it does not answer.
fn read_server(host: &dyn Host, cache: &[u8], list: &mut List) {
    let url = url(host);
    if url.is_empty() {
        return;
    }
    // each server has its own file: a new address never shows the challenges of the old one
    let kept = cache_path(cache, &url);
    match ask(host, b"/challenges", b"") {
        Ok(json) => {
            read(host, &url, &json, Source::Server, list);
            let kept = to_path(&kept);
            // without it, the list is only missing the next time that the server does not answer
            let _ = kept.parent().map(fs::create_dir_all);
            let _ = fs::write(kept, &json);
        }
        Err(error) => {
            list.error = error;
            if let Ok(json) = fs::read(to_path(&kept)) {
                read(host, &kept, &json, Source::Server, list);
            }
        }
    }
}

pub fn load(host: &dyn Host, folders: &Folders) -> List {
    let mut list = List::default();
    // when two have the same name, the first one is right: the scores go to the server
    read_server(host, folders.cache, &mut list);
    read_folder(host, folders.player, Source::Player, &mut list);
    read_folder(host, folders.official, Source::Official, &mut list);
    let all: Vec<&Challenge> = list.challenges.iter().map(|(item, _)| item).collect();
    let order = order_challenges(&all);
    let mut all: Vec<Option<(Challenge, Source)>> = list.challenges.drain(..).map(Some).collect();
    list.challenges = order
        .into_iter()
        .filter_map(|place| all[place].take())
        .collect();
    list
}

/// Gives the best run of a player who has a profile to the server of the matches, then reads the scores. It keeps their
/// best one: giving it again changes nothing.
fn official(host: &dyn Host, challenge: &Challenge, best: Option<&Entry>) -> Ranking {
    let profile = profile(host);
    let player = profile.as_ref().and_then(|own| {
        Some(Player {
            name: &own.name,
            key: own.key.as_ref()?,
            avatar: own.avatar.as_bytes(),
            color: own.color,
        })
    });
    let run = best.map(|best| Run {
        score: best.score,
        seconds: best.seconds,
        finished: best.finished,
    });
    let question = challenge_ranking::question(&challenge.id, player.as_ref(), run.as_ref());
    let end = Instant::now() + PATIENCE;
    let answer = server::ask(host, "/v1/scores", &question, &|| Instant::now() > end);
    let failed = |error| Ranking {
        error,
        ..Ranking::default()
    };
    match answer {
        Err(reason) if !reason.is_empty() => failed(reason),
        Ok(answer) if !answer.is_empty() => match challenge_ranking::ranking(&answer) {
            Some(ranking) => Ranking {
                scores: ranking.players.into_iter().map(Rival::from).collect(),
                own: ranking.own,
                error: Reason::new(),
            },
            None => failed(unreadable(host)),
        },
        _ => failed(say(host, tr("The server does not answer"))),
    }
}

fn unreadable(host: &dyn Host) -> Reason {
    say(host, tr("The ranking of the server cannot be read"))
}

impl From<challenge_ranking::Line> for Rival {
    fn from(line: challenge_ranking::Line) -> Self {
        Rival {
            player: line.name,
            score: line.score,
            finished: line.finished,
        }
    }
}

/// Gives a run to the server of the player.
fn send(host: &dyn Host, page: &[u8], run: &Entry) -> Result<(), Reason> {
    let player = setting(host, "challenges.player");
    if player.is_empty() {
        let nobody = tr("Choose a player name in the settings to send your scores");
        return Err(say(host, nobody));
    }
    // the key is the same when a run is sent again, so that the server can ignore the second one
    let body = send_body(&SentRun {
        key: &run.key,
        player: &player,
        score: run.score,
        seconds: run.seconds,
        finished: run.finished,
        time: run.time,
    });
    ask(host, page, &body).map(drop)
}

fn scores(host: &dyn Host, page: &[u8], challenge: &Challenge) -> Result<Vec<Rival>, Reason> {
    let answer = ask(host, page, b"")?;
    rivals(&answer, challenge.rules.goal).map_err(|_| unreadable(host))
}

/// Sends the best run that the server does not have, then gives its ranking. Empty for a file of the player. `history` is
/// the file of the runs.
pub fn synchronize(
    host: &dyn Host,
    history: &[u8],
    challenge: &Challenge,
    source: Source,
) -> Ranking {
    if source == Source::Player {
        return Ranking::default();
    }
    let runs = entries(to_path(history), &challenge.id, challenge.rules.goal);
    let best = runs.iter().find(|run| run.refused.is_empty()); // they are sorted
    let new = best.filter(|run| !run.sent);
    let (ranking, is_sent) = if source == Source::Official {
        let ranking = official(host, challenge, best);
        let own = ranking.own.filter(|(place, _)| *place > 0);
        let is_sent = own.is_some_and(|(_, score)| new.is_some_and(|run| run.score == score));
        (ranking, is_sent)
    } else {
        let page = [b"/challenges/", &challenge.id[..], b"/scores"].concat();
        let sent = new.map(|run| send(host, &page, run));
        let is_sent = matches!(sent, Some(Ok(())));
        let (scores, reason) = match scores(host, &page, challenge) {
            Ok(scores) => (scores, Reason::new()),
            Err(error) => (Vec::new(), error),
        };
        // the one of the run comes first
        let error = sent.and_then(Result::err).filter(|error| !error.is_empty());
        let ranking = Ranking {
            scores,
            own: None,
            error: error.unwrap_or(reason),
        };
        (ranking, is_sent)
    };
    if let Some(run) = new.filter(|_| is_sent) {
        if mark_sent(to_path(history), &run.key).is_err() {
            let line = [b"Challenges: cannot write ", history].concat();
            host.log(Level::Warning, &line);
        }
    }
    ranking
}
