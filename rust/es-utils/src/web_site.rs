//! The pages of the web server of ES: their addresses, who can open them, the files of the resources and the file
//! manager. What needs the systems, the games or the screen is asked to the program, that is the `Host`.

use crate::http_access::{self, Access};
use crate::os::{path_bytes, OsStrExt};
use crate::text::split_any;
use crate::web_files::{self, Refusal, Root};
use crate::web_server::{Answer, Content, Request, Site};
use std::collections::BTreeSet;
use std::ffi::OsStr;
use std::io::Read;
use std::path::{Component, Path, PathBuf};
use std::sync::{Mutex, PoisonError};
use std::time::Duration;

const JSON: &str = "application/json";
const HTML: &str = "text/html";
const TEXT: &str = "text/plain";
const DONE: &str = "{\"ok\":true}";

/// Shown if the page of the services is not installed.
const HOME: &str = include_str!("web_home.html");

/// What the program answers.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Page {
    Quit,
    QuitMenu,
    Restart,
    KillEmulator,
    ReloadGames,
    Capabilities,
    Systems,
    System,
    Logo,
    Games,
    Game,
    Media,
    RunningGame,
    Achievements,
    IsIdle,
    // what follows needs a body
    SaveGame,
    SaveMedia,
    MessageBox,
    Notify,
    StorageEvent,
    Launch,
    Input,
    AddGames,
    RemoveGames,
}

/// What a page is about. What does not apply is empty.
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Asked<'a> {
    pub system: &'a [u8],
    pub game: &'a [u8],
    pub media: &'a [u8],
    pub body: &'a [u8],
    pub content_type: &'a [u8],
    /// The medias are given by their place on the disk, not by their address on this server.
    pub wants_paths: bool,
}

pub trait Host: Send + Sync + 'static {
    /// The other computers can use the server.
    fn is_public(&self) -> bool;
    /// The password of the file manager. Empty if there is none.
    fn password(&self) -> Vec<u8>;
    /// The folders of the file manager. Those that do not exist are left out later.
    fn roots(&self) -> Folders;
    /// A file of the resources: `:/help/a.svg`.
    fn resource(&self, path: &[u8]) -> Option<Vec<u8>>;
    fn answer(&self, page: Page, asked: &Asked) -> Answer;
    fn log(&self, is_warning: bool, text: &str);
}

/// What the roots of the file manager are made of.
#[derive(Default)]
pub struct Folders {
    /// The name of each system and its folder.
    pub systems: Vec<(Vec<u8>, Vec<u8>)>,
    pub others: Vec<Root>,
}

fn path(bytes: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(bytes))
}

/// The folder that has this one, without looking at the disk.
fn parent(folder: &[u8]) -> Vec<u8> {
    let mut parent = PathBuf::new();
    for part in path(folder).components() {
        match part {
            Component::ParentDir => {
                parent.pop();
            }
            Component::CurDir => {}
            part => parent.push(part),
        }
    }
    parent.pop();
    path_bytes(&parent).into_owned()
}

impl Folders {
    /// The roots that exist, each once. When all the systems are in one folder, it is a root too: it is where the
    /// folder of a new system is created.
    fn roots(self) -> Vec<Root> {
        let mut systems = self.systems;
        systems.retain(|(_, folder)| path(folder).is_dir());
        let parents: BTreeSet<_> = systems.iter().map(|(_, folder)| parent(folder)).collect();
        let common = parents.into_iter().next().filter(|parent| {
            let mut folders = systems.iter().map(|(_, folder)| folder);
            folders.all(|folder| self::parent(folder) == *parent)
        });
        let common = common.map(|path| Root {
            id: b"roms".to_vec(),
            name: b"ROMs".to_vec(),
            path,
        });
        let systems = systems.into_iter().map(|(name, path)| Root {
            id: [b"roms/", &name[..]].concat(),
            name: [b"ROMs - ", &name[..]].concat(),
            path,
        });
        let mut seen = BTreeSet::new();
        let all = common.into_iter().chain(systems).chain(self.others);
        all.filter(|root| path(&root.path).is_dir() && seen.insert(root.id.clone()))
            .collect()
    }
}

