//! The play sessions that wait to be sent to `RomM`. A line of the file is `<game> <start> <end>`, in seconds since 1970.

use crate::files::read_text;
use crate::json::Json;
use crate::json_view::View;
use crate::os::OsStrExt;
use crate::replace::{replace, Kind};
use crate::romm::utc;
use std::ffi::OsStr;
use std::fmt::Write;
use std::fs;
use std::path::Path;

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

/// The most sessions that one request sends.
pub const MAX_BATCH: usize = 100;

/// Whether a session can be queued.
pub fn valid(session: &Session) -> bool {
    session.game > 0 && session.end > session.start
}

fn queue_path(path: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(path))
}

/// The sessions of the queue file. An empty list if it cannot be read.
pub fn read_queue_file(path: &[u8]) -> Vec<Session> {
    read(&read_text(queue_path(path))).collect()
}

/// Writes the queue file, or removes it when there is nothing to send.
pub fn write_queue_file(path: &[u8], sessions: &[Session]) {
    let path = queue_path(path);
    if sessions.is_empty() {
        let _ = fs::remove_file(path);
        return;
    }
    if let Some(parent) = path.parent() {
        let _ = fs::create_dir_all(parent);
    }
    let _ = replace(path, write(sessions).as_bytes(), Kind::Usual);
}

/// Appends a valid session to the queue file.
pub fn append_queue_file(path: &[u8], session: Session) {
    if !valid(&session) {
        return;
    }
    let mut sessions = read_queue_file(path);
    sessions.push(session);
    write_queue_file(path, &sessions);
}

/// Removes the sessions that were handled, keeping the ones queued meanwhile.
pub fn remove_handled_from_file(path: &[u8], handled: &[Session]) {
    let current = read_queue_file(path);
    let kept = remaining(&current, handled);
    write_queue_file(path, &kept);
}

/// The number of sessions in the queue file.
pub fn pending_in_file(path: &[u8]) -> usize {
    read_queue_file(path).len()
}

/// The end of the batch that starts at `first`: `MAX_BATCH` sessions at most.
pub fn batch_end(total: usize, first: usize) -> usize {
    total.min(first.saturating_add(MAX_BATCH))
}

/// What the status of a request means: 1 no permission, 2 done, 3 retry later.
pub fn response_status(status: i32) -> u8 {
    if status == 403 {
        1
    } else if (200..=299).contains(&status) {
        2
    } else {
        3
    }
}

/// The created and skipped counts of an answer of the server, or None if it is not an object.
pub fn response_counts(body: &[u8]) -> Option<(i64, i64)> {
    let json = Json::parse(body).ok()?;
    let root = View::root(&json);
    if !root.is_object() {
        return None;
    }
    let count = |name: &str| root.get(name).whole().unwrap_or(0);
    Some((count("created_count"), count("skipped_count")))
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

    #[test]
    fn queue_file_and_batches() {
        let folder = std::env::temp_dir().join(format!("es-sessions-{}", std::process::id()));
        let path = folder.join("queue.txt");
        let path_bytes = path.to_string_lossy().as_bytes().to_vec();
        let _ = fs::remove_dir_all(&folder);
        assert_eq!(pending_in_file(&path_bytes), 0);
        let a = Session {
            game: 1,
            start: 10,
            end: 20,
        };
        let b = Session {
            game: 2,
            start: 30,
            end: 45,
        };
        append_queue_file(&path_bytes, a);
        append_queue_file(&path_bytes, b);
        append_queue_file(
            &path_bytes,
            Session {
                game: 0,
                start: 1,
                end: 2,
            },
        );
        append_queue_file(
            &path_bytes,
            Session {
                game: 3,
                start: 5,
                end: 5,
            },
        );
        assert_eq!(pending_in_file(&path_bytes), 2);
        assert_eq!(read_queue_file(&path_bytes), [a, b]);
        remove_handled_from_file(&path_bytes, &[a]);
        assert_eq!(read_queue_file(&path_bytes), [b]);
        remove_handled_from_file(&path_bytes, &[b]);
        assert!(!path.exists());
        assert_eq!(pending_in_file(&path_bytes), 0);

        assert_eq!(batch_end(250, 0), 100);
        assert_eq!(batch_end(250, 100), 200);
        assert_eq!(batch_end(250, 200), 250);
        assert_eq!(batch_end(0, 0), 0);
        assert_eq!(response_status(403), 1);
        assert_eq!(response_status(200), 2);
        assert_eq!(response_status(500), 3);
        assert_eq!(
            response_counts(br#"{"created_count":3,"skipped_count":1}"#),
            Some((3, 1))
        );
        assert_eq!(response_counts(br#"{"created_count":"x"}"#), Some((0, 0)));
        assert_eq!(response_counts(b"[]"), None);
        assert_eq!(response_counts(b"not json"), None);
        fs::remove_dir_all(&folder).unwrap();
    }
}
