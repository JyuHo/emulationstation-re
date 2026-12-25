//! The matches that are being played for the ranking. Each ES says what it saw, and only what both saw counts.
//!
//! The server does not see the match: it can only compare. Who leaves in the middle of a match loses it, once a round was
//! won. Who left first is known by the last news of each one. When both disappear, nothing counts.
//!
//! Everything stays in memory: when the server stops, the matches of this moment do not count.

use crate::rating::Result;
use crate::{Ticket, Time};
use serde::{Deserialize, Serialize};
use std::collections::HashMap;

/// How long a player can say nothing. ES sends its news every 20 seconds.
pub const SILENCE: Time = 60_000;
/// To meet, and to start the emulator, before the first news
const START: Time = 120_000;
/// A round that the other one saw just after the last news of who left
const LATE: Time = 5_000;
/// Nobody plays so many matches at once
const MOST_RESULTS: usize = 100;
const MOST_SESSIONS: usize = 5_000;

#[derive(Clone, Copy, Debug, Default, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum Stage {
    /// Between two matches
    #[default]
    Idle,
    Started,
    /// At least one round was won in this match
    Rounds,
}

/// What an ES saw since the start
#[derive(Clone, Debug, Default, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct News {
    pub ticket: String,
    /// One letter for each match: `W`on, `L`ost, `D`rawn, or `A`bandoned when the game itself stopped it
    pub results: String,
    pub stage: Stage,
    /// The emulator is closed
    pub left: bool,
}

/// Two players who accepted a match
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Pair {
    pub game: String,
    pub tickets: [Ticket; 2],
    pub codes: [String; 2],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Verdict {
    /// For the first player
    Counts(Result),
    /// Each one says something else
    Disputed,
}

/// To write, then to give back with `credit`
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Decision {
    pub pair: Pair,
    pub verdict: Verdict,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Serialize)]
pub struct Gain {
    /// How many matches counted
    pub counted: u32,
    pub rating: f64,
    pub change: f64,
}

#[derive(Clone, Copy, Debug, PartialEq, Serialize)]
#[serde(tag = "state", rename_all = "snake_case")]
pub enum Standing {
    Open(Gain),
    /// Nothing will change anymore
    Over(Gain),
    /// Not a match for the ranking
    Unknown,
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Seen {
    Played(Result),
    Abandoned,
}

#[derive(Default)]
struct Side {
    results: Vec<Seen>,
    playing: bool,
    /// When a round was won in the match that is being played
    rounds: Option<Time>,
    /// The last news, or until when they are waited for at first
    seen: Time,
    heard: bool,
    left: Option<Time>,
    gain: Gain,
}

struct Session {
    pair: Pair,
    sides: [Side; 2],
    /// How many matches are judged
    judged: usize,
    over: bool,
}

#[derive(Default)]
pub struct Sessions {
    list: HashMap<u64, Session>,
    tickets: HashMap<Ticket, (u64, usize)>,
    last: u64,
}

fn read_results(text: &str) -> Option<Vec<Seen>> {
    let read = |letter| {
        Some(match letter {
            b'W' => Seen::Played(Result::Won),
            b'L' => Seen::Played(Result::Lost),
            b'D' => Seen::Played(Result::Drawn),
            b'A' => Seen::Abandoned,
            _ => return None,
        })
    };
    (text.len() <= MOST_RESULTS)
        .then(|| text.bytes().map(read).collect())
        .flatten()
}

impl Side {
    /// False when it changes what it said before
    fn hear(&mut self, results: Vec<Seen>, news: &News, now: Time) -> bool {
        if !results.starts_with(&self.results) {
            return false;
        }
        if results.len() > self.results.len() {
            self.rounds = None;
        }
        self.results = results;
        if news.stage == Stage::Rounds {
            self.rounds.get_or_insert(now);
        } else {
            self.rounds = None;
        }
        self.playing = news.stage != Stage::Idle;
        self.seen = now;
        self.heard = true;
        if news.left {
            self.left.get_or_insert(now);
        }
        true
    }

    fn is_silent(&self, now: Time) -> bool {
        self.left.is_none() && now.saturating_sub(self.seen) > SILENCE
    }

    /// The last moment when it was surely there
    fn end(&self) -> Time {
        self.left.unwrap_or(self.seen)
    }
}

/// Who left while the other one was still there
enum Leaver {
    Nobody,
    /// The other one may still give news
    NotSure,
    Side(usize),
    Both,
}

impl Session {
    fn leaver(&self, now: Time) -> Leaver {
        let [a, b] = &self.sides;
        match (a.left, b.left) {
            (Some(first), Some(second)) if first == second => Leaver::Both,
            (Some(first), Some(second)) => Leaver::Side(usize::from(second < first)),
            (None, None) => match (a.is_silent(now), b.is_silent(now)) {
                (false, false) => Leaver::Nobody,
                (true, true) => Leaver::Both,
                (true, false) => Leaver::Side(0),
                (false, true) => Leaver::Side(1),
            },
            (Some(when), None) | (None, Some(when)) => {
                let gone = usize::from(a.left.is_none());
                let other = &self.sides[1 - gone];
                if other.heard && other.seen > when {
                    Leaver::Side(gone)
                } else if other.is_silent(now) {
                    // it was already gone when this one gave up
                    Leaver::Side(1 - gone)
                } else {
                    Leaver::NotSure
                }
            }
        }
    }

