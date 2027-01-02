//! The requests to a `RomM` server, and what `RomM` needs from the rest of ES.

use crate::change::Changer;
use crate::disk::to_path;
use crate::http::IN_PROGRESS;
use crate::romm;
use crate::romm_client::{address, error, Look, Watch};
use crate::romm_media_cache::Disk;
use crate::romm_save_files::Game;
use crate::text::starts_with;
use std::fs;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::LazyLock;
use std::time::{Duration, Instant};

/// For a whole request
const LONGEST_REQUEST: i32 = 120;
/// For a file, without a new byte
const LONGEST_SILENCE: i32 = 60;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error,
    Warning,
    Info,
    Debug,
}

/// A request, as the web code sends it.
pub struct Request<'a> {
    pub address: &'a [u8],
    /// Where to write the answer, or nothing to keep it in memory
    pub file: &'a [u8],
    pub headers: Vec<Vec<u8>>,
    /// Sent with POST, unless it is empty
    pub content: &'a [u8],
    pub is_verified: bool,
    pub is_compressed: bool,
    pub is_quiet: bool,
}

/// A request that was sent. It is stopped when it is dropped.
pub trait Sent {
    /// Moves the request. `http::IN_PROGRESS` until it ends.
    fn status(&self) -> i32;
    fn percent(&self) -> i32;
    fn position(&self) -> i64;
    fn content(&self) -> Vec<u8>;
    fn error(&self) -> Vec<u8>;
}

/// The rest of ES.
pub trait Host: Sync {
    fn log(&self, level: Level, text: &[u8]);
    fn setting(&self, name: &[u8]) -> Vec<u8>;
    fn is_on(&self, name: &[u8]) -> bool;
    /// Where the files of `RomM` are, in the configuration of ES
    fn folder(&self) -> Vec<u8>;
    fn device_name(&self) -> Vec<u8>;
    /// The version of ES
    fn version(&self) -> Vec<u8>;
    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a>;
    /// A text of ES, in the language of the player
    fn translate(&self, text: &str) -> Vec<u8>;
    /// Shows a text above the pages.
    fn notify(&self, text: &[u8]);
    /// Starts the synchronization of the saves, in another thread.
    fn sync_saves(&self);
    /// This thread leaves the device to the other ones.
    fn lower_priority(&self);
    /// Where the library of each server is
    fn cache_folder(&self) -> Vec<u8>;
    /// Where the emulators find their BIOS files
    fn bios_folder(&self) -> Vec<u8>;
    /// Whether ES can install the packages of the games, as on Batocera
    fn has_packages(&self) -> bool;
    /// The disk of a folder, if it is known
    fn space(&self, folder: &[u8]) -> Option<Disk>;
    /// As `2026-12-31 10:00:05`
    fn local_time(&self) -> Vec<u8>;
    /// Where the emulators put their saves
    fn saves_folder(&self) -> Vec<u8>;
    /// Gives the games of this device that are on the server too.
    fn games_with_saves(&self, give: &mut dyn FnMut(Game));
    /// Looks again for the saved states, that changed.
    fn refresh_states(&self);

    /// Where the collections of ES are
    fn collections_folder(&self) -> Vec<u8>;
    /// The names of the ones that are shown, separated by commas
    fn shown_collections(&self) -> Vec<u8>;
    fn show_collections(&self, names: &[u8]);
    /// How a collection writes a game
    fn game_line(&self, path: &[u8]) -> Vec<u8>;
    /// A media of a game was downloaded: the lists show it. `image`: the media that the player chose for them.
    fn show_media(&self, game: &[u8], media: usize, file: &[u8], image: Option<usize>);

    /// Puts the packages and the add-ons of the PS3 games in the emulator, on Batocera.
    fn ps3_installer(&self) -> &str {
        "/usr/bin/batocera-romm-ps3-install"
    }

    /// To change the files that the rest of ES can look for.
    fn disk(&self) -> Changer<'_> {
        Changer { cache: None }
    }

    /// In milliseconds
    fn now(&self) -> i64 {
        static START: LazyLock<Instant> = LazyLock::new(Instant::now);
        i64::try_from(START.elapsed().as_millis()).unwrap_or(i64::MAX)
    }

    fn sleep(&self, milliseconds: u64) {
        std::thread::sleep(Duration::from_millis(milliseconds));
    }
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Reply {
    /// The one of the server, 3 or 4 when the request failed before it, or -1 when it was stopped
    pub status: i32,
    /// The answer, or what is wrong
    pub body: Vec<u8>,
    pub is_cancelled: bool,
}

