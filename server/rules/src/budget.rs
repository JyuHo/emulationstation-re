//! What the relay of the matches may cost in a day. The free plan of the host counts the messages of all the players
//! together, and refuses everything once its limit is reached, the search of an opponent too: the relay stops well before.
//!
//! The matches pay in advance, slice by slice. When most of the day is spent, no new match starts, and those that are being
//! played go on.

use crate::Time;
use serde::{Deserialize, Serialize};
use std::collections::HashMap;

/// Messages of both players, for one slice
pub const SLICE: u32 = 12_000;

/// Twenty messages are one request for the host
const COST: u32 = SLICE / 20;
/// Of the 100,000 requests of a day
const NEW_MATCHES: u32 = 40_000;
const ALL_MATCHES: u32 = 70_000;
/// Of one home: nobody can use the day of the others
const HOME: u32 = 12_000;

/// As the host counts them, in UTC
const DAY: Time = 24 * 60 * 60 * 1000;

/// What the host writes down
#[derive(Clone, Copy, Debug, Default, Deserialize, PartialEq, Eq, Serialize)]
pub struct Spent {
    day: Time,
    requests: u32,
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

    /// Can this home start a match?
    pub fn is_open(&mut self, home: &str, now: Time) -> bool {
        self.turn(now);
        self.spent.requests < NEW_MATCHES && self.of(home) < HOME
    }

    /// Pays a slice for the homes of a match, that can be the same. False: the match has to stop.
    pub fn pay(&mut self, homes: &[String], now: Time) -> bool {
        self.turn(now);
        let most = u32::try_from(homes.len()).unwrap_or(1).max(1);
        if homes.is_empty() || self.spent.requests + COST > ALL_MATCHES {
            return false;
        }
        // a match that started just before the limit of its home can go on for as long again
        if homes.iter().any(|home| self.of(home) >= 2 * HOME) {
            return false;
        }
        self.spent.requests += COST;
        for home in homes {
            *self.homes.entry(home.clone()).or_default() += COST / most;
        }
        true
    }

    fn of(&self, home: &str) -> u32 {
        self.homes.get(home).copied().unwrap_or_default()
    }

    fn turn(&mut self, now: Time) {
        let day = now / DAY;
        if self.spent.day != day {
            self.spent = Spent { day, requests: 0 };
            self.homes.clear();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn homes(id: u32) -> [String; 2] {
        [format!("a{id}"), format!("b{id}")]
    }

    #[test]
    fn a_day() {
        let mut budget = Budget::default();
        let mut slices = 0;
        while budget.is_open("new", DAY) {
            assert!(budget.pay(&homes(slices), DAY));
            slices += 1;
        }
        assert_eq!(slices, NEW_MATCHES.div_ceil(COST));
        // those that are being played go on, up to a limit
        while budget.pay(&homes(slices), DAY) {
            slices += 1;
        }
        assert_eq!(slices, ALL_MATCHES / COST);

        // starting again does not give another day, midnight does
        let mut again = Budget::restore(budget.spent());
        assert!(!again.is_open("new", 2 * DAY - 1));
        assert!(!again.pay(&homes(0), 2 * DAY - 1));
        assert!(again.is_open("new", 2 * DAY));
        assert!(again.pay(&homes(0), 2 * DAY));
        assert_eq!(again.spent().requests, COST);
    }

    #[test]
    fn a_home() {
        let mut budget = Budget::default();
        let both = ["ken".to_owned(), "ryu".to_owned()];
        let mut slices = 0;
        while budget.is_open("ken", 0) {
            assert!(budget.pay(&both, 0));
            slices += 1;
        }
        assert_eq!(slices, 2 * HOME / COST);
        assert!(budget.is_open("somebody", 0));
        assert!(budget.pay(&both, 0));
        // alone, a home pays for two
        let mut alone = 0;
        while budget.pay(&["alone".to_owned()], 0) {
            alone += 1;
        }
        assert_eq!(alone, 2 * HOME / COST);
        assert!(!budget.pay(&[], 0));
    }
}
