//! The play sessions that wait to be sent to `RomM`. A line of the file is `<game> <start> <end>`, in seconds since 1970.

use crate::files::read_text;
use crate::json::Json;
use crate::json_view::View;
use crate::os::OsStrExt;
use crate::replace::{replace, Kind};
use crate::romm::utc;
use crate::romm_account::Config;
use crate::romm_catalog_state::get_rom_id;
use crate::romm_server::{Host, Level};
use std::ffi::OsStr;
use std::fmt::Write;
use std::fs;
use std::path::Path;
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::{LazyLock, Mutex, MutexGuard, PoisonError};
use std::thread::JoinHandle;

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

/// The sessions that are kept in a file until the server has them: nothing is lost when it cannot be reached. Only the
/// games of `RomM` have some.
#[derive(Default)]
struct Sender {
    /// To use the file
    file: Mutex<()>,
    thread: Mutex<Option<JoinHandle<()>>>,
    is_sending: AtomicBool,
    is_refused: AtomicBool,
    is_stopped: AtomicBool,
}

static SENDER: LazyLock<Sender> = LazyLock::new(Sender::default);

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

fn queue_file(host: &dyn Host) -> Vec<u8> {
    [&host.folder()[..], b"/play-sessions.txt"].concat()
}

/// The settings, if the sessions are sent.
fn config(host: &dyn Host) -> Option<Config> {
    let config = Config::load(host);
    (config.sync_play_sessions && config.is_usable()).then_some(config)
}

/// Keeps a session of a game, then sends what is kept.
pub fn record(host: &'static dyn Host, game_path: &[u8], start: i64, end: i64) {
    if config(host).is_none() {
        return;
    }
    let session = Session {
        game: get_rom_id(game_path),
        start,
        end,
    };
    if !valid(&session) {
        return; // not a game of RomM
    }
    {
        let _file = lock(&SENDER.file);
        append_queue_file(&queue_file(host), session);
    }
    let line = format!(
        "RomM: play session queued, rom {}, {}s",
        session.game,
        end.saturating_sub(start)
    );
    host.log(Level::Info, line.as_bytes());
    flush_in_background(host);
}

/// Sends what is kept, and waits for the server.
pub fn flush(host: &dyn Host) {
    let Some(config) = config(host) else {
        return;
    };
    let queue = {
        let _file = lock(&SENDER.file);
        read_queue_file(&queue_file(host))
    };
    let client = config.client(host);
    let mut handled = Vec::new(); // the server has them, or will never take them
    for batch in queue.chunks(MAX_BATCH) {
        let content = request(batch);
        let reply = client.post(
            b"/api/play-sessions",
            content.as_bytes(),
            false,
            Some(&SENDER.is_stopped),
        );
        if reply.status == 403 {
            // paired before ES asked for this right
            SENDER.is_refused.store(true, SeqCst);
            let line = b"RomM: this device is not allowed to send play sessions, pair it again";
            host.log(Level::Warning, line);
        }
        if !reply.is_ok() {
            break; // later
        }
        SENDER.is_refused.store(false, SeqCst);
        handled.extend_from_slice(batch);
        if let Some((created, skipped)) = response_counts(&reply.body) {
            let line = format!("RomM: play sessions sent, {created} created, {skipped} skipped");
            host.log(Level::Info, line.as_bytes());
        }
    }
    if !handled.is_empty() {
        // some can have been added meanwhile
        let _file = lock(&SENDER.file);
        remove_handled_from_file(&queue_file(host), &handled);
    }
}

pub fn flush_in_background(host: &'static dyn Host) {
    let mut thread = lock(&SENDER.thread);
    if SENDER.is_sending.load(SeqCst) {
        return; // the next one sends what is kept now
    }
    if let Some(ended) = thread.take() {
        let _ = ended.join();
    }
    SENDER.is_sending.store(true, SeqCst);
    *thread = Some(std::thread::spawn(move || {
        flush(host);
        SENDER.is_sending.store(false, SeqCst);
    }));
}

/// Waits for what is being sent, and stops it.
pub fn stop() {
    SENDER.is_stopped.store(true, SeqCst);
    let thread = lock(&SENDER.thread).take();
    if let Some(thread) = thread {
        let _ = thread.join();
    }
    SENDER.is_stopped.store(false, SeqCst); // ES can send some more after a reload
}

pub fn pending(host: &dyn Host) -> usize {
    let _file = lock(&SENDER.file);
    pending_in_file(&queue_file(host))
}

/// The device must be paired again to send its sessions.
pub fn is_refused() -> bool {
    SENDER.is_refused.load(SeqCst)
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

    #[test]
    fn sessions_are_sent() {
        use crate::romm_account::save_credentials;
        use crate::romm_config::Credentials;
        use crate::romm_server::fake::FakeHost;

        let host: &'static FakeHost = Box::leak(Box::new(FakeHost::new(
            "romm-sessions",
            &[
                ("romm.enabled", "1"),
                ("romm.url", "http://romm"),
                ("romm.playsessions", "1"),
            ],
        )));
        let credentials = Credentials {
            server: b"http://romm".to_vec(),
            token: b"secret".to_vec(),
            ..Credentials::default()
        };
        assert!(save_credentials(host, &credentials));
        let queue = |count: i64| {
            for start in 0..count {
                let session = Session {
                    game: 7,
                    start,
                    end: start + 1,
                };
                append_queue_file(&queue_file(host), session);
            }
        };

        record(host, b"/not/a/game", 10, 20);
        assert_eq!(pending(host), 0);

        // the first request has a hundred of them, and the second is for later
        queue(130);
        host.answer(200, r#"{"created_count":99,"skipped_count":1}"#);
        host.answer(500, "");
        flush(host);
        assert_eq!(pending(host), 30);
        assert!(!is_refused());
        let lines = FakeHost::taken(&host.lines);
        assert_eq!(
            lines[0],
            "Info RomM: play sessions sent, 99 created, 1 skipped"
        );

        host.answer(403, "");
        flush(host);
        assert!(is_refused());
        assert_eq!(pending(host), 30);

        host.answer(200, "{}");
        flush_in_background(host);
        while pending(host) > 0 {
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        stop();
        assert!(!is_refused());
        let _ = fs::remove_dir_all(&host.folder);
    }
}
