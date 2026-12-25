//! The room of a match that goes through the server: what each player may send. Nothing of it is read nor kept.

use crate::Time;

/// ES sends several packets of the game in one message
pub const LONGEST_MESSAGE: usize = 8 * 1024;

/// ES sends about 30 messages in a second
const MOST_MESSAGES: u32 = 250;
const WINDOW: Time = 5_000;

/// The sum of a code: who knows the code finds the room, and the server does not learn the code
pub fn is_room(text: &str) -> bool {
    text.len() == 32
        && text
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
}

#[derive(Clone, Copy, Debug, Default)]
pub struct Pace {
    start: Time,
    messages: u32,
}

impl Pace {
    /// False: much more than ES sends
    pub fn count(&mut self, length: usize, now: Time) -> bool {
        if now.saturating_sub(self.start) >= WINDOW {
            *self = Self {
                start: now,
                messages: 0,
            };
        }
        self.messages += 1;
        length <= LONGEST_MESSAGE && self.messages <= MOST_MESSAGES
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rooms() {
        assert!(is_room(&"0a".repeat(16)));
        for wrong in ["", &"0A".repeat(16), &"0a".repeat(17), &"é".repeat(16)] {
            assert!(!is_room(wrong));
        }
    }

    #[test]
    fn pace() {
        let mut pace = Pace::default();
        // 40 messages in a second, for a minute
        assert!((0..2400).all(|i| pace.count(200, 1_000_000 + i * 25)));
        assert!(!pace.count(LONGEST_MESSAGE + 1, 1_100_000));
        // 100 in a second
        assert!(!(0..600).all(|i| pace.count(200, 2_000_000 + i * 10)));
    }
}
