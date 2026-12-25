//! The queue of the players who look for an opponent. Two of them with the same game and the same files
//! receive the same code, then play as two friends do: the server never sees the match.
//!
//! Everything stays in memory: when the server stops, the players ask again.

pub mod budget;
pub mod guard;
pub mod players;
pub mod rating;
pub mod session;
pub mod tunnel;

use players::{Face, Identity};
use serde::{Deserialize, Serialize};
use session::Pair;
use std::collections::{BTreeMap, HashMap};

/// The letters of `es_utils::versus_room::Code`
const LETTERS: &[u8; 32] = b"0123456789ABCDEFGHJKMNPQRSTVWXYZ";

/// Milliseconds
pub type Time = u64;

/// Milliseconds between two players, through a relay and back. Before `PATIENCE`, only a good connection; then an average
/// one, and never a worse one: the match would not be playable.
pub const GOOD_PING: u16 = 80;
pub const WORST_PING: u16 = 150;
pub const PATIENCE: Time = 15_000;
/// A player who does not ask anymore has left
pub const SILENCE: Time = 45_000;
/// Both players have to accept their match before, or it is lost. ES leaves them 25 seconds.
pub const ANSWER: Time = 35_000;
/// How long a match can be read by its two players
pub const MATCH_LIFE: Time = 120_000;

const MOST_PLAYERS: usize = 5_000;
/// Several players can share one address
const MOST_PER_ADDRESS: usize = 4;
const LONGEST_NAME: usize = 16;
const MOST_RELAYS: usize = 16;

/// What a player looks for, as ES sends it
#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Search {
    /// The id of the definition: `sfiii3`
    pub game: String,
    /// The sums of the two files: a difference desynchronises the match
    pub game_sum: String,
    pub core_sum: String,
    pub name: String,
    /// The ping of the player to each relay of `RetroArch`. ES measures it several times and sends one of the worst: an
    /// unstable connection is judged on its bad moments.
    pub pings: BTreeMap<String, u16>,
    /// None from an ES without a profile
    pub player: Option<Identity>,
}

/// Random bytes, given by the host
pub type Ticket = [u8; 16];
pub type CodeSeed = [u8; 8];

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize)]
#[serde(rename_all = "snake_case")]
pub enum Role {
    Host,
    Join,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize)]
#[serde(tag = "state", rename_all = "snake_case")]
pub enum State {
    Waiting,
    Matched {
        role: Role,
        code: String,
        opponent: String,
        /// The best one for both, and what to expect from it
        relay: String,
        ping: u16,
        #[serde(flatten, skip_serializing_if = "Option::is_none")]
        face: Option<Face>,
    },
    /// Both players accepted: the match starts
    Ready,
    /// The other one did not want it, or did not answer
    Refused,
    /// Too old, or never given: ES must search again
    Unknown,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Refusal {
    Wrong,
    TooMany,
    Full,
}

struct Found {
    when: Time,
    state: State,
    opponent: Ticket,
    accepted: bool,
}

struct Player {
    search: Search,
    face: Option<Face>,
    /// The friend code of who has a profile
    code: Option<String>,
    /// Only counted, and forgotten with the ticket
    address: String,
    since: Time,
    seen: Time,
    /// In order of arrival
    rank: u64,
    found: Option<Found>,
}

#[derive(Default)]
pub struct Queue {
    players: HashMap<Ticket, Player>,
    arrivals: u64,
}

pub fn is_word(text: &str, longest: usize) -> bool {
    let right = |byte: u8| byte.is_ascii_alphanumeric() || b"._-".contains(&byte);
    (1..=longest).contains(&text.len()) && text.bytes().all(right)
}

fn is_sum(text: &str) -> bool {
    text.len() == 32
        && text
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
}

/// The name is shown to a stranger, and goes through `RetroArch`
pub fn clean_name(name: &str) -> String {
    let right = |c: &char| c.is_alphanumeric() || " ._-".contains(*c);
    let name: String = name.chars().filter(right).take(LONGEST_NAME).collect();
    let name = name.trim();
    if name.is_empty() { "Player" } else { name }.to_owned()
}

fn code(seed: CodeSeed) -> String {
    let mut code: String = seed
        .iter()
        .map(|byte| char::from(LETTERS[usize::from(*byte) % LETTERS.len()]))
        .collect();
    code.insert(4, '-');
    code
}

impl Player {
    fn is_gone(&self, now: Time) -> bool {
        match &self.found {
            Some(found) => now.saturating_sub(found.when) > MATCH_LIFE,
            None => now.saturating_sub(self.seen) > SILENCE,
        }
    }

