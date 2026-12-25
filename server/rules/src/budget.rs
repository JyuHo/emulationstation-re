//! What the relay of the matches may cost in a day. The free plan of the host counts the messages of all the players
//! together, and refuses everything once its limit is reached, the search of an opponent too: the relay stops well before.
//!
//! The matches pay in advance, slice by slice. When most of the day is spent, no new match starts, and those that are being
//! played go on.
//!
//! The players who have ranked matches have a part of the day for them alone: who comes from nowhere, even from many
//! addresses, cannot take it.

use crate::Time;
use serde::{Deserialize, Serialize};
use std::collections::HashMap;

/// Messages of both players, for one slice
pub const SLICE: u32 = 12_000;
/// Before, a player is a guest here
pub const KNOWN: u32 = 3;

/// Twenty messages are one request for the host
const COST: u32 = SLICE / 20;

/// As the host counts them, in UTC
const DAY: Time = 24 * 60 * 60 * 1000;

/// Of the 100,000 requests of a day
struct Share {
    /// Beyond, no new match
    new_matches: u32,
    /// Beyond, the matches stop
    all_matches: u32,
    /// Of one home, for a new match: nobody can use the day of the others. A match can go on for as long again.
    home: u32,
}

const GUESTS: Share = Share {
    new_matches: 20_000,
    all_matches: 30_000,
    home: 6_000,
};
const PLAYERS: Share = Share {
    new_matches: 30_000,
    all_matches: 40_000,
    home: 12_000,
};

/// Who pays for one side of a match
#[derive(Clone, Debug, Deserialize, PartialEq, Eq, Serialize)]
pub struct Payer {
    pub home: String,
    /// Has ranked matches
    pub known: bool,
}

/// What the host writes down
#[derive(Clone, Copy, Debug, Default, Deserialize, PartialEq, Eq, Serialize)]
#[serde(default)]
pub struct Spent {
    day: Time,
    guests: u32,
    players: u32,
}

#[derive(Default)]
pub struct Budget {
    spent: Spent,
    /// Only in the memory, and only for the day
    homes: HashMap<String, u32>,
}

impl Budget {
    pub fn restore(spent: Spent) -> Self {
        Self {
            spent,
            homes: HashMap::new(),
        }
    }

    pub const fn spent(&self) -> Spent {
        self.spent
    }

    /// Can this player start a match?
    pub fn is_open(&mut self, payer: &Payer, now: Time) -> bool {
        self.turn(now);
        let (spent, share) = self.share(payer.known);
        *spent < share.new_matches && self.of(payer) < share.home
    }

    /// Pays a slice for the sides of a match, that can be of the same home. False: the match has to stop.
    pub fn pay(&mut self, payers: &[Payer], now: Time) -> bool {
        self.turn(now);
        if payers.is_empty() {
            return false;
        }
        let part = COST / u32::try_from(payers.len()).unwrap_or(COST);
        for payer in payers {
            let of_home = self.of(payer);
            let (spent, share) = self.share(payer.known);
            if *spent + COST > share.all_matches || of_home >= 2 * share.home {
                return false;
            }
        }
        for payer in payers {
            *self.share(payer.known).0 += part;
            *self.homes.entry(payer.home.clone()).or_default() += part;
        }
        true
    }

    const fn share(&mut self, known: bool) -> (&mut u32, &'static Share) {
        if known {
            (&mut self.spent.players, &PLAYERS)
        } else {
            (&mut self.spent.guests, &GUESTS)
        }
    }

    fn of(&self, payer: &Payer) -> u32 {
        self.homes.get(&payer.home).copied().unwrap_or_default()
    }

    fn turn(&mut self, now: Time) {
        let day = now / DAY;
        if self.spent.day != day {
            self.spent = Spent {
                day,
                ..Spent::default()
            };
            self.homes.clear();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn payer(home: &str, known: bool) -> Payer {
        Payer {
            home: home.into(),
            known,
        }
    }

    fn pair(id: u32, known: bool) -> [Payer; 2] {
        [
            payer(&format!("a{id}"), known),
            payer(&format!("b{id}"), known),
        ]
    }

    #[test]
    fn a_day() {
        // the host stops everything at 100,000
        const { assert!(GUESTS.all_matches + PLAYERS.all_matches <= 70_000) };
        for (known, share) in [(false, GUESTS), (true, PLAYERS)] {
            let new = payer("new", known);
            let mut budget = Budget::default();
            let mut slices = 0;
            while budget.is_open(&new, DAY) {
                assert!(budget.pay(&pair(slices, known), DAY));
                slices += 1;
            }
            assert_eq!(slices, share.new_matches.div_ceil(COST));
            // those that are being played go on, up to a limit
            while budget.pay(&pair(slices, known), DAY) {
                slices += 1;
            }
            assert_eq!(slices, share.all_matches / COST);
            // the others still have their part
            assert!(budget.is_open(&payer("new", !known), DAY));
            assert!(budget.pay(&pair(0, !known), DAY));

            // starting again does not give another day, midnight does
            let mut again = Budget::restore(budget.spent());
            assert!(!again.is_open(&new, 2 * DAY - 1));
            assert!(!again.pay(&pair(0, known), 2 * DAY - 1));
            assert!(again.is_open(&new, 2 * DAY));
            assert!(again.pay(&pair(0, known), 2 * DAY));
        }
    }

    #[test]
    fn a_home() {
        let mut budget = Budget::default();
        let both = [payer("ken", true), payer("ryu", false)];
        let mut slices = 0;
        while budget.is_open(&both[1], 0) {
            assert!(budget.pay(&both, 0));
            slices += 1;
        }
        assert_eq!(slices, 2 * GUESTS.home / COST);
        assert!(budget.is_open(&both[0], 0) && budget.is_open(&payer("other", false), 0));
        assert!(budget.pay(&both, 0));
        // alone, a home pays for two
        let mut alone = 0;
        while budget.pay(&[payer("alone", false)], 0) {
            alone += 1;
        }
        assert_eq!(alone, 2 * GUESTS.home / COST);
        assert!(!budget.pay(&[], 0));
    }

    #[test]
    fn what_was_written_before_is_read() {
        let old = r#"{"day": 3, "requests": 1200}"#;
        let spent: Spent = serde_json::from_str(old).unwrap();
        assert_eq!((spent.day, spent.players), (3, 0));
    }
}
