//! How strong a player is in a game: Glicko-2, by Mark Glickman, with one match at a time.
//! <http://www.glicko.net/glicko/glicko2.pdf>

use serde::{Deserialize, Serialize};
use std::f64::consts::PI;

/// Between the numbers that are shown and the ones of the formulas
const SCALE: f64 = 173.7178;
const START: f64 = 1500.0;
/// Nothing is known about a new player
const UNKNOWN: f64 = 350.0;
/// Always some doubt, or a rating would not move anymore
const SURE: f64 = 45.0;
const VOLATILITY: f64 = 0.06;
/// How much the volatility can change
const TAU: f64 = 0.5;
const PRECISION: f64 = 0.000_001;

/// Before, a player is not in the ranking
pub const PLACED: u32 = 10;

/// From the side of a player
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Result {
    Won,
    Lost,
    Drawn,
}

impl Result {
    pub fn other_side(self) -> Self {
        match self {
            Result::Won => Result::Lost,
            Result::Lost => Result::Won,
            Result::Drawn => Result::Drawn,
        }
    }

    fn points(self) -> f64 {
        match self {
            Result::Won => 1.0,
            Result::Lost => 0.0,
            Result::Drawn => 0.5,
        }
    }
}

#[derive(Clone, Debug, PartialEq, Deserialize, Serialize)]
pub struct Rating {
    pub rating: f64,
    pub deviation: f64,
    pub volatility: f64,
    pub won: u32,
    pub lost: u32,
    pub drawn: u32,
    /// Of the last match
    pub day: u32,
}

/// Less and less for the same opponent on the same day, then nothing: two players could agree on who wins
pub fn weight(met_today: u32) -> f64 {
    match met_today {
        0..=2 => 1.0,
        3..=5 => 0.5,
        6..=9 => 0.25,
        _ => 0.0,
    }
}

/// A win against somebody new says little, and one person can make many new players. Between two new ones it counts for more,
/// or nobody could start.
pub fn trust(own_matches: u32, other_matches: u32) -> f64 {
    match (own_matches < PLACED, other_matches < PLACED) {
        (_, false) => 1.0,
        (true, true) => 0.5,
        (false, true) => 0.25,
    }
}

fn shrink(deviation: f64) -> f64 {
    1.0 / (1.0 + 3.0 * deviation * deviation / (PI * PI)).sqrt()
}

/// The new volatility, by the method of the "Illinois algorithm" of the paper
fn volatility(old: f64, deviation: f64, variance: f64, change: f64) -> f64 {
    let start = (old * old).ln();
    let (square, spread) = (change * change, deviation * deviation + variance);
    let f = |x: f64| {
        let e = x.exp();
        e * (square - spread - e) / (2.0 * (spread + e).powi(2)) - (x - start) / (TAU * TAU)
    };
    let mut a = start;
    let mut b = if square > spread {
        (square - spread).ln()
    } else {
        let below = (1..100).map(|k| start - f64::from(k) * TAU);
        below.clone().find(|x| f(*x) >= 0.0).unwrap_or(start)
    };
    let (mut at_a, mut at_b) = (f(a), f(b));
    for _ in 0..100 {
        if (b - a).abs() <= PRECISION {
            break;
        }
        let c = a + (a - b) * at_a / (at_b - at_a);
        let at_c = f(c);
        if at_c * at_b <= 0.0 {
            (a, at_a) = (b, at_b);
        } else {
            at_a /= 2.0;
        }
        (b, at_b) = (c, at_c);
    }
    (a / 2.0).exp()
}

/// The rating, the deviation and the volatility after some matches
fn compute(player: (f64, f64, f64), matches: &[((f64, f64), f64)]) -> (f64, f64, f64) {
    let (rating, deviation, old) = player;
    let mu = (rating - START) / SCALE;
    let phi = deviation / SCALE;
    let (mut information, mut surprise) = (0.0, 0.0);
    for ((rating, deviation), points) in matches {
        let g = shrink(deviation / SCALE);
        let expected = 1.0 / (1.0 + (-g * (mu - (rating - START) / SCALE)).exp());
        information += g * g * expected * (1.0 - expected);
        surprise += g * (points - expected);
    }
    let variance = 1.0 / information;
    let new = volatility(old, phi, variance, variance * surprise);
    let before = phi * phi + new * new;
    let phi = 1.0 / (1.0 / before + information).sqrt();
    (
        START + SCALE * (mu + phi * phi * surprise),
        phi * SCALE,
        new,
    )
}

impl Rating {
    pub fn new(day: u32) -> Self {
        Rating {
            rating: START,
            deviation: UNKNOWN,
            volatility: VOLATILITY,
            won: 0,
            lost: 0,
            drawn: 0,
            day,
        }
    }