    /// The best relay between two players and its ping, when they can play each other
    fn relay(&self, other: &Self, now: Time) -> Option<(u16, &str)> {
        let (a, b) = (&self.search, &other.search);
        let same = a.game == b.game && a.game_sum == b.game_sum && a.core_sum == b.core_sum;
        if !same {
            return None;
        }
        let waited = |player: &Self| now.saturating_sub(player.since) >= PATIENCE;
        let most = if waited(self) && waited(other) {
            WORST_PING
        } else {
            GOOD_PING
        };
        a.pings
            .iter()
            .filter_map(|(relay, ping)| Some((ping.saturating_add(*b.pings.get(relay)?), &**relay)))
            .min()
            .filter(|(ping, _)| *ping <= most)
    }
}

impl Queue {
    /// Adds a player. `ticket` is secret: it is the only proof of who asks next.
    pub fn enter(
        &mut self,
        ticket: Ticket,
        mut search: Search,
        address: String,
        now: Time,
    ) -> Result<(), Refusal> {
        let right = is_word(&search.game, 32)
            && is_sum(&search.game_sum)
            && is_sum(&search.core_sum)
            && (1..=MOST_RELAYS).contains(&search.pings.len())
            && search.pings.keys().all(|relay| is_word(relay, 32));
        if !right {
            return Err(Refusal::Wrong);
        }
        // the token has nothing to do here
        let (face, code) = match search.player.take() {
            Some(player) => (
                Some(player.face().ok_or(Refusal::Wrong)?),
                Some(player.token.friend_code()),
            ),
            None => (None, None),
        };
        self.players.retain(|_, player| !player.is_gone(now));
        if self.players.len() >= MOST_PLAYERS {
            return Err(Refusal::Full);
        }
        let same_address = |player: &&Player| player.address == address;
        if self.waiting().filter(same_address).count() >= MOST_PER_ADDRESS {
            return Err(Refusal::TooMany);
        }
        search.name = clean_name(&search.name);
        self.arrivals += 1;
        let player = Player {
            search,
            face,
            code,
            address,
            since: now,
            seen: now,
            rank: self.arrivals,
            found: None,
        };
        self.players.insert(ticket, player);
        Ok(())
    }

    /// What happened to a player, who may find an opponent now. The one who waited longest is chosen, and is the host.
    pub fn ask(&mut self, ticket: &Ticket, seed: CodeSeed, now: Time) -> State {
        self.players.retain(|_, player| !player.is_gone(now));
        let Some(player) = self.players.get_mut(ticket) else {
            return State::Unknown;
        };
        player.seen = now;
        if let Some(found) = &player.found {
            return found.state.clone();
        }

        let player = &self.players[ticket];
        let others = self.players.iter().filter_map(|(other, opponent)| {
            let free = other != ticket && opponent.found.is_none();
            let (ping, relay) = free.then(|| player.relay(opponent, now)).flatten()?;
            Some((opponent.rank, other, opponent, ping, relay))
        });
        let Some((_, other, opponent, ping, relay)) = others.min_by_key(|(rank, ..)| *rank) else {
            return State::Waiting;
        };

        let code = code(seed);
        let (mine, theirs) = if player.rank < opponent.rank {
            (Role::Host, Role::Join)
        } else {
            (Role::Join, Role::Host)
        };
        let matched = |role, opponent: &Player| State::Matched {
            role,
            code: code.clone(),
            opponent: opponent.search.name.clone(),
            relay: relay.to_owned(),
            ping,
            face: opponent.face.clone(),
        };
        let (other, mine, theirs) = (*other, matched(mine, opponent), matched(theirs, player));
        self.set_found(&other, *ticket, theirs, now);
        self.set_found(ticket, other, mine.clone(), now);
        mine
    }