    /// What can be judged now
    fn judge(&mut self, now: Time) -> Vec<Verdict> {
        let mut verdicts = Vec::new();
        while !self.over {
            let [a, b] = &self.sides;
            let (Some(a), Some(b)) = (a.results.get(self.judged), b.results.get(self.judged))
            else {
                break;
            };
            self.judged += 1;
            match (*a, *b) {
                (Seen::Played(a), Seen::Played(b)) if a == b.other_side() => {
                    verdicts.push(Verdict::Counts(a));
                }
                (Seen::Played(_), Seen::Played(_)) => {
                    verdicts.push(Verdict::Disputed);
                    self.over = true;
                }
                _ => (),
            }
        }
        if !self.over {
            match self.leaver(now) {
                Leaver::Nobody | Leaver::NotSure => (),
                Leaver::Both => self.over = true,
                Leaver::Side(gone) => self.judge_leaver(gone, now, &mut verdicts),
            }
        }
        verdicts
    }

    fn judge_leaver(&mut self, gone: usize, now: Time, verdicts: &mut Vec<Verdict>) {
        let (leaver, other) = (&self.sides[gone], &self.sides[1 - gone]);
        if leaver.results.len() > self.judged {
            // it finished a match that the other one did not see yet, or hides
            let end = other.left.is_some() || now.saturating_sub(leaver.end()) > SILENCE;
            if end {
                verdicts.push(Verdict::Disputed);
                self.over = true;
            }
            return;
        }
        let in_time = |rounds: Time| rounds <= leaver.end() + LATE;
        let rounds =
            leaver.rounds.is_some() || (leaver.playing && other.rounds.is_some_and(in_time));
        let agrees = matches!(
            other.results.get(self.judged),
            None | Some(Seen::Played(Result::Won))
        );
        if rounds && agrees {
            let result = if gone == 0 { Result::Lost } else { Result::Won };
            verdicts.push(Verdict::Counts(result));
        }
        self.over = true;
    }

    fn is_old(&self, now: Time) -> bool {
        let gone = |side: &Side| now.saturating_sub(side.seen) > 2 * SILENCE;
        self.sides.iter().all(gone)
    }
}

impl Sessions {
    /// Both players accepted. Each one asks, so the second time does nothing.
    pub fn open(&mut self, pair: Pair, now: Time) {
        self.list.retain(|_, session| !session.is_old(now));
        let list = &self.list;
        self.tickets.retain(|_, (id, _)| list.contains_key(id));
        let known = pair
            .tickets
            .iter()
            .any(|ticket| self.tickets.contains_key(ticket));
        if known || self.list.len() >= MOST_SESSIONS {
            return;
        }
        self.last += 1;
        for (side, ticket) in pair.tickets.iter().enumerate() {
            self.tickets.insert(*ticket, (self.last, side));
        }
        let side = || Side {
            seen: now + START,
            ..Side::default()
        };
        let session = Session {
            pair,
            sides: [side(), side()],
            judged: 0,
            over: false,
        };
        self.list.insert(self.last, session);
    }

    /// None when the news are wrong
    pub fn hear(&mut self, ticket: &Ticket, news: &News, now: Time) -> Option<Vec<Decision>> {
        let results = read_results(&news.results)?;
        let Some((session, side)) = self.find(ticket) else {
            return Some(Vec::new());
        };
        // silent for too long: judged before it comes back
        let mut verdicts = session.judge(now);
        if !session.sides[side].hear(results, news, now) {
            return None;
        }
        verdicts.extend(session.judge(now));
        Some(Self::decide(session, verdicts))
    }

    /// The same without news, as time goes on
    pub fn check(&mut self, ticket: &Ticket, now: Time) -> Vec<Decision> {
        let Some((session, _)) = self.find(ticket) else {
            return Vec::new();
        };
        let verdicts = session.judge(now);
        Self::decide(session, verdicts)
    }

    fn decide(session: &Session, verdicts: Vec<Verdict>) -> Vec<Decision> {
        let decision = |verdict| Decision {
            pair: session.pair.clone(),
            verdict,
        };
        verdicts.into_iter().map(decision).collect()
    }