    pub fn played(&self) -> u32 {
        self.won + self.lost + self.drawn
    }

    /// Each day without a match makes it less sure
    fn rested(&self, today: u32) -> f64 {
        let days = f64::from(today.saturating_sub(self.day));
        let doubt = (self.volatility * SCALE).powi(2) * days;
        (self.deviation.powi(2) + doubt).sqrt().min(UNKNOWN)
    }

    /// After a match against `other`, that counts for `weight`
    #[must_use]
    pub fn after(&self, other: &Self, result: Result, weight: f64, today: u32) -> Self {
        let deviation = self.rested(today);
        let opponent = (other.rating, other.rested(today));
        let player = (self.rating, deviation, self.volatility);
        let (rating, sure, volatility) = compute(player, &[(opponent, result.points())]);
        let part = |old: f64, new: f64| old + weight * (new - old);
        let mut next = Rating {
            rating: part(self.rating, rating).clamp(100.0, 4000.0),
            deviation: part(deviation, sure).clamp(SURE, UNKNOWN),
            volatility: part(self.volatility, volatility),
            day: today,
            ..self.clone()
        };
        *match result {
            Result::Won => &mut next.won,
            Result::Lost => &mut next.lost,
            Result::Drawn => &mut next.drawn,
        } += 1;
        next
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn close(a: f64, b: f64, most: f64) {
        assert!((a - b).abs() < most, "{a} is not {b}");
    }

    /// The example of the paper
    #[test]
    fn paper() {
        let matches = [
            ((1400.0, 30.0), 1.0),
            ((1550.0, 100.0), 0.0),
            ((1700.0, 300.0), 0.0),
        ];
        let (rating, deviation, volatility) = compute((1500.0, 200.0, 0.06), &matches);
        close(rating, 1464.06, 0.01);
        close(deviation, 151.52, 0.01);
        close(volatility, 0.05999, 0.00001);
    }

    #[test]
    fn matches() {
        let new = Rating::new(10);
        let won = new.after(&new, Result::Won, 1.0, 10);
        let lost = new.after(&new, Result::Lost, 1.0, 10);
        close(won.rating - START, START - lost.rating, 0.001);
        assert!(won.rating > START + 100.0 && won.deviation < UNKNOWN);
        assert_eq!((won.won, won.lost, won.played()), (1, 0, 1));
        close(new.after(&new, Result::Drawn, 1.0, 10).rating, START, 0.001);
        let half = new.after(&new, Result::Won, 0.5, 10);
        close(half.rating - START, (won.rating - START) / 2.0, 0.001);
        assert!(weight(0) > weight(5) && weight(5) > weight(9) && weight(10) == 0.0);
    }

    #[test]
    fn new_players() {
        assert!(trust(PLACED, 0) < trust(0, 0) && trust(0, 0) < trust(0, PLACED));
        assert_eq!(trust(PLACED, PLACED), 1.0);

        // thirty new players who lose three times each, against as many wins between known players
        let climb = |other: &dyn Fn() -> Rating| {
            let mut player = Rating {
                deviation: 80.0,
                won: PLACED,
                ..Rating::new(0)
            };
            for i in 0..90 {
                let mut loser = other();
                loser.lost += i % 3;
                let part = trust(player.played(), loser.played());
                player = player.after(&loser, Result::Won, part, 0);
            }
            player.rating - START
        };
        let known = || Rating {
            deviation: 80.0,
            won: PLACED,
            ..Rating::new(0)
        };
        let (farmed, earned) = (climb(&|| Rating::new(0)), climb(&known));
        assert!(farmed < earned * 0.6, "{farmed} {earned}");
    }

    #[test]
    fn long_run() {
        let (mut a, mut b) = (Rating::new(0), Rating::new(0));
        for i in 0..300 {
            let result = if i % 4 == 0 {
                Result::Lost
            } else {
                Result::Won
            };
            let next = a.after(&b, result, 1.0, 0);
            b = b.after(&a, result.other_side(), 1.0, 0);
            a = next;
        }
        // three wins out of four are about 190 points
        assert!(
            (120.0..320.0).contains(&(a.rating - b.rating)),
            "{a:?} {b:?}"
        );
        assert!(a.deviation >= SURE);
        assert!(a.rested(365) > 200.0 && a.rested(100_000) <= UNKNOWN);
        // somebody who always wins does not go to infinity
        for _ in 0..5000 {
            a = a.after(&b, Result::Won, 1.0, 0);
        }
        assert!(a.rating.is_finite() && a.rating <= 4000.0);
    }
}