impl Reply {
    fn stopped(body: &[u8]) -> Self {
        Reply {
            status: -1,
            body: body.to_vec(),
            is_cancelled: false,
        }
    }

    pub fn is_ok(&self) -> bool {
        (200..=299).contains(&self.status)
    }

    /// This device must be paired again.
    pub fn is_unauthorized(&self) -> bool {
        matches!(self.status, 401 | 403)
    }

    /// What is wrong, to show it to the player.
    pub fn detail(&self) -> Vec<u8> {
        if self.is_cancelled {
            b"cancelled".to_vec()
        } else {
            error(self.status, &self.body)
        }
    }
}

/// What to ask to the server.
#[derive(Clone, Copy, Default)]
pub struct Query<'a> {
    pub path: &'a [u8],
    /// Sent with POST, with its type
    pub content: Option<(&'a [u8], &'a [u8])>,
    /// Where to write the answer. A game can be long: only a transfer that does not move is stopped
    pub file: &'a [u8],
    /// In seconds, or 0 for the usual one
    pub timeout: i32,
    /// An error is an expected answer
    pub is_quiet: bool,
}

pub type Cancel<'a> = Option<&'a AtomicBool>;

/// Told of the percentage and of the bytes, each time they move.
pub type Follow<'a> = Option<&'a mut dyn FnMut(i32, i64)>;

fn is_set(cancel: Cancel) -> bool {
    cancel.is_some_and(|cancel| cancel.load(Ordering::SeqCst))
}

pub struct Client<'a> {
    pub host: &'a dyn Host,
    /// As `romm::server` writes it
    pub server: Vec<u8>,
    pub token: Vec<u8>,
    pub allow_self_signed: bool,
}

impl<'a> Client<'a> {
    pub fn new(host: &'a dyn Host, url: &[u8], token: &[u8], allow_self_signed: bool) -> Self {
        Client {
            host,
            server: romm::server(url),
            token: token.to_vec(),
            allow_self_signed,
        }
    }

    pub fn get(&self, path: &[u8], cancel: Cancel) -> Reply {
        let query = Query {
            path,
            ..Query::default()
        };
        self.ask(&query, cancel, None)
    }

    pub fn post(&self, path: &[u8], json: &[u8], is_quiet: bool, cancel: Cancel) -> Reply {
        let query = Query {
            path,
            content: Some((json, b"application/json")),
            is_quiet,
            ..Query::default()
        };
        self.ask(&query, cancel, None)
    }

    /// Sends a request and waits for its end. A file that is stopped leaves nothing behind.
    pub fn ask(&self, query: &Query, cancel: Cancel, follow: Follow) -> Reply {
        let start = self.host.now();
        let reply = self.send(query, cancel, follow);
        if reply.is_ok() && !query.file.is_empty() {
            self.tell_speed(query.file, self.host.now() - start);
        }
        reply
    }

    fn send(&self, query: &Query, cancel: Cancel, mut follow: Follow) -> Reply {
        let is_file = !query.file.is_empty();
        let url = address(&self.server, query.path);
        let mut headers = vec![b"Accept: application/json".to_vec()];
        if !self.token.is_empty() {
            headers.push([b"Authorization: Bearer ", &self.token[..]].concat());
        }
        let mut content = &b""[..];
        if let Some((sent, kind)) = query.content {
            headers.push([b"Content-Type: ", kind].concat());
            // without data it would not be a POST, and an empty object is still JSON
            content = if sent.is_empty() { b"{}" } else { sent };
        }
        let sent = self.host.send(&Request {
            address: &url,
            file: query.file,
            headers,
            content,
            is_verified: starts_with(&self.server.to_ascii_lowercase(), b"https://")
                && !self.allow_self_signed,
            is_compressed: !is_file, // never for a game
            is_quiet: query.is_quiet,
        });

        let limit = match query.timeout {
            _ if is_file => LONGEST_SILENCE,
            timeout if timeout > 0 => timeout,
            _ => LONGEST_REQUEST,
        };
        let mut watch = Watch::new(self.host.now(), limit, is_file);
        while sent.status() == IN_PROGRESS {
            if is_set(cancel) {
                return Reply {
                    is_cancelled: true,
                    ..Reply::stopped(b"cancelled")
                };
            }
            let has_position = is_file || follow.is_some();
            let position = if has_position { sent.position() } else { -1 };
            match watch.look(self.host.now(), position) {
                Look::TooLong => {
                    let line = [b"RomM: request timed out ", &url[..]].concat();
                    self.host.log(Level::Warning, &line);
                    return Reply::stopped(b"timeout");
                }
                // The data only moves when the status is asked, and over HTTPS only a part of what is waiting:
                // asks again at once while the transfer moves
                Look::Moved => {
                    if let Some(follow) = &mut follow {
                        follow(sent.percent(), position.max(0));
                    }
                }
                Look::Still => self.host.sleep(2),
            }
        }

        let mut reply = Reply {
            status: sent.status(),
            ..Reply::default()
        };
        if !reply.is_ok() {
            reply.body = sent.error();
            let level = if query.is_quiet {
                Level::Debug
            } else {
                Level::Warning
            };
            let shown = &reply.body[..reply.body.len().min(300)];
            let status = format!(" -> {} ", reply.status);
            let line = [b"RomM: ", &url[..], status.as_bytes(), shown].concat();
            self.host.log(level, &line);
        } else if !is_file {
            reply.body = sent.content();
        }
        reply
    }

