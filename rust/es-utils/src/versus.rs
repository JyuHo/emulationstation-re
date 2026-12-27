//! A match between two players: its definition, and the referee that finds the winner in the memory of the game. In a game
//! where both are on the same side, there is no winner to find.
//!
//! Each player has their own referee, and the result only counts when both say the same.

use crate::challenge::{conditions, is_name, texts};
use crate::challenge_memory::{Cell, Condition};
use crate::json::Json;
use crate::json_view::View;
use crate::versus_cartridge::Cartridge;
use crate::versus_files::Files;

const FORMAT: i32 = 1;

/// How long the memory must say the same before it is believed: during a netplay game, it can hold for a moment what
/// `RetroArch` guessed.
const HOLD: f64 = 0.5;

#[derive(Clone, Debug, PartialEq)]
pub struct Versus {
    pub id: Vec<u8>,
    pub name: Vec<u8>,
    /// The kind of game, as in a challenge
    pub genre: Vec<u8>,
    pub system: Vec<u8>,
    pub core: Vec<u8>,
    pub emulator: Emulator,
    /// The names of the files of the game, without extension
    pub games: Vec<Vec<u8>>,
    /// What must be in them
    pub files: Files,
    /// The game of a console
    pub cartridge: Option<Cartridge>,
    /// None when both players are on the same side
    pub duel: Option<Duel>,
}

/// What runs the game
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Emulator {
    /// `RetroArch`, with its own netplay
    #[default]
    Libretro,
    /// The two players are connected through the server
    Flycast,
}

impl Emulator {
    fn read(name: &[u8]) -> Result<Self, String> {
        match name {
            b"" | b"libretro" => Ok(Emulator::Libretro),
            b"flycast" => Ok(Emulator::Flycast),
            _ => Err("its \"emulator\" is unknown".into()),
        }
    }
}

/// The wins of a player
#[derive(Clone, Debug, PartialEq)]
pub struct Wins {
    pub cell: Cell,
    /// For a game that only says who won: one win when the number has one of these bits
    mask: Option<i64>,
}

impl Wins {
    fn read(wins: View) -> Result<Self, &'static str> {
        let mask = wins.get("mask");
        let cell = Cell::read(wins)?;
        Ok(match mask.exists() {
            true => Wins {
                cell,
                mask: Some(mask.integer().ok_or("the mask is not a number")?),
            },
            false => Wins { cell, mask: None },
        })
    }

    pub fn of(&self, number: i64) -> i64 {
        self.mask
            .map_or(number, |mask| i64::from(number & mask != 0))
    }
}

/// Where to find who wins
#[derive(Clone, Debug, PartialEq)]
pub struct Duel {
    /// How many wins each player has in this match: rounds, or members of the other team
    pub wins: [Wins; 2],
    /// How many of them end the match
    pub target: i64,
    /// True while each player is a person: a game against the computer is not a match
    pub humans: [Condition; 2],
    /// True during a fight, for the games where `humans` can stay true between two matches
    pub playing: Option<Condition>,
    /// The game counts the matches that a player won in a row: the winner is the one whose number goes up
    pub is_streak: bool,
    /// All true when a new match can start, for the games where nothing else says that the last one is left
    pub starts: Vec<Condition>,
}

fn pair<T>(
    list: View,
    name: &str,
    read: impl Fn(View) -> Result<T, &'static str>,
) -> Result<[T; 2], String> {
    let items: Result<Vec<T>, _> = list.items().map(read).collect();
    let items = items.map_err(|why| format!("\"{name}\": {why}"))?;
    items
        .try_into()
        .map_err(|_| format!("\"{name}\" must have two values"))
}

impl Duel {
    fn read(root: View) -> Result<Self, String> {
        let target: Option<i64> = root.get("target").integer();
        Ok(Duel {
            wins: pair(root.get("wins"), "wins", Wins::read)?,
            target: target
                .filter(|target| (1..=99).contains(target))
                .ok_or("\"target\" is not between 1 and 99")?,
            humans: pair(root.get("humans"), "humans", Condition::read)?,
            playing: match root.get("playing") {
                playing if playing.exists() => {
                    Some(Condition::read(playing).map_err(|why| format!("\"playing\": {why}"))?)
                }
                _ => None,
            },
            is_streak: root.get("streak").is_true(),
            starts: match root.get("starts") {
                starts if starts.exists() => conditions(root, "starts")?,
                _ => Vec::new(),
            },
        })
    }