    /// What a match changed for its two players: the new rating, and by how much
    pub fn credit(&mut self, pair: &Pair, gains: [(f64, f64); 2]) {
        for (ticket, (rating, change)) in pair.tickets.iter().zip(gains) {
            if let Some((session, side)) = self.find(ticket) {
                let gain = &mut session.sides[side].gain;
                gain.counted += 1;
                gain.rating = rating;
                gain.change += change;
            }
        }
    }

    /// This player has another key now: a match that is being played still counts
    pub fn rename(&mut self, old: &str, new: &str) {
        let codes = self.list.values_mut().flat_map(|s| &mut s.pair.codes);
        for code in codes.filter(|code| *code == old) {
            new.clone_into(code);
        }
    }

    pub fn standing(&mut self, ticket: &Ticket) -> Standing {
        match self.find(ticket) {
            Some((session, side)) if session.over => Standing::Over(session.sides[side].gain),
            Some((session, side)) => Standing::Open(session.sides[side].gain),
            None => Standing::Unknown,
        }
    }

    fn find(&mut self, ticket: &Ticket) -> Option<(&mut Session, usize)> {
        let (id, side) = *self.tickets.get(ticket)?;
        Some((self.list.get_mut(&id)?, side))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use Stage::{Idle, Rounds, Started};

    const KEN: Ticket = [1; 16];
    const RYU: Ticket = [2; 16];
    const S: Time = 1000;

    struct Table(Sessions);

    impl Table {
        fn new() -> Self {
            let mut sessions = Sessions::default();
            sessions.open(pair(), 0);
            sessions.open(pair(), 0);
            Table(sessions)
        }

        fn say(&mut self, ticket: Ticket, now: Time, results: &str, stage: Stage) -> Vec<Verdict> {
            self.tell(ticket, now, results, stage, false).unwrap()
        }

        fn leave(
            &mut self,
            ticket: Ticket,
            now: Time,
            results: &str,
            stage: Stage,
        ) -> Vec<Verdict> {
            self.tell(ticket, now, results, stage, true).unwrap()
        }

        fn tell(
            &mut self,
            ticket: Ticket,
            now: Time,
            results: &str,
            stage: Stage,
            left: bool,
        ) -> Option<Vec<Verdict>> {
            let news = News {
                results: results.into(),
                stage,
                left,
                ..News::default()
            };
            let decisions = self.0.hear(&ticket, &news, now * S)?;
            Some(decisions.into_iter().map(|d| d.verdict).collect())
        }

        fn check(&mut self, ticket: Ticket, now: Time) -> Vec<Verdict> {
            let decisions = self.0.check(&ticket, now * S);
            decisions.into_iter().map(|d| d.verdict).collect()
        }

        fn is_over(&mut self) -> bool {
            matches!(self.0.standing(&KEN), Standing::Over(_))
        }
    }

    fn pair() -> Pair {
        Pair {
            game: "sfiii3".into(),
            tickets: [KEN, RYU],
            codes: ["KEN".into(), "RYU".into()],
        }
    }

    const WON: [Verdict; 1] = [Verdict::Counts(Result::Won)];
    const LOST: [Verdict; 1] = [Verdict::Counts(Result::Lost)];

    #[test]
    fn both_agree() {
        let mut table = Table::new();
        assert_eq!(table.say(KEN, 10, "", Started), []);
        assert_eq!(table.say(KEN, 60, "W", Idle), []);
        assert_eq!(table.say(RYU, 61, "L", Idle), WON);
        // once only
        assert_eq!(table.say(RYU, 62, "L", Started), []);
        table.0.credit(&pair(), [(1512.0, 12.0), (1488.0, -12.0)]);
        assert_eq!(table.say(RYU, 100, "LWD", Idle), []);
        let both = [
            Verdict::Counts(Result::Lost),
            Verdict::Counts(Result::Drawn),
        ];
        assert_eq!(table.say(KEN, 101, "WLD", Idle), both);
        table.0.credit(&pair(), [(1502.0, -10.0), (1498.0, 10.0)]);
        // both leave between two matches: nobody loses
        assert_eq!(table.leave(KEN, 110, "WLD", Started), []);
        assert_eq!(table.leave(RYU, 111, "LWD", Started), []);
        let gain = Gain {
            counted: 2,
            rating: 1502.0,
            change: 2.0,
        };
        assert_eq!(table.0.standing(&KEN), Standing::Over(gain));
        assert_eq!(table.0.standing(&[9; 16]), Standing::Unknown);
    }

    #[test]
    fn a_new_key_does_not_save_who_loses() {
        let mut table = Table::new();
        table.say(KEN, 60, "L", Idle);
        table.0.rename("KEN", "NEW");
        let news = News {
            results: "W".into(),
            ..News::default()
        };
        let decisions = table.0.hear(&RYU, &news, 61 * S).unwrap();
        assert_eq!(decisions[0].pair.codes, ["NEW", "RYU"]);
        assert_eq!(decisions[0].verdict, LOST[0]);
    }

    #[test]
    fn disagreement() {
        let mut table = Table::new();
        table.say(KEN, 60, "W", Idle);
        assert_eq!(table.say(RYU, 61, "W", Idle), [Verdict::Disputed]);
        // the rest does not count
        assert_eq!(table.say(KEN, 90, "WW", Idle), []);
        assert_eq!(table.say(RYU, 91, "WL", Idle), []);
        // the game itself stopped the match
        let mut table = Table::new();
        table.say(KEN, 60, "A", Idle);
        assert_eq!(table.say(RYU, 61, "W", Idle), []);
        // what was said cannot change, nor be anything
        assert_eq!(table.tell(KEN, 62, "W", Idle, false), None);
        assert_eq!(table.tell(KEN, 62, "AX", Idle, false), None);
        assert_eq!(table.tell(KEN, 62, &"A".repeat(101), Idle, false), None);
    }

    #[test]
    fn somebody_quits() {
        // closes the game after a round, the other one is still there
        let mut table = Table::new();
        table.say(RYU, 40, "", Rounds);
        assert_eq!(table.leave(KEN, 50, "", Rounds), []);
        assert_eq!(table.say(RYU, 60, "", Rounds), LOST);
        // before a round, it does not count
        let mut table = Table::new();
        table.leave(KEN, 50, "", Started);
        assert_eq!(table.say(RYU, 58, "", Rounds), []);
        assert!(table.is_over());
        // both close: the first one loses
        let mut table = Table::new();
        table.leave(RYU, 50, "", Rounds);
        assert_eq!(table.leave(KEN, 52, "", Rounds), WON);
        // the game goes on alone, and gives a winner
        let mut table = Table::new();
        table.leave(KEN, 50, "", Rounds);
        assert_eq!(table.say(RYU, 90, "W", Idle), LOST);
    }

    #[test]
    fn somebody_disappears() {
        let mut table = Table::new();
        table.say(KEN, 40, "", Rounds);
        table.say(RYU, 41, "", Rounds);
        assert_eq!(table.say(RYU, 99, "", Rounds), []);
        assert_eq!(table.say(RYU, 101, "", Rounds), LOST);
        // comes back too late
        assert_eq!(table.say(KEN, 102, "W", Idle), []);

        // the other one gives up at once: it did not leave first
        let mut table = Table::new();
        table.say(KEN, 40, "", Rounds);
        assert_eq!(table.leave(RYU, 50, "", Rounds), []);
        assert_eq!(table.check(RYU, 90), []);
        assert_eq!(table.check(RYU, 101), LOST);

        // comes back in time
        let mut table = Table::new();
        table.say(KEN, 40, "", Rounds);
        table.say(RYU, 80, "", Rounds);
        assert_eq!(table.say(KEN, 95, "W", Idle), []);
        assert_eq!(table.say(RYU, 96, "L", Idle), WON);

        // both at once
        let mut table = Table::new();
        table.say(KEN, 40, "", Rounds);
        table.say(RYU, 41, "", Rounds);
        assert_eq!(table.check(KEN, 200), []);
        assert!(table.is_over());
    }

    #[test]
    fn slow_start() {
        let mut table = Table::new();
        assert_eq!(table.say(KEN, 100, "", Started), []);
        assert!(!table.is_over());
        table.say(RYU, 110, "", Started);
        table.say(KEN, 150, "W", Idle);
        assert_eq!(table.say(RYU, 150, "L", Idle), WON);
        // the other one never comes
        let mut table = Table::new();
        table.say(KEN, 100, "", Rounds);
        assert_eq!(table.leave(KEN, 120, "", Rounds), []);
        assert!(!table.is_over());
        assert_eq!(table.check(KEN, 181), []);
        assert!(table.is_over());
    }

    #[test]
    fn hidden_defeat() {
        let mut table = Table::new();
        table.leave(KEN, 50, "W", Idle);
        assert_eq!(table.say(RYU, 60, "", Rounds), []);
        assert_eq!(table.leave(RYU, 70, "", Rounds), [Verdict::Disputed]);
        // only late
        let mut table = Table::new();
        table.leave(KEN, 50, "W", Idle);
        table.say(RYU, 51, "", Rounds);
        assert_eq!(table.leave(RYU, 52, "L", Idle), WON);
    }

    #[test]
    fn old_ones_are_forgotten() {
        let mut table = Table::new();
        let other = Pair {
            tickets: [[3; 16], [4; 16]],
            ..pair()
        };
        table.0.open(other, 1000 * S);
        assert_eq!(table.0.list.len(), 1);
        assert_eq!(table.0.standing(&KEN), Standing::Unknown);
        assert_eq!(table.say(KEN, 1001, "W", Idle), []);
    }
}