    /// For the games, not for the medias: to compare with other tools.
    fn tell_speed(&self, file: &[u8], milliseconds: i64) {
        let size = fs::metadata(to_path(file)).map_or(0, |file| file.len());
        if size < 1024 * 1024 {
            return;
        }
        let megabytes = size as f64 / 1e6;
        let seconds = milliseconds as f64 / 1000.0;
        let speed = if milliseconds > 0 {
            megabytes / seconds
        } else {
            0.0
        };
        let speed = format!(": {megabytes:.1} MB in {seconds:.1} s ({speed:.1} MB/s)");
        let name = crate::path::file_name(file);
        let line = [b"RomM: downloaded ", name, speed.as_bytes()].concat();
        self.host.log(Level::Info, &line);
    }
}

/// A server that gives answers known in advance.
#[cfg(test)]
pub(crate) mod fake {
    use super::*;
    use crate::os::OsStrExt;
    use crate::romm_account::save_credentials;
    use crate::romm_config::Credentials;
    use std::collections::{HashMap, VecDeque};
    use std::path::PathBuf;
    use std::sync::atomic::AtomicI64;
    use std::sync::Mutex;

    #[derive(Clone, Default)]
    pub struct Answer {
        pub status: i32,
        pub body: Vec<u8>,
        /// The bytes that are there at each look, before the end
        pub positions: Vec<i64>,
    }

    #[derive(Default)]
    pub struct FakeHost {
        pub answers: Mutex<VecDeque<Answer>>,
        pub requests: Mutex<Vec<String>>,
        pub lines: Mutex<Vec<String>>,
        pub settings: HashMap<&'static str, &'static str>,
        pub folder: PathBuf,
        pub clock: AtomicI64,
        pub notices: Mutex<Vec<String>>,
        /// Batocera has one
        pub installer: Option<String>,
        /// The ones with saves
        pub games: Vec<Game>,
        /// The collections that ES shows
        pub shown: Mutex<Vec<u8>>,
    }

    struct FakeSent(Answer, Mutex<usize>);

    impl Sent for FakeSent {
        fn status(&self) -> i32 {
            let mut looks = self.1.lock().unwrap();
            *looks += 1;
            if *looks > self.0.positions.len() {
                self.0.status
            } else {
                IN_PROGRESS
            }
        }
        fn percent(&self) -> i32 {
            50
        }
        fn position(&self) -> i64 {
            self.0.positions[*self.1.lock().unwrap() - 1]
        }
        fn content(&self) -> Vec<u8> {
            self.0.body.clone()
        }
        fn error(&self) -> Vec<u8> {
            self.0.body.clone()
        }
    }

    impl FakeHost {
        pub fn new(name: &str, settings: &[(&'static str, &'static str)]) -> Self {
            let folder = std::env::temp_dir().join(format!("es-{name}-{}", std::process::id()));
            // with "/" on Windows too, as the folders of ES
            let folder = PathBuf::from(folder.to_str().unwrap().replace('\\', "/"));
            let _ = fs::remove_dir_all(&folder);
            FakeHost {
                settings: settings.iter().copied().collect(),
                folder,
                ..FakeHost::default()
            }
        }