    pub fn referee(&self) -> Referee {
        Referee {
            target: self.target,
            is_streak: self.is_streak,
            ..Referee::default()
        }
    }
}

impl Versus {
    pub fn read(json: &[u8]) -> Result<Self, String> {
        let json = Json::parse(json)?;
        let root = View::root(&json);
        if root.get("format").integer() != Some(FORMAT) {
            return Err(format!(
                "its format is not {FORMAT}: ES may be too old for it"
            ));
        }
        let name = |name: &str| {
            let text = root.field(name);
            let wrong = || format!("\"{name}\" must only have letters, digits, - and _");
            is_name(text).then(|| text.to_vec()).ok_or_else(wrong)
        };
        let duel = match root.field("mode") {
            b"" => Some(Duel::read(root)?),
            b"coop" => None,
            _ => return Err("its \"mode\" is unknown".into()),
        };
        let versus = Versus {
            id: name("id")?,
            name: root.field("name").to_vec(),
            genre: root.field("genre").to_vec(),
            system: name("system")?,
            core: name("core")?,
            emulator: Emulator::read(root.field("emulator"))?,
            games: texts(root.get("games")),
            files: Files::read(root)?,
            cartridge: Cartridge::read(root.get("cartridge"))?,
            duel,
        };
        if versus.games.is_empty() {
            return Err("\"games\" is empty".into());
        }
        Ok(versus)
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Outcome {
    /// 0 is the player on the left
    Won(usize),
    Draw,
    /// A player left, or the computer took their place, before the end
    Abandoned,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Event {
    Started,
    Wins([i64; 2]),
    Over(Outcome, [i64; 2]),
}

/// What the memory says
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Sample {
    pub humans: bool,
    /// A new match can start
    pub starts: bool,
    pub wins: [i64; 2],
}

#[derive(Default)]
pub struct Referee {
    target: i64,
    /// What was read last, and since when
    seen: Option<(Sample, f64)>,
    /// The wins of the match that is being played
    open: Option<[i64; 2]>,
    is_streak: bool,
    /// The matches that each player had won before this one
    before: [i64; 2],
    /// The match is over, but nobody has left the fight yet
    rests: bool,
}

impl Referee {
    /// The wins of this match only
    fn count(&mut self, mut sample: Sample) -> Sample {
        sample.humans &= sample.starts || self.open.is_some();
        if !self.is_streak {
            return sample;
        }
        self.rests &= sample.humans;
        if self.open.is_none() {
            self.before = sample.wins;
            sample.humans &= !self.rests;
        }
        // the one who loses starts again from 0
        for (wins, before) in sample.wins.iter_mut().zip(self.before) {
            *wins = (*wins - before).max(0);
        }
        sample
    }

    /// `now` is in seconds, and never goes back.
    pub fn sample(&mut self, now: f64, sample: Sample) -> Option<Event> {
        let since = match self.seen {
            Some((seen, since)) if seen == sample => since,
            _ => now,
        };
        self.seen = Some((sample, since));
        if now - since < HOLD {
            return None;
        }

        let sample = self.count(sample);
        let Some(wins) = self.open else {
            // the wins of the last match can stay for a moment
            let starts = sample.humans && sample.wins == [0, 0];
            self.open = starts.then_some([0, 0]);
            return starts.then_some(Event::Started);
        };
        let over = sample.wins.map(|wins| wins >= self.target);
        let outcome = match over {
            [true, true] => Some(Outcome::Draw),
            [true, false] => Some(Outcome::Won(0)),
            [false, true] => Some(Outcome::Won(1)),
            // the wins never go down in a match
            [false, false]
                if !sample.humans || sample.wins[0] < wins[0] || sample.wins[1] < wins[1] =>
            {
                self.open = None;
                return Some(Event::Over(Outcome::Abandoned, wins));
            }
            [false, false] => None,
        };
        if let Some(outcome) = outcome {
            self.open = None;
            self.rests = true;
            return Some(Event::Over(outcome, sample.wins));
        }
        self.open = Some(sample.wins);
        (sample.wins != wins).then_some(Event::Wins(sample.wins))
    }
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;

    pub const DEFINITION: &str = r#"{"format":1,"id":"kof98","name":"KOF","system":"arcade","core":"fbneo","games":["kof98"],
        "wins":[{"address":"a868","space":"ram"},{"address":"a869","space":"ram"}],"target":3,
        "humans":[{"address":"fdb7","space":"ram","value":1},{"address":"fdb6","space":"ram","value":1}]}"#;

    /// Four samples for each second; the events
    fn play(samples: &[(bool, [i64; 2], usize)]) -> Vec<Event> {
        play_with(
            Referee {
                target: 2,
                ..Referee::default()
            },
            samples,
        )
    }

    fn play_with(mut referee: Referee, samples: &[(bool, [i64; 2], usize)]) -> Vec<Event> {
        let mut now = 0.0;
        let mut events = Vec::new();
        for &(humans, wins, count) in samples {
            for _ in 0..count {
                let starts = true;
                events.extend(referee.sample(
                    now,
                    Sample {
                        humans,
                        starts,
                        wins,
                    },
                ));
                now += 0.25;
            }
        }
        events
    }

    #[test]
    fn definitions() {
        let versus = Versus::read(DEFINITION.as_bytes()).unwrap();
        let duel = versus.duel.unwrap();
        assert_eq!(
            (
                duel.target,
                duel.wins[1].cell.address,
                duel.humans[0].cell.address
            ),
            (3, 0xa869, 0xfdb7)
        );
        for (right, wrong, why) in [
            (r#""format":1"#, r#""format":2"#, "format"),
            (r#""name":"KOF""#, r#""mode":"race""#, "\"mode\""),
            (r#""target":3"#, r#""target":0"#, "\"target\""),
            (r#"{"address":"a868","space":"ram"},"#, "", "two values"),
            (r#","value":1}]"#, "}]", "\"humans\""),
            (r#"["kof98"]"#, "[]", "\"games\""),
        ] {
            let definition = DEFINITION.replacen(right, wrong, 1);
            assert_ne!(definition, DEFINITION);
            let error = Versus::read(definition.as_bytes()).unwrap_err();
            assert!(error.contains(why), "{error}");
        }
    }

    /// As in Capcom vs. SNK 2
    #[test]
    fn a_game_that_only_says_who_won() {
        let wins = r#"{"address":"a868","space":"ram"},{"address":"a869","space":"ram"}"#;
        let one = r#"{"address":"be","mask":1},{"address":"be","mask":2}"#;
        let definition = DEFINITION.replacen(wins, one, 1);
        assert_ne!(definition, DEFINITION);
        let duel = Versus::read(definition.as_bytes()).unwrap().duel.unwrap();
        for (number, wins) in [(0, [0, 0]), (1, [1, 0]), (2, [0, 1]), (3, [1, 1])] {
            assert_eq!([0, 1].map(|side: usize| duel.wins[side].of(number)), wins);
        }
    }

    #[test]
    fn a_game_on_the_same_side() {
        let definition =
            br#"{"format":1,"id":"mslugx","name":"Metal Slug X","mode":"coop","system":"arcade",
            "core":"fbneo","games":["mslugx"]}"#;
        assert_eq!(Versus::read(definition).unwrap().duel, None);
    }

    /// The games that ES has
    #[test]
    fn shipped_definitions() {
        let folder = concat!(env!("CARGO_MANIFEST_DIR"), "/../../resources/versus");
        let mut count = 0;
        for file in std::fs::read_dir(folder).unwrap() {
            let path = file.unwrap().path();
            let versus = Versus::read(&std::fs::read(&path).unwrap()).unwrap();
            assert_eq!(path.file_stem().unwrap().as_encoded_bytes(), versus.id);
            assert!(!versus.genre.is_empty());
            count += 1;
        }
        assert!(count > 0);
    }

    /// As in Marvel vs. Capcom 2
    #[test]
    fn matches_won_in_a_row() {
        let definition = DEFINITION.replacen(
            "\"target\":3",
            r#""target":1,"streak":true,"playing":{"address":"0c","value":1}"#,
            1,
        );
        let duel = Versus::read(definition.as_bytes()).unwrap().duel.unwrap();
        assert_eq!(duel.playing.as_ref().unwrap().cell.address, 0x0c);
        let over = |winner, wins| Event::Over(Outcome::Won(winner), wins);
        let events = play_with(
            duel.referee(),
            &[
                (true, [0, 3], 4),
                (true, [1, 0], 20), // the fight is still there for a while
                (false, [1, 0], 4),
                (true, [1, 0], 4),
                (true, [2, 0], 8),
                (false, [2, 0], 4),
                (true, [2, 0], 4),
                (true, [0, 1], 8),
                (false, [0, 1], 4),
                (true, [0, 1], 4),
                (false, [0, 1], 4),
            ],
        );
        assert_eq!(
            events,
            [
                Event::Started,
                over(0, [1, 0]),
                Event::Started,
                over(0, [1, 0]),
                Event::Started,
                over(1, [0, 1]),
                Event::Started,
                Event::Over(Outcome::Abandoned, [0, 0])
            ]
        );
    }

    /// As in Super Mario Kart: the game never erases the wins, and always says that two people play
    #[test]
    fn races() {
        let definition = DEFINITION.replacen(
            "\"target\":3",
            r#""target":2,"streak":true,"starts":[{"address":"36","value":2},{"address":"101","not":0}]"#,
            1,
        );
        let duel = Versus::read(definition.as_bytes()).unwrap().duel.unwrap();
        assert_eq!(duel.starts.len(), 2);
        let mut referee = duel.referee();
        let mut now = 0.0;
        let mut events = Vec::new();
        for (starts, wins) in [
            (false, [0, 0]),
            (true, [0, 0]),
            (true, [1, 0]),
            (false, [1, 0]), // the next race of the same match
            (true, [1, 0]),
            (true, [1, 1]),
            (true, [2, 1]),
            (true, [2, 1]), // its results are still there
            (false, [2, 1]),
            (true, [2, 1]),
            (true, [2, 2]),
            (true, [2, 3]),
            (false, [2, 3]),
        ] {
            for _ in 0..5 {
                let humans = true;
                events.extend(referee.sample(
                    now,
                    Sample {
                        humans,
                        starts,
                        wins,
                    },
                ));
                now += 0.25;
            }
        }
        assert_eq!(
            events,
            [
                Event::Started,
                Event::Wins([1, 0]),
                Event::Wins([1, 1]),
                Event::Over(Outcome::Won(0), [2, 1]),
                Event::Started,
                Event::Wins([0, 1]),
                Event::Over(Outcome::Won(1), [0, 2]),
            ]
        );
    }

    #[test]
    fn a_match() {
        let events = play(&[
            (true, [0, 0], 4),
            (true, [0, 1], 4),
            (true, [1, 1], 4),
            (true, [2, 1], 8),
            (false, [2, 1], 4),
        ]);
        let won = Event::Over(Outcome::Won(0), [2, 1]);
        assert_eq!(
            events,
            [
                Event::Started,
                Event::Wins([0, 1]),
                Event::Wins([1, 1]),
                won
            ]
        );
    }

    #[test]
    fn a_guess_is_not_a_win() {
        let events = play(&[
            (true, [0, 0], 4),
            (true, [0, 1], 4),
            (true, [0, 2], 2),
            (true, [0, 1], 4),
            (true, [2, 1], 1),
            (true, [0, 2], 4),
        ]);
        let won = Event::Over(Outcome::Won(1), [0, 2]);
        assert_eq!(events, [Event::Started, Event::Wins([0, 1]), won]);
    }

    #[test]
    fn a_rematch_starts_from_nothing() {
        let events = play(&[
            (true, [0, 0], 4),
            (true, [0, 2], 12),
            (true, [0, 0], 4),
            (true, [2, 2], 4),
        ]);
        let first = Event::Over(Outcome::Won(1), [0, 2]);
        assert_eq!(
            events,
            [
                Event::Started,
                first,
                Event::Started,
                Event::Over(Outcome::Draw, [2, 2])
            ]
        );
    }

    #[test]
    fn the_computer_is_not_an_opponent() {
        assert_eq!(play(&[(false, [0, 0], 8), (false, [2, 0], 8)]), []);
        let abandoned = Event::Over(Outcome::Abandoned, [1, 0]);
        let events = play(&[
            (true, [0, 0], 4),
            (true, [1, 0], 4),
            (false, [1, 0], 4),
            (false, [2, 0], 8),
        ]);
        assert_eq!(events, [Event::Started, Event::Wins([1, 0]), abandoned]);
    }
}