/// The type of a file for a browser, by its extension.
pub fn content_type(name: &[u8]) -> &'static str {
    let extension = path(name).extension().unwrap_or_default();
    match &extension.as_bytes().to_ascii_lowercase()[..] {
        b"html" | b"htm" => HTML,
        b"css" => "text/css",
        b"jpeg" | b"jpg" => "image/jpg",
        b"png" => "image/png",
        b"gif" => "image/gif",
        b"webp" => "image/webp",
        b"svg" => "image/svg+xml",
        b"ico" => "image/x-icon",
        b"json" => JSON,
        b"pdf" => "application/pdf",
        b"js" => "application/javascript",
        b"wasm" => "application/wasm",
        b"xml" => "application/xml",
        b"xhtml" => "application/xhtml+xml",
        _ => TEXT,
    }
}

/// Cuts at the last place that has this text.
fn cut_last<'a>(text: &'a [u8], separator: &[u8]) -> Option<(&'a [u8], &'a [u8])> {
    let last = text.len().checked_sub(separator.len())?;
    let mut places = (0..=last).rev();
    let place = places.find(|place| text[*place..].starts_with(separator))?;
    Some((&text[..place], &text[place + separator.len()..]))
}

/// A page of a system: `snes`, `snes/logo`, `snes/games`, `snes/games/12` or `snes/games/12/media/image`.
fn system_page(rest: &[u8]) -> (Page, Asked<'_>) {
    let mut asked = Asked {
        system: rest,
        ..Asked::default()
    };
    if let Some(system) = rest.strip_suffix(b"/logo") {
        asked.system = system;
        return (Page::Logo, asked);
    }
    if let Some(system) = rest.strip_suffix(b"/games") {
        asked.system = system;
        return (Page::Games, asked);
    }
    if let Some((before, media)) = cut_last(rest, b"/media/") {
        if let Some((system, game)) = cut_last(before, b"/games/") {
            (asked.system, asked.game, asked.media) = (system, game, media);
            return (Page::Media, asked);
        }
    }
    if let Some((system, game)) = cut_last(rest, b"/games/") {
        (asked.system, asked.game) = (system, game);
        return (Page::Game, asked);
    }
    (Page::System, asked)
}

/// The pages that the program answers.
fn find_page(request: &Request) -> Option<(Page, Asked<'_>)> {
    let path = &request.path[..];
    let system = |start: &[u8]| {
        let system = path.strip_prefix(start)?;
        Some(Asked {
            system,
            ..Asked::default()
        })
    };
    let page = match (request.method.as_str(), path) {
        ("GET", b"/quit") if request.parameter("confirm") == b"menu" => Page::QuitMenu,
        ("GET", b"/quit") => Page::Quit,
        ("GET", b"/restart") => Page::Restart,
        ("GET", b"/emukill") => Page::KillEmulator,
        ("GET", b"/reloadgames") => Page::ReloadGames,
        ("GET", b"/caps") => Page::Capabilities,
        ("GET", b"/systems") => Page::Systems,
        ("GET", b"/runningGame") => Page::RunningGame,
        ("GET", b"/runningGame/achievements") => Page::Achievements,
        ("GET", b"/isIdle") => Page::IsIdle,
        ("POST", b"/messagebox") => Page::MessageBox,
        ("POST", b"/notify") => Page::Notify,
        ("POST", b"/storage/event") => Page::StorageEvent,
        ("POST", b"/launch") => Page::Launch,
        ("POST", b"/input") => Page::Input,
        ("GET", _) => {
            let (page, mut asked) = system_page(path.strip_prefix(b"/systems/")?);
            asked.wants_paths = request.parameter("localpaths") == b"true";
            return Some((page, asked));
        }
        ("POST", _) => {
            if let Some(asked) = system(b"/addgames/") {
                return Some((Page::AddGames, asked));
            }
            if let Some(asked) = system(b"/removegames/") {
                return Some((Page::RemoveGames, asked));
            }
            let (page, asked) = system_page(path.strip_prefix(b"/systems/")?);
            return match page {
                Page::Media => Some((Page::SaveMedia, asked)),
                Page::Game => Some((Page::SaveGame, asked)),
                _ => None,
            };
        }
        _ => return None,
    };
    Some((page, Asked::default()))
}

fn json_error((status, text): Refusal) -> Answer {
    Answer::new(status, JSON, format!("{{\"error\":\"{text}\"}}"))
}

pub struct Pages<H> {
    host: H,
    /// The program answers one page at a time: its games are not made for several threads.
    turn: Mutex<()>,
}

impl<H: Host> Pages<H> {
    pub fn new(host: H) -> Self {
        let turn = Mutex::default();
        Pages { host, turn }
    }