        /// Paired with `http://romm`
        pub fn paired(name: &str, settings: &[(&'static str, &'static str)]) -> Self {
            let server = [("romm.enabled", "1"), ("romm.url", "http://romm/")];
            let host = Self::new(name, &[&server[..], settings].concat());
            let credentials = Credentials {
                server: b"http://romm".to_vec(),
                token: b"secret".to_vec(),
                ..Credentials::default()
            };
            assert!(save_credentials(&host, &credentials));
            host
        }

        pub fn text_folder(&self) -> String {
            self.folder.to_str().unwrap().into()
        }

        pub fn path(&self, name: &str) -> Vec<u8> {
            [&self.folder()[..], b"/", name.as_bytes()].concat()
        }

        pub fn write(&self, name: &str, text: &str) {
            let path = self.folder.join(name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(path, text).unwrap();
        }

        /// The files of a folder and of the ones in it, with what they have
        pub fn files(&self, folder: &str) -> Vec<String> {
            let mut files = Vec::new();
            for entry in fs::read_dir(self.folder.join(folder)).into_iter().flatten() {
                let name = entry.unwrap().file_name().into_string().unwrap();
                let name = format!("{folder}/{name}");
                let path = self.folder.join(&name);
                if path.is_dir() {
                    files.extend(self.files(&name));
                } else {
                    files.push(format!("{name}: {}", fs::read_to_string(path).unwrap()));
                }
            }
            files.sort();
            files
        }

        /// The paths that were asked to the server
        pub fn asked(&self) -> Vec<String> {
            let path = |line: &String| line.split(' ').next().unwrap().replace("http://romm", "");
            Self::taken(&self.requests).iter().map(path).collect()
        }

        pub fn answer(&self, status: i32, body: &str) {
            self.answers.lock().unwrap().push_back(Answer {
                status,
                body: body.into(),
                positions: Vec::new(),
            });
        }

        pub fn taken(list: &Mutex<Vec<String>>) -> Vec<String> {
            std::mem::take(&mut list.lock().unwrap())
        }
    }

    impl Host for FakeHost {
        fn log(&self, level: Level, text: &[u8]) {
            let line = format!("{level:?} {}", String::from_utf8_lossy(text));
            self.lines.lock().unwrap().push(line);
        }
        fn setting(&self, name: &[u8]) -> Vec<u8> {
            let name = std::str::from_utf8(name).unwrap();
            self.settings.get(name).copied().unwrap_or_default().into()
        }
        fn is_on(&self, name: &[u8]) -> bool {
            self.setting(name) == b"1"
        }
        fn folder(&self) -> Vec<u8> {
            self.folder.as_os_str().as_bytes().to_vec()
        }
        fn device_name(&self) -> Vec<u8> {
            b"a PC".to_vec()
        }
        fn version(&self) -> Vec<u8> {
            b"4.0.0".to_vec()
        }
        fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a> {
            let text = |text: &[u8]| String::from_utf8_lossy(text).into_owned();
            let headers: Vec<_> = request.headers.iter().map(|header| text(header)).collect();
            let mut line = format!("{} {}", text(request.address), headers[1..].join(", "));
            for (is, name) in [
                (request.is_verified, " verified"),
                (request.is_compressed, " compressed"),
                (request.is_quiet, " quiet"),
            ] {
                if is {
                    line += name;
                }
            }
            line += &format!(" {}", text(request.content));
            self.requests.lock().unwrap().push(line.trim_end().into());
            let answer = self.answers.lock().unwrap().pop_front().unwrap();
            if !request.file.is_empty() && answer.status == 200 {
                let _ = fs::write(to_path(request.file), &answer.body);
            }
            Box::new(FakeSent(answer, Mutex::new(0)))
        }
        fn translate(&self, text: &str) -> Vec<u8> {
            text.to_lowercase().into()
        }
        fn notify(&self, text: &[u8]) {
            let text = String::from_utf8_lossy(text).into_owned();
            self.notices.lock().unwrap().push(text);
        }
        fn sync_saves(&self) {
            self.notify(b"saves");
        }
        fn lower_priority(&self) {}
        fn cache_folder(&self) -> Vec<u8> {
            [&self.folder()[..], b"/cache"].concat()
        }
        fn bios_folder(&self) -> Vec<u8> {
            [&self.folder()[..], b"/bios"].concat()
        }
        fn has_packages(&self) -> bool {
            self.installer.is_some()
        }
        fn ps3_installer(&self) -> &str {
            self.installer.as_deref().unwrap_or_default()
        }
        fn space(&self, _: &[u8]) -> Option<Disk> {
            None
        }
        fn local_time(&self) -> Vec<u8> {
            b"2026-12-31 10:00:05".to_vec()
        }
        fn saves_folder(&self) -> Vec<u8> {
            self.path("saves")
        }
        fn games_with_saves(&self, give: &mut dyn FnMut(Game)) {
            self.games.iter().cloned().for_each(give);
        }
        fn refresh_states(&self) {
            self.notify(b"states");
        }
        fn collections_folder(&self) -> Vec<u8> {
            self.path("collections")
        }
        fn shown_collections(&self) -> Vec<u8> {
            self.shown.lock().unwrap().clone()
        }
        fn show_collections(&self, names: &[u8]) {
            *self.shown.lock().unwrap() = names.to_vec();
            self.notify(b"collections");
        }
        fn game_line(&self, path: &[u8]) -> Vec<u8> {
            [b"game:", path].concat()
        }
        fn show_media(&self, game: &[u8], media: usize, file: &[u8], image: Option<usize>) {
            let text = |text| String::from_utf8_lossy(text).into_owned();
            let file = text(file).replace(&self.text_folder(), "");
            self.notify(format!("{} {media} {file} {image:?}", text(game)).as_bytes());
        }
        fn now(&self) -> i64 {
            self.clock.load(Ordering::SeqCst)
        }
        fn sleep(&self, _: u64) {
            self.clock.fetch_add(1000, Ordering::SeqCst); // the tests do not wait
        }
    }
}

#[cfg(test)]
mod tests {
    use super::fake::{Answer, FakeHost};
    use super::*;