    fn set_found(&mut self, ticket: &Ticket, opponent: Ticket, state: State, now: Time) {
        if let Some(player) = self.players.get_mut(ticket) {
            player.found = Some(Found {
                when: now,
                state,
                opponent,
                accepted: false,
            });
        }
    }

    /// This player wants the match. `Waiting` until the other one has answered; who refuses only has to leave.
    pub fn accept(&mut self, ticket: &Ticket, now: Time) -> State {
        self.players.retain(|_, player| !player.is_gone(now));
        let player = self.players.get_mut(ticket);
        let Some(found) = player.and_then(|player| player.found.as_mut()) else {
            return State::Unknown;
        };
        found.accepted = true;
        let (when, opponent) = (found.when, found.opponent);
        let opponent = self.players.get(&opponent);
        match opponent.and_then(|opponent| opponent.found.as_ref()) {
            Some(found) if found.accepted => State::Ready,
            Some(_) if now.saturating_sub(when) <= ANSWER => State::Waiting,
            _ => {
                // the other one cannot accept alone afterwards
                self.players.remove(ticket);
                State::Refused
            }
        }
    }

    /// The two players of a match that starts, when it counts for the ranking: both have a profile, not the same one, and
    /// are not in the same home, where one person could play for two. An empty address is not known: a server of tests.
    pub fn pair(&self, ticket: &Ticket) -> Option<Pair> {
        let player = self.players.get(ticket)?;
        let found = player.found.as_ref()?;
        let opponent = self.players.get(&found.opponent)?;
        let codes = [player.code.clone()?, opponent.code.clone()?];
        let same_home = !player.address.is_empty() && player.address == opponent.address;
        let right = codes[0] != codes[1] && !same_home;
        right.then(|| Pair {
            game: player.search.game.clone(),
            tickets: [*ticket, found.opponent],
            codes,
        })
    }

    /// This player could not be written: their matches do not count
    pub fn unrank(&mut self, ticket: &Ticket) {
        if let Some(player) = self.players.get_mut(ticket) {
            player.code = None;
        }
    }

    /// This player has another key now
    pub fn rename(&mut self, old: &str, new: &str) {
        for player in self.players.values_mut() {
            if player.code.as_deref() == Some(old) {
                player.code = Some(new.to_owned());
            }
        }
    }

    pub fn leave(&mut self, ticket: &Ticket) {
        self.players.remove(ticket);
    }

    /// How many players wait for each game
    pub fn counts(&self, now: Time) -> BTreeMap<String, usize> {
        let mut counts = BTreeMap::new();
        for player in self.waiting().filter(|player| !player.is_gone(now)) {
            *counts.entry(player.search.game.clone()).or_default() += 1;
        }
        counts
    }