    /// A file of the resources. A `..` would leave their folders, and give any file of the user.
    fn resource(&self, folder: &[u8], name: &[u8]) -> Answer {
        let mut leaves = false;
        split_any(name, b"/\\", true, |part| leaves |= part == b"..");
        let file = (!leaves && !name.is_empty())
            .then(|| self.host.resource(&[folder, name].concat()))
            .flatten();
        match file {
            Some(file) => Answer::new(200, content_type(name), file),
            None => Answer::new(404, HTML, "404 not found"),
        }
    }

    fn ask(&self, page: Page, asked: Asked, request: &Request, body: &mut dyn Read) -> Answer {
        let mut content = Vec::new();
        let mut asked = asked; // from here, no longer than the content
        if page as u8 >= Page::SaveGame as u8 {
            if body.read_to_end(&mut content).is_err() {
                return Answer::empty(400);
            }
            if content.is_empty() {
                let kind = if page == Page::StorageEvent {
                    TEXT
                } else {
                    HTML
                };
                return Answer::new(400, kind, "400 bad request - body is missing");
            }
            asked.body = &content;
            asked.content_type = request.header("Content-Type");
            if page == Page::SaveMedia && asked.content_type.is_empty() {
                return Answer::new(400, HTML, "400 missing content-type");
            }
        }
        let _turn = self.turn.lock().unwrap_or_else(PoisonError::into_inner);
        self.host.answer(page, &asked)
    }

    /// Whether the file manager can be used.
    fn check_access(&self, request: &Request) -> Result<(), Answer> {
        let access = http_access::check(
            request.address.as_bytes(),
            request.header("Host"),
            request.header("Authorization"),
            &self.host.password(),
        );
        let address = &request.address;
        match access {
            Access::Granted => return Ok(()),
            Access::NoPassword => {
                let text =
                    format!("file access refused for {address}, no web access password is set");
                self.host.log(true, &text);
                return Err(json_error((
                    403,
                    "Set a web access password in the EmulationStation menu to manage files from the network",
                )));
            }
            Access::WrongPassword => {
                self.host
                    .log(true, &format!("wrong password from {address}"));
                std::thread::sleep(Duration::from_secs(1)); // slows down who guesses
            }
            Access::MissingPassword => {}
        }
        let how = "Basic realm=\"EmulationStation\", charset=\"UTF-8\"";
        Err(json_error((401, "Password required")).with("WWW-Authenticate", how))
    }

    /// The file manager. Nothing if there is no such page.
    fn files(&self, request: &Request, body: &mut dyn Read) -> Option<Answer> {
        let page = (request.method.as_str(), &request.path[..]);
        let is_known = matches!(
            page,
            ("GET", b"/files/roots" | b"/files/list" | b"/files/download")
                | ("PUT", b"/files/upload" | b"/files/mkdir" | b"/files/rename")
                | ("DELETE", b"/files")
        );
        if !is_known {
            return None;
        }
        if let Err(refused) = self.check_access(request) {
            return Some(refused);
        }
        let roots = self.host.roots().roots();
        if page.1 == b"/files/roots" {
            return Some(Answer::new(200, JSON, web_files::roots(&roots)));
        }
        let answer = self.file(page.1, &roots, request, body);
        Some(answer.unwrap_or_else(json_error))
    }

    fn file(
        &self,
        page: &[u8],
        roots: &[Root],
        request: &Request,
        body: &mut dyn Read,
    ) -> Result<Answer, Refusal> {
        let mut known = roots.iter();
        let root = known.find(|root| root.id == request.parameter("root"));
        let root = root.ok_or((404, "Unknown root"))?;
        let place = |parameter| {
            let relative = request.parameter(parameter);
            let place = http_access::resolve(&root.path, relative, false);
            place.ok_or_else(|| {
                let (relative, root) = (
                    String::from_utf8_lossy(relative),
                    String::from_utf8_lossy(&root.id),
                );
                let text = format!("path outside of {root} refused : {relative}");
                self.host.log(true, &text);
                (403, "Path outside of the root")
            })
        };
        let is_set = |parameter| request.parameter(parameter) == b"1";
        let target = place("path")?;
        let done = |status, what: &str| {
            if !what.is_empty() {
                let target = String::from_utf8_lossy(&target);
                self.host.log(false, &format!("{what} {target}"));
            }
            Ok(Answer::new(status, JSON, DONE))
        };
        match page {
            b"/files/list" => {
                let list = web_files::list(root, &target)?;
                Ok(Answer::new(200, JSON, list))
            }
            b"/files/download" => {
                let (file, size) = web_files::open(&target)?;
                // shown as a text, never run as a page
                let answer = if is_set("inline") {
                    Answer::new(200, "text/plain; charset=utf-8", "")
                } else {
                    let name = web_files::disposition(&target);
                    Answer::new(200, "application/octet-stream", "")
                        .with("Content-Disposition", name)
                };
                let mut answer = answer.with("X-Content-Type-Options", "nosniff");
                answer.content = Content::File(file, size);
                Ok(answer)
            }
            b"/files/upload" => {
                web_files::upload(root, &target, is_set("overwrite"), body)?;
                done(201, "uploaded")
            }
            b"/files/mkdir" => {
                web_files::create_folder(&target)?;
                done(201, "")
            }
            b"/files/rename" => {
                web_files::rename(root, &target, &place("to")?)?;
                done(200, "")
            }
            _ => {
                web_files::delete(root, &target, is_set("recursive"))?;
                done(200, "deleted")
            }
        }
    }
}

