//! Who asks too much. A player in a hurry is only told to wait; an obvious abuse is refused for a whole day. Several players
//! can share one address, so the limits are far above what ES does: about five requests in a minute.

use crate::Time;
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::net::IpAddr;

pub const PENALTY: Time = 24 * 60 * 60 * 1000;

const MINUTE: Time = 60_000;
const HURRY: u32 = 60;
const ABUSE: u32 = 240;
/// Requests that ES never sends
const WRONG: u32 = 20;
/// Beyond, the oldest ones are forgotten: an attack must not fill the memory
const MOST_ADDRESSES: usize = 20_000;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Verdict {
    Welcome,
    TooFast,
    /// Refused until this time. `is_new`: to be written down
    Banned {
        until: Time,
        is_new: bool,
    },
}

#[derive(Default)]
struct Minute {
    start: Time,
    requests: u32,
    wrong: u32,
}

/// `Key` is what the host makes of an address
#[derive(Default)]
pub struct Guard {
    minutes: HashMap<String, Minute>,
    bans: HashMap<String, Time>,
}

/// What the host writes down, so that starting again does not forgive
#[derive(Debug, Deserialize, PartialEq, Eq, Serialize)]
pub struct Ban {
    pub key: String,
    pub until: Time,
}

/// One home has a whole block of IPv6 addresses: they count as one
pub fn network(address: &str) -> String {
    match address.parse() {
        Ok(IpAddr::V6(address)) if address.to_ipv4_mapped().is_none() => {
            let [a, b, c, d, ..] = address.segments();
            format!("{a:x}:{b:x}:{c:x}:{d:x}::/64")
        }
        _ => address.to_owned(),
    }
}

impl Guard {
    pub fn restore(&mut self, bans: impl IntoIterator<Item = Ban>, now: Time) {
        let bans = bans.into_iter().filter(|ban| ban.until > now);
        self.bans.extend(bans.map(|ban| (ban.key, ban.until)));
    }

    /// Counts a request, before it is read
    pub fn enter(&mut self, key: &str, now: Time) -> Verdict {
        if let Some(verdict) = self.banned(key, now) {
            return verdict;
        }
        let minute = self.minute(key, now);
        minute.requests += 1;
        if minute.requests <= HURRY {
            Verdict::Welcome
        } else if minute.requests <= ABUSE {
            Verdict::TooFast
        } else {
            self.ban(key, now)
        }
    }

    /// Counts a request that ES would not send
    pub fn wrong(&mut self, key: &str, now: Time) -> Verdict {
        if let Some(verdict) = self.banned(key, now) {
            return verdict;
        }
        let minute = self.minute(key, now);
        minute.wrong += 1;
        if minute.wrong > WRONG {
            self.ban(key, now)
        } else {
            Verdict::Welcome
        }
    }

    fn banned(&mut self, key: &str, now: Time) -> Option<Verdict> {
        let until = *self.bans.get(key)?;
        if until <= now {
            self.bans.remove(key);
            return None;
        }
        Some(Verdict::Banned {
            until,
            is_new: false,
        })
    }

    fn ban(&mut self, key: &str, now: Time) -> Verdict {
        let until = now + PENALTY;
        self.minutes.remove(key);
        self.bans.insert(key.to_owned(), until);
        Verdict::Banned {
            until,
            is_new: true,
        }
    }

    fn minute(&mut self, key: &str, now: Time) -> &mut Minute {
        let is_over = |minute: &Minute| now.saturating_sub(minute.start) >= MINUTE;
        if self.minutes.len() >= MOST_ADDRESSES {
            self.minutes.retain(|_, minute| !is_over(minute));
        }
        if self.minutes.len() >= MOST_ADDRESSES {
            self.minutes.clear();
        }
        let minute = self.minutes.entry(key.to_owned()).or_default();
        if is_over(minute) || minute.requests + minute.wrong == 0 {
            *minute = Minute {
                start: now,
                ..Minute::default()
            };
        }
        minute
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn es_is_never_refused() {
        let mut guard = Guard::default();
        // ten players behind one address, during an hour
        for second in 0..3600 {
            if second % 2 == 0 {
                assert_eq!(guard.enter("a", second * 1000), Verdict::Welcome);
            }
        }
    }

    #[test]
    fn hurry_then_abuse() {
        let mut guard = Guard::default();
        let mut verdicts = (0..=ABUSE).map(|_| guard.enter("a", 5));
        assert!(verdicts
            .by_ref()
            .take(HURRY as usize)
            .all(|verdict| verdict == Verdict::Welcome));
        let fast = (ABUSE - HURRY) as usize;
        assert!(verdicts
            .by_ref()
            .take(fast)
            .all(|verdict| verdict == Verdict::TooFast));
        let until = 5 + PENALTY;
        let banned = |is_new| Verdict::Banned { until, is_new };
        assert_eq!(verdicts.next(), Some(banned(true)));

        assert_eq!(guard.enter("a", until - 1), banned(false));
        assert_eq!(guard.enter("b", 5), Verdict::Welcome);
        assert_eq!(guard.enter("a", until), Verdict::Welcome);
    }

    #[test]
    fn a_hurry_is_forgiven_after_a_minute() {
        let mut guard = Guard::default();
        for _ in 0..=HURRY {
            guard.enter("a", 0);
        }
        assert_eq!(guard.enter("a", MINUTE - 1), Verdict::TooFast);
        assert_eq!(guard.enter("a", MINUTE), Verdict::Welcome);
    }

    #[test]
    fn wrong_requests() {
        let mut guard = Guard::default();
        for _ in 0..WRONG {
            assert_eq!(guard.wrong("a", 0), Verdict::Welcome);
        }
        assert!(matches!(
            guard.wrong("a", 0),
            Verdict::Banned { is_new: true, .. }
        ));
    }

    #[test]
    fn starting_again_does_not_forgive() {
        let ban = |key: &str, until| Ban {
            key: key.into(),
            until,
        };
        let mut guard = Guard::default();
        guard.restore([ban("a", 100), ban("b", 10)], 50);
        assert!(matches!(
            guard.enter("a", 60),
            Verdict::Banned { until: 100, .. }
        ));
        assert_eq!(guard.enter("b", 60), Verdict::Welcome);
    }

    #[test]
    fn an_attack_does_not_fill_the_memory() {
        let mut guard = Guard::default();
        for id in 0..=MOST_ADDRESSES {
            guard.enter(&id.to_string(), 0);
        }
        assert!(guard.minutes.len() <= MOST_ADDRESSES);
    }

    #[test]
    fn networks() {
        for (address, name) in [
            ("203.0.113.7", "203.0.113.7"),
            ("2001:db8:1:2:3:4:5:6", "2001:db8:1:2::/64"),
            ("2001:db8:1:2::9", "2001:db8:1:2::/64"),
            ("::ffff:203.0.113.7", "::ffff:203.0.113.7"),
            ("", ""),
        ] {
            assert_eq!(network(address), name);
        }
    }
}
