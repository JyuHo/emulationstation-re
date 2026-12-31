//! The play sessions that wait to be sent to `RomM`. A line of the file is `<game> <start> <end>`, in seconds since 1970.

use crate::romm::utc;
use std::fmt::Write;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Session {
    /// The number of the game on the server
    pub game: i32,
    pub start: i64,
    pub end: i64,
}

/// The number at the start of a text, after spaces, and what follows it
fn number(text: &[u8]) -> Option<(i64, &[u8])> {
    let is_space = |byte: &u8| b" \t\n\x0b\x0c\r".contains(byte);
    let start = text.iter().position(|byte| !is_space(byte))?;
    let text = &text[start..];
    let sign = usize::from(matches!(text.first(), Some(b'+' | b'-')));
    let digits = text[sign..].iter().take_while(|byte| byte.is_ascii_digit());
    let (number, rest) = text.split_at(sign + digits.count());
    let number = std::str::from_utf8(number).ok()?.parse().ok()?;
    Some((number, rest))
}

fn session(line: &[u8]) -> Option<Session> {
    let (game, rest) = number(line)?;
    let (start, rest) = number(rest)?;
    let (end, _) = number(rest)?;
    let game = i32::try_from(game).ok()?;
    (game > 0 && end > start).then_some(Session { game, start, end })
}

/// The sessions of the file. Wrong lines are left out.
pub fn read(text: &[u8]) -> impl Iterator<Item = Session> + '_ {
    text.split(|byte| *byte == b'\n').filter_map(session)
}

pub fn write(sessions: &[Session]) -> String {
    let mut text = String::new();
    for Session { game, start, end } in sessions {
        // writing to a text never fails
        let _ = writeln!(text, "{game} {start} {end}");
    }
    text
}

/// The request that sends them
pub fn request(sessions: &[Session]) -> String {
    let session = |session: &Session| {
        format!(
            r#"{{"rom_id":{},"start_time":"{}","end_time":"{}","duration_ms":{}}}"#,
            session.game,
            utc(session.start),
            utc(session.end),
            session
                .end
                .saturating_sub(session.start)
                .saturating_mul(1000),
        )
    };
    let sessions: Vec<_> = sessions.iter().map(session).collect();
    format!(r#"{{"sessions":[{}]}}"#, sessions.join(","))
}

/// The sessions that were not handled, in their order. A handled session matches a whole line (game and
/// both times), so a later session of the same game is kept.
pub fn remaining(sessions: &[Session], handled: &[Session]) -> Vec<Session> {
    sessions
        .iter()
        .copied()
        .filter(|session| !handled.contains(session))
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sessions_of_the_file() {
        let text = b"12 1000 1060\n\nx\n0 1 2\n7 5 5\n 3\t-5 9 more\n99999999999 1 2\n4 1";
        let session = |game, start, end| Session { game, start, end };
        let sessions: Vec<_> = read(text).collect();
        assert_eq!(sessions, [session(12, 1000, 1060), session(3, -5, 9)]);
        assert_eq!(write(&sessions), "12 1000 1060\n3 -5 9\n");
    }

    #[test]
    fn request_for_the_server() {
        let sessions = [Session {
            game: 5,
            start: 1_782_900_000,
            end: 1_782_900_061,
        }];
        assert_eq!(
            request(&sessions),
            r#"{"sessions":[{"rom_id":5,"start_time":"2026-07-01T10:00:00Z","end_time":"2026-07-01T10:01:01Z","duration_ms":61000}]}"#
        );
        assert_eq!(request(&[]), r#"{"sessions":[]}"#);
    }

    #[test]
    fn handled_sessions_are_removed() {
        let a = Session {
            game: 1,
            start: 10,
            end: 20,
        };
        let b = Session {
            game: 1,
            start: 20,
            end: 30,
        };
        let c = Session {
            game: 2,
            start: 10,
            end: 20,
        };
        assert_eq!(remaining(&[a, b, c], &[a]), [b, c]);
        assert_eq!(remaining(&[a, b], &[]), [a, b]);
        assert!(remaining(&[], &[a]).is_empty());
    }
}