impl<H: Host> Site for Pages<H> {
    fn answer(&self, request: &Request, body: &mut dyn Read) -> Answer {
        if request.address != "127.0.0.1" && !self.host.is_public() {
            let text = format!("Access disabled for {}", request.address);
            self.host.log(true, &text);
            return Answer::new(403, HTML, "403 - Forbidden");
        }
        if let Some(answer) = self.files(request, body) {
            return answer;
        }
        if let Some((page, asked)) = find_page(request) {
            return self.ask(page, asked, request, body);
        }
        match (request.method.as_str(), &request.path[..]) {
            ("GET", b"/") => Answer::redirect("/index.html"),
            ("GET", b"/favicon.png") => self.resource(b":/", b"window_icon_256.png"),
            ("GET", b"/index.html") => match self.host.resource(b":/services/index.html") {
                Some(page) => Answer::new(200, HTML, page),
                None => Answer::new(200, HTML, HOME.trim_end()),
            },
            ("GET", [b'/', name @ ..]) => match name.strip_prefix(b"resources/") {
                Some(name) => self.resource(b":/", name),
                None => self.resource(b":/services/", name),
            },
            ("POST" | "PUT" | "DELETE" | "OPTIONS" | "PATCH", _) => Answer::empty(404),
            _ => Answer::empty(400),
        }
    }
}

/// Whether ES is idle: no game runs and no background action is working.
pub fn is_idle(
    running_game_empty: bool,
    scraper_running: bool,
    content_installer_running: bool,
    hasher_running: bool,
) -> bool {
    running_game_empty && !scraper_running && !content_installer_running && !hasher_running
}

/// The type of a reply of the API.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ReplyType {
    Json,
    Html,
    Text,
}