    fn waiting(&self) -> impl Iterator<Item = &Player> {
        self.players
            .values()
            .filter(|player| player.found.is_none())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use es_utils::versus_room::Code;

    const SEED: CodeSeed = [7, 19, 3, 15, 9, 22, 20, 255];

    fn search(name: &str) -> Search {
        Search {
            game: "sfiii3".into(),
            game_sum: "0123456789abcdef0123456789abcdef".into(),
            core_sum: "fedcba9876543210fedcba9876543210".into(),
            name: name.into(),
            pings: BTreeMap::from([("madrid".into(), 20), ("nyc".into(), 60)]),
            player: None,
        }
    }

    fn enter(queue: &mut Queue, id: u8, change: impl FnOnce(&mut Search), now: Time) {
        let mut search = search(&format!("P{id}"));
        change(&mut search);
        queue.enter([id; 16], search, id.to_string(), now).unwrap();
    }

    fn matched(state: &State) -> (Role, &str, &str) {
        match state {
            State::Matched {
                role,
                code,
                opponent,
                ..
            } => (*role, code, opponent),
            other => panic!("{other:?}"),
        }
    }

    #[test]
    fn two_players() {
        let mut queue = Queue::default();
        enter(&mut queue, 1, |_| (), 0);
        assert_eq!(queue.ask(&[1; 16], SEED, 10), State::Waiting);
        enter(&mut queue, 2, |_| (), 20);
        assert_eq!(queue.counts(20)["sfiii3"], 2);

        let second = queue.ask(&[2; 16], SEED, 30);
        let first = queue.ask(&[1; 16], [0; 8], 40);
        let (role, code, opponent) = matched(&second);
        assert_eq!((role, opponent), (Role::Join, "P1"));
        assert_eq!(matched(&first), (Role::Host, code, "P2"));
        // ES understands it
        assert_eq!(Code::read(code.as_bytes()).unwrap().text(), code.as_bytes());

        // nobody else can take them, and the answer does not change
        enter(&mut queue, 3, |_| (), 50);
        assert_eq!(queue.ask(&[3; 16], SEED, 60), State::Waiting);
        assert_eq!(queue.ask(&[1; 16], [1; 8], 70), first);
        assert_eq!(queue.counts(70)["sfiii3"], 1);
    }

    #[test]
    fn ranked_pairs() {
        let meet = |tokens: [Option<&str>; 2], homes: [&str; 2]| {
            let mut queue = Queue::default();
            for id in 0..2_u8 {
                let side = usize::from(id);
                let mut search = search("Ken");
                search.player = tokens[side].map(|token| Identity {
                    token: token.repeat(64).try_into().unwrap(),
                    avatar: "cat".into(),
                    color: 1,
                });
                let home = homes[side].to_owned();
                queue.enter([id; 16], search, home, 0).unwrap();
            }
            assert_eq!(queue.pair(&[0; 16]), None);
            queue.ask(&[0; 16], SEED, 1);
            queue.pair(&[0; 16])
        };
        let pair = meet([Some("a"), Some("b")], ["x", "y"]).unwrap();
        assert_eq!((&*pair.game, pair.tickets), ("sfiii3", [[0; 16], [1; 16]]));
        assert_ne!(pair.codes[0], pair.codes[1]);
        assert!(meet([Some("a"), Some("b")], ["", ""]).is_some());
        for (tokens, homes) in [
            ([Some("a"), Some("b")], ["x", "x"]),
            ([Some("a"), Some("a")], ["x", "y"]),
            ([Some("a"), None], ["x", "y"]),
        ] {
            assert_eq!(meet(tokens, homes), None);
        }
    }

    #[test]
    fn both_accept() {
        let pair = || {
            let mut queue = Queue::default();
            enter(&mut queue, 1, |_| (), 0);
            assert_eq!(queue.accept(&[1; 16], 0), State::Unknown);
            enter(&mut queue, 2, |_| (), 0);
            matched(&queue.ask(&[2; 16], SEED, 0));
            queue
        };
        let mut queue = pair();
        assert_eq!(queue.accept(&[1; 16], 1), State::Waiting);
        assert_eq!(queue.accept(&[2; 16], ANSWER), State::Ready);
        // known a little later by the first one
        assert_eq!(queue.accept(&[1; 16], ANSWER + 500), State::Ready);

        let mut queue = pair();
        assert_eq!(queue.accept(&[1; 16], 1), State::Waiting);
        queue.leave(&[2; 16]);
        assert_eq!(queue.accept(&[1; 16], 2), State::Refused);

        // too late, for both
        let mut queue = pair();
        assert_eq!(queue.accept(&[1; 16], ANSWER + 1), State::Refused);
        assert_eq!(queue.accept(&[2; 16], ANSWER + 2), State::Refused);
        assert_eq!(queue.accept(&[2; 16], ANSWER + 3), State::Unknown);
    }

    #[test]
    fn longest_wait_first() {
        let mut queue = Queue::default();
        for id in 1..=2 {
            enter(&mut queue, id, |_| (), 0);
        }
        enter(&mut queue, 3, |_| (), 1);
        assert_eq!(matched(&queue.ask(&[3; 16], SEED, 2)).2, "P1");
    }

    #[test]
    fn only_the_same_files() {
        let changes: [fn(&mut Search); 3] = [
            |s| s.game = "kof98".into(),
            |s| s.game_sum = "0".repeat(32),
            |s| s.core_sum = "0".repeat(32),
        ];
        for change in changes {
            let mut queue = Queue::default();
            enter(&mut queue, 1, |_| (), 0);
            enter(&mut queue, 2, change, 0);
            assert_eq!(queue.ask(&[2; 16], SEED, PATIENCE + 1), State::Waiting);
        }
    }

    #[test]
    fn best_relay() {
        let mut queue = Queue::default();
        enter(&mut queue, 1, |_| (), 0);
        let near_nyc = |s: &mut Search| {
            s.pings = BTreeMap::from([("nyc".into(), 10), ("madrid".into(), 55)]);
        };
        enter(&mut queue, 2, near_nyc, 0);
        let State::Matched { relay, ping, .. } = queue.ask(&[2; 16], SEED, 1) else {
            panic!("a ping of 70 is good");
        };
        assert_eq!((&relay[..], ping), ("nyc", 70));
    }

    #[test]
    fn bad_connections() {
        let with = |ping| {
            let mut queue = Queue::default();
            enter(&mut queue, 1, |_| (), 0);
            let change = move |s: &mut Search| s.pings = BTreeMap::from([("madrid".into(), ping)]);
            enter(&mut queue, 2, change, 1_000);
            queue
        };
        let is_matched = |queue: &mut Queue, now| queue.ask(&[1; 16], SEED, now) != State::Waiting;
        // good at once, average only when both have waited, bad never
        assert!(is_matched(&mut with(GOOD_PING - 20), 1_000));
        let mut average = with(WORST_PING - 20);
        assert!(!is_matched(&mut average, PATIENCE));
        assert!(is_matched(&mut average, PATIENCE + 1_000));
        assert!(!is_matched(&mut with(WORST_PING - 19), PATIENCE + 1_000));
        assert!(!is_matched(&mut with(u16::MAX), PATIENCE + 1_000));

        // no relay in common
        let mut queue = Queue::default();
        enter(&mut queue, 1, |_| (), 0);
        let other = |s: &mut Search| s.pings = BTreeMap::from([("saopaulo".into(), 1)]);
        enter(&mut queue, 2, other, 0);
        assert!(!is_matched(&mut queue, PATIENCE));
    }

    #[test]
    fn who_leaves_is_forgotten() {
        let mut queue = Queue::default();
        enter(&mut queue, 1, |_| (), 0);
        queue.leave(&[1; 16]);
        assert_eq!(queue.ask(&[1; 16], SEED, 1), State::Unknown);

        enter(&mut queue, 2, |_| (), 0);
        assert!(queue.counts(SILENCE + 1).is_empty());
        enter(&mut queue, 3, |_| (), SILENCE + 1);
        assert_eq!(queue.ask(&[3; 16], SEED, SILENCE + 1), State::Waiting);
        assert_eq!(queue.ask(&[2; 16], SEED, SILENCE + 1), State::Unknown);

        enter(&mut queue, 4, |_| (), SILENCE + 1);
        matched(&queue.ask(&[4; 16], SEED, SILENCE + 1));
        let late = SILENCE + 2 + MATCH_LIFE;
        assert_eq!(queue.ask(&[4; 16], SEED, late), State::Unknown);
    }

    #[test]
    fn wrong_requests() {
        let mut queue = Queue::default();
        let changes: [fn(&mut Search); 6] = [
            |s| s.pings.clear(),
            |s| s.pings = BTreeMap::from([("a|b".into(), 1)]),
            |s| s.game = String::new(),
            |s| s.game = "../x".into(),
            |s| s.game_sum = "0A".repeat(16),
            |s| s.core_sum = "0".repeat(33),
        ];
        for change in changes {
            let mut search = search("A");
            change(&mut search);
            let answer = queue.enter([1; 16], search, "a".into(), 0);
            assert_eq!(answer, Err(Refusal::Wrong));
        }
    }

    #[test]
    fn too_many_from_one_address() {
        let mut queue = Queue::default();
        let mut add = |id| queue.enter([id; 16], search("A"), "a".into(), 0);
        for id in 0..4 {
            add(id).unwrap();
        }
        assert_eq!(add(9), Err(Refusal::TooMany));
    }

    #[test]
    fn names() {
        for (name, clean) in [
            ("  Ken\u{202e}<b>|\n ", "Kenb"),
            ("", "Player"),
            ("#", "Player"),
            ("Élodie", "Élodie"),
            ("12345678901234567890", "1234567890123456"),
        ] {
            assert_eq!(clean_name(name), clean);
        }
    }
}