    #[test]
    fn requests() {
        let host = FakeHost::default();
        let client = Client::new(&host, b"HTTPS://romm.home/", b"secret", false);
        host.answer(200, "[]");
        assert_eq!(client.get(b"/api/a b", None).body, b"[]");
        host.answer(204, "");
        assert!(client.post(b"api/c", b"", true, None).is_ok());
        let insecure = Client::new(&host, b"https://romm.home", b"", true);
        host.answer(404, r#"{"detail":"Not there"}"#);
        let reply = insecure.get(b"/", None);
        assert!(!reply.is_ok());
        assert_eq!(reply.detail(), b"Not there");
        assert_eq!(
            FakeHost::taken(&host.requests),
            [
                "HTTPS://romm.home/api/a%20b Authorization: Bearer secret verified compressed",
                "HTTPS://romm.home/api/c Authorization: Bearer secret, Content-Type: application/json verified compressed quiet {}",
                "https://romm.home/  compressed",
            ]
        );
        assert_eq!(
            FakeHost::taken(&host.lines),
            [r#"Warning RomM: https://romm.home/ -> 404 {"detail":"Not there"}"#]
        );
    }

    #[test]
    fn waits() {
        let host = FakeHost::default();
        let client = Client::new(&host, b"http://romm", b"", false);
        let slow = |positions| {
            host.answers.lock().unwrap().push_back(Answer {
                status: 200,
                body: b"end".to_vec(),
                positions,
            });
        };

        // a request has two minutes, and a file can take longer if it moves
        slow(vec![0; 200]);
        let reply = client.get(b"/", None);
        assert_eq!((reply.status, &reply.body[..]), (-1, &b"timeout"[..]));
        assert!(host.now() > 120_000);
        let file = Query {
            file: b"/nowhere/file",
            ..Query::default()
        };
        let mut told = Vec::new();
        let mut follow = |percent, bytes| told.push((percent, bytes));
        slow((0..400).map(|look| look / 40).collect());
        assert!(client.ask(&file, None, Some(&mut follow)).is_ok());
        assert_eq!(told, (0..10).map(|bytes| (50, bytes)).collect::<Vec<_>>());
        slow(vec![5; 70]);
        assert_eq!(client.ask(&file, None, None).body, b"timeout");

        let cancel = AtomicBool::new(true);
        slow(vec![0]);
        let reply = client.get(b"/", Some(&cancel));
        assert!(reply.is_cancelled);
        assert_eq!(reply.detail(), b"cancelled");
    }
}