pub fn reply_content_type(kind: ReplyType) -> &'static str {
    match kind {
        ReplyType::Json => JSON,
        ReplyType::Html => HTML,
        ReplyType::Text => TEXT,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[derive(Default)]
    struct Program {
        folder: PathBuf,
        asked: Mutex<Vec<String>>,
    }

    impl Host for Program {
        fn is_public(&self) -> bool {
            true
        }

        fn password(&self) -> Vec<u8> {
            b"pw".to_vec()
        }

        fn roots(&self) -> Folders {
            let folder = |name: &str| path_bytes(&self.folder.join(name)).into_owned();
            let system = |name: &str| (name.as_bytes().to_vec(), folder(name));
            Folders {
                systems: ["nes", "snes", "missing"].map(system).to_vec(),
                others: Vec::new(),
            }
        }

        fn resource(&self, path: &[u8]) -> Option<Vec<u8>> {
            path.ends_with(b".svg").then(|| path.to_vec())
        }

        fn answer(&self, page: Page, asked: &Asked) -> Answer {
            let text = |text| String::from_utf8_lossy(text).into_owned();
            let parts = [asked.system, asked.game, asked.media, asked.body].map(text);
            let asked = format!("{page:?} {}", parts.join("|"));
            self.asked.lock().unwrap().push(asked);
            Answer::empty(200)
        }

        fn log(&self, _: bool, _: &str) {}
    }

    fn request(method: &str, target: &str, address: &str) -> Request {
        crate::web_server::made_up(method, target, address)
    }

    #[test]
    fn pages() {
        let pages = Pages::new(Program::default());
        let ask = |method, target, body: &str| {
            let request = request(method, target, "127.0.0.1");
            let status = pages.answer(&request, &mut body.as_bytes()).status;
            (status, pages.host.asked.lock().unwrap().pop())
        };
        for (method, target, body, expected) in [
            ("GET", "/quit", "", "Quit |||"),
            ("GET", "/quit?confirm=menu", "", "QuitMenu |||"),
            ("GET", "/systems", "", "Systems |||"),
            ("GET", "/systems/nes", "", "System nes|||"),
            ("GET", "/systems/nes/logo", "", "Logo nes|||"),
            ("GET", "/systems/nes/games", "", "Games nes|||"),
            ("GET", "/systems/nes/games/1", "", "Game nes|1||"),
            ("GET", "/systems/a/b/games/1/media/x", "", "Media a/b|1|x|"),
            ("POST", "/systems/nes/games/1", "{}", "SaveGame nes|1||{}"),
            ("POST", "/addgames/nes", "<a/>", "AddGames nes|||<a/>"),
            ("POST", "/launch", "/a", "Launch ||||/a"),
        ] {
            let expected = expected.replace("Launch ||||", "Launch |||");
            assert_eq!(ask(method, target, body), (200, Some(expected)));
        }
        assert_eq!(ask("POST", "/launch", ""), (400, None));
        assert_eq!(
            ask("POST", "/systems/nes/games/1/media/x", "a"),
            (400, None)
        );
        assert_eq!(ask("POST", "/systems/nes", "a"), (404, None));
        assert_eq!(ask("POST", "/quit", "a"), (404, None));
        assert_eq!(ask("BREW", "/quit", "a"), (400, None));
        assert_eq!(ask("GET", "/", ""), (302, None));
        assert_eq!(ask("GET", "/index.html", ""), (200, None));
        assert_eq!(ask("GET", "/resources/a..b.svg", ""), (200, None));
        assert_eq!(ask("GET", "/a/b.svg", ""), (200, None));
        for out in ["/resources/../a.svg", "/a/%2e%2e/b.svg", "/..%5Ca.svg"] {
            assert_eq!(ask("GET", out, ""), (404, None), "{out}");
        }
    }

    #[test]
    fn file_manager() {
        let folder = std::env::temp_dir().join(format!("es-web-site-{}", std::process::id()));
        for system in ["nes", "snes"] {
            std::fs::create_dir_all(folder.join(system)).unwrap();
        }
        let pages = Pages::new(Program {
            folder: folder.clone(),
            ..Program::default()
        });
        let ask = |method, target, address| {
            let answer = pages.answer(&request(method, target, address), &mut &b"game"[..]);
            let Content::Bytes(bytes) = answer.content else {
                return (answer.status, "a file".to_owned());
            };
            (answer.status, String::from_utf8(bytes).unwrap())
        };
        let here = "127.0.0.1";
        let (status, roots) = ask("GET", "/files/roots", here);
        assert_eq!((status, roots.matches("\"id\"").count()), (200, 3));
        assert!(roots.starts_with("[{\"id\":\"roms\",\"name\":\"ROMs\","));
        let done = (201, DONE.to_owned());
        let upload = "/files/upload?root=roms/nes&path=a";
        assert_eq!(ask("PUT", upload, here), done);
        assert_eq!(ask("PUT", upload, here).0, 409);
        let download = "/files/download?root=roms&path=nes/a";
        assert_eq!(ask("GET", download, here), (200, "a file".to_owned()));
        assert_eq!(ask("GET", download, "192.168.1.2").0, 401);
        assert_eq!(ask("GET", "/files/list?root=roms&path=..", here).0, 403);
        assert_eq!(ask("GET", "/files/list?root=bios&path=", here).0, 404);
        let rename = "/files/rename?root=roms&path=nes/a&to=snes/b";
        assert_eq!(ask("PUT", rename, here).0, 200);
        assert_eq!(ask("DELETE", "/files?root=roms&path=snes", here).0, 409);
        assert_eq!(ask("GET", "/files", here).0, 404);
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn types() {
        assert_eq!(content_type(b"/a/b.PNG"), "image/png");
        assert_eq!(content_type(b"/a.b/c"), "text/plain");
    }
    #[test]
    fn idle_and_reply_types() {
        assert!(is_idle(true, false, false, false));
        assert!(!is_idle(false, false, false, false));
        assert!(!is_idle(true, true, false, false));
        assert!(!is_idle(true, false, true, false));
        assert!(!is_idle(true, false, false, true));
        assert_eq!(reply_content_type(ReplyType::Json), JSON);
        assert_eq!(reply_content_type(ReplyType::Html), HTML);
        assert_eq!(reply_content_type(ReplyType::Text), TEXT);
    }
}
