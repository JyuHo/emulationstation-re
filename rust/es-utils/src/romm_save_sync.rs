//! The synchronization of the saves and of the saved states with `RomM`: tells the server what this device has, then does
//! what it answers. Only the player chooses between two saves that both changed.

use crate::disk::to_path;
use crate::files::read_bytes;
use crate::json::Json;
use crate::json_view::View;
use crate::path::file_name;
use crate::romm_account::Config;
use crate::romm_client::form_file;
use crate::romm_download::save_upload_request;
use crate::romm_save_files::{Download, Game, Place, Slot};
use crate::romm_saves::{is_state_slot, session_complete_body};
use crate::romm_server::{Cancel, Client, Host, Level, Query};
use crate::romm_sync::{request, step, Local, Policy, Step};
use crate::settings_page::{tr, Label};
use std::collections::BTreeSet;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering::SeqCst};
use std::sync::{Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};
use std::time::{SystemTime, UNIX_EPOCH};

/// The most games of one request
const MOST_GAMES: usize = 500;
/// The server got a newer save since the last synchronization of this device
const REFUSED: i32 = 409;

const INVALID: Label = tr("INVALID SERVER RESPONSE");
const NOTHING_TO_UPLOAD: Label = tr("NO LOCAL SAVE TO UPLOAD");
const NO_SAVES: Label = tr("NO ROMM SAVES TO SYNC");
const UP_TO_DATE: Label = tr("SAVES UP TO DATE");
const SYNCED: Label = tr("SAVES SYNCED");
const FAILED: Label = tr("FAILED");
const CONFLICTS: Label = tr("CONFLICTS");
const SAVE_CONFLICTS: Label = tr("SAVE CONFLICTS");
const SYNC_FAILED: Label = tr("SAVE SYNC FAILED");

/// What ES and its threads know of the synchronization
#[derive(Default)]
struct State {
    thread: Mutex<Option<JoinHandle<()>>>,
    is_running: AtomicBool,
    is_cancelled: AtomicBool,
    /// Only one synchronization at a time
    turn: Mutex<()>,
    status: Mutex<Vec<u8>>,
    /// The games that the next launch does not synchronize again
    checked: Mutex<BTreeSet<Vec<u8>>>,
}

static STATE: State = State {
    thread: Mutex::new(None),
    is_running: AtomicBool::new(false),
    is_cancelled: AtomicBool::new(false),
    turn: Mutex::new(()),
    status: Mutex::new(Vec::new()),
    checked: Mutex::new(BTreeSet::new()),
};

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

/// The saves that changed on both sides
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Conflicts {
    pub count: i32,
    /// Of the first one. Nothing if this device has no save
    pub local_date: String,
    pub server_date: Vec<u8>,
}

/// The end of a synchronization
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Outcome {
    pub is_done: bool,
    pub conflicts: Conflicts,
    /// What to tell the player
    pub message: Vec<u8>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Check {
    Ready,
    Conflict,
    Failed,
}

/// Whether the player wants it, and the device is paired.
pub fn is_enabled(host: &dyn Host) -> bool {
    config(host).is_some()
}

fn config(host: &dyn Host) -> Option<Config> {
    let config = Config::load(host);
    (config.sync_saves && config.is_usable()).then_some(config)
}

/// Before a game starts.
pub fn before_launch(host: &dyn Host, game: Game) -> (Check, Outcome) {
    let Some(place) = Place::of(host, game) else {
        return (Check::Ready, Outcome::default());
    };
    let mut outcome = synchronize(host, &[place], Policy::Skip);
    let check = match outcome.conflicts.count {
        _ if !outcome.is_done => Check::Failed,
        0 => Check::Ready,
        _ => Check::Conflict,
    };
    if check == Check::Failed && outcome.message.is_empty() {
        outcome.message = host.translate(SYNC_FAILED.text);
    }
    (check, outcome)
}

/// Does what the player chose for the saves of a game that changed on both sides.
pub fn resolve(host: &dyn Host, game: Game, uses_server: bool) -> Outcome {
    let policy = if uses_server {
        Policy::UseServer
    } else {
        Policy::KeepLocal
    };
    Place::of(host, game).map_or_else(Outcome::default, |place| {
        synchronize(host, &[place], policy)
    })
}

/// Once a game ended, in another thread.
pub fn after_game(host: &'static dyn Host, game: Game) {
    if !is_enabled(host) {
        return;
    }
    if let Some(place) = Place::of(host, game) {
        start(move || {
            synchronize(host, &[place], Policy::Skip);
        });
    }
}

/// The saves of all the games, in another thread.
pub fn all_in_background(host: &'static dyn Host) {
    if is_enabled(host) {
        start(move || {
            all(host);
        });
    }
}

/// The saves of all the games. The server accepts a limited number of them in a request.
pub fn all(host: &dyn Host) -> Outcome {
    if !is_enabled(host) {
        return Outcome::default();
    }
    let mut seen = BTreeSet::new();
    let mut places = Vec::new();
    host.games_with_saves(&mut |game| {
        if !seen.contains(&game.path) {
            let path = game.path.clone();
            if let Some(place) = Place::of(host, game) {
                seen.insert(path);
                places.push(place);
            }
        }
    });
    let mut all = Outcome {
        is_done: true,
        ..Outcome::default()
    };
    if places.is_empty() {
        all.message = host.translate(NO_SAVES.text);
        lock(&STATE.status).clone_from(&all.message);
        return all;
    }
    for places in places.chunks(MOST_GAMES) {
        let outcome = synchronize(host, places, Policy::Skip);
        if !outcome.is_done {
            all.is_done = false;
            all.message = outcome.message;
            break;
        }
        all.conflicts.count += outcome.conflicts.count;
    }
    if all.conflicts.count > 0 {
        all.message = counted(host, all.conflicts.count);
        lock(&STATE.status).clone_from(&all.message);
    }
    all
}

fn counted(host: &dyn Host, conflicts: i32) -> Vec<u8> {
    let count = format!("{conflicts} ");
    [count.as_bytes(), &host.translate(SAVE_CONFLICTS.text)].concat()
}

/// Says that the thread ended, even if it panicked.
struct Running;

impl Drop for Running {
    fn drop(&mut self) {
        STATE.is_running.store(false, SeqCst);
    }
}

/// Nothing if another one is already running.
fn start(work: impl FnOnce() + Send + 'static) {
    let mut thread = lock(&STATE.thread);
    if STATE.is_running.swap(true, SeqCst) {
        return;
    }
    if let Some(ended) = thread.take() {
        let _ = ended.join();
    }
    STATE.is_cancelled.store(false, SeqCst);
    *thread = Some(thread::spawn(move || {
        let _running = Running;
        work();
    }));
}

/// Stops what is being synchronized, and waits for its end.
pub fn stop() {
    STATE.is_cancelled.store(true, SeqCst);
    let thread = lock(&STATE.thread).take();
    if let Some(thread) = thread {
        let _ = thread.join();
    }
    STATE.is_cancelled.store(false, SeqCst);
}

/// The end of the last synchronization.
pub fn status() -> Vec<u8> {
    lock(&STATE.status).clone()
}

/// The next launch of this game does not synchronize it again.
pub fn mark_checked(game: &[u8]) {
    lock(&STATE.checked).insert(game.to_vec());
}

/// Whether it was marked. Only once.
pub fn take_checked(game: &[u8]) -> bool {
    lock(&STATE.checked).remove(game)
}

/// The games of a request, with what this device has
struct Here<'a> {
    place: &'a Place,
    slots: Vec<Slot>,
}

fn synchronize(host: &dyn Host, places: &[Place], policy: Policy) -> Outcome {
    let Some(config) = config(host) else {
        return Outcome::default();
    };
    let _turn = lock(&STATE.turn);
    let client = config.client(host);
    let sync = Sync {
        host,
        config: &config,
        client: &client,
        cancel: Some(&STATE.is_cancelled),
        policy,
    };
    sync.run(places).unwrap_or_else(|message| Outcome {
        message,
        ..Outcome::default()
    })
}

struct Sync<'a> {
    host: &'a dyn Host,
    config: &'a Config,
    client: &'a Client<'a>,
    cancel: Cancel<'a>,
    policy: Policy,
}

/// An answer of the server for a slot
struct Operation<'a> {
    action: &'a [u8],
    slot: &'a [u8],
    /// The save of the server
    save: i64,
    file_name: &'a [u8],
    session: i64,
}

/// What was done of it
enum Done {
    /// There was nothing to do
    Nothing,
    Uploaded,
    /// A save of this device was replaced or removed
    Changed,
    Conflict,
    Failed(Vec<u8>),
}

impl Sync<'_> {
    fn log(&self, level: Level, pieces: &[&[u8]]) {
        let line = [b"RomM: ", &pieces.concat()[..]].concat();
        self.host.log(level, &line);
    }

    fn text(&self, label: Label) -> Vec<u8> {
        self.host.translate(label.text)
    }

    fn is_cancelled(&self) -> bool {
        self.cancel.is_some_and(|cancel| cancel.load(SeqCst))
    }

    /// The request that asks what to do. The games and the emulators without a save are in it too.
    fn request(&self, games: &[Here]) -> Vec<u8> {
        let mut saves = Vec::new();
        let mut numbers = Vec::new();
        let mut emulators = Vec::new();
        for Here { place, slots } in games {
            let game = place.game.number;
            numbers.push(game);
            emulators.extend([&place.game.emulator[..], place.bank()]);
            saves.extend(slots.iter().map(|slot| Local {
                game,
                file_name: &slot.file_name,
                slot: &slot.name,
                emulator: &slot.emulator,
                hash: slot.hash.as_bytes(),
                updated_at: slot.updated_at.as_bytes(),
                size: slot.size,
            }));
        }
        let device = &self.config.credentials.device_id;
        request(device, &saves, &numbers, &emulators)
    }

    /// An operation that fails does not stop the other ones.
    fn run(&self, places: &[Place]) -> Result<Outcome, Vec<u8>> {
        let mut games = Vec::new();
        for place in places {
            let slots = place.slots(self.host)?;
            games.push(Here { place, slots });
        }
        let asked = self.request(&games);
        let reply = self
            .client
            .post(b"/api/sync/negotiate", &asked, false, self.cancel);
        if !reply.is_ok() {
            return Err(reply.detail());
        }
        let invalid = || self.text(INVALID);
        let json = Json::parse(&reply.body).map_err(|_| invalid())?;
        let root = View::root(&json);
        let operations = root.get("operations");
        if !operations.is_array() {
            return Err(invalid());
        }
        let session = root.get("session_id").whole().unwrap_or(0);

        let (mut completed, mut failed) = (0, 0);
        let mut has_new_states = false;
        let mut conflicts = Conflicts::default();
        for answer in operations.items() {
            if self.is_cancelled() {
                break;
            }
            let game = answer.get("rom_id").integer().unwrap_or(0);
            let Some(here) = games
                .iter()
                .rev()
                .find(|here| here.place.game.number == game)
            else {
                continue;
            };
            let operation = Operation {
                action: answer.field("action"),
                slot: answer.field("slot"),
                save: answer.get("save_id").whole().unwrap_or(0),
                file_name: answer.field("file_name"),
                session,
            };
            let slot = here.slots.iter().find(|slot| slot.name == operation.slot);
            let path = &here.place.game.path;
            match self.apply(here.place, slot, &operation) {
                Done::Nothing => {}
                Done::Uploaded => completed += 1,
                Done::Changed => {
                    completed += 1;
                    has_new_states |= is_state_slot(operation.slot);
                }
                Done::Conflict => {
                    self.log(
                        Level::Info,
                        &[b"save conflict for ", path, b" (", operation.slot, b")"],
                    );
                    if conflicts.count == 0 {
                        conflicts.server_date = answer.field("server_updated_at").to_vec();
                        conflicts.local_date =
                            slot.map_or_else(String::new, |slot| slot.updated_at.clone());
                    }
                    conflicts.count += 1;
                }
                Done::Failed(error) => {
                    failed += 1;
                    let action = operation.action;
                    let line: [&[u8]; 6] = [
                        b"save operation ",
                        action,
                        b" failed for ",
                        path,
                        b": ",
                        &error,
                    ];
                    self.log(Level::Warning, &line);
                }
            }
        }

        self.close(session, completed, failed);
        if has_new_states {
            self.host.refresh_states();
        }
        let message = self.summary(completed, failed, conflicts.count);
        lock(&STATE.status).clone_from(&message);
        self.log(Level::Info, &[&message]);
        Ok(Outcome {
            is_done: failed == 0 || completed > 0,
            conflicts,
            message,
        })
    }

    fn summary(&self, completed: i32, failed: i32, conflicts: i32) -> Vec<u8> {
        if completed == 0 && failed == 0 {
            return match conflicts {
                0 => self.text(UP_TO_DATE),
                _ => counted(self.host, conflicts),
            };
        }
        let mut text = [self.text(SYNCED), format!(": {completed}").into()].concat();
        if failed > 0 {
            let count = format!(" ({failed} ");
            text.extend([count.as_bytes(), &self.text(FAILED), b")"].concat());
        }
        if conflicts > 0 {
            let count = format!(" - {conflicts} ");
            text.extend([count.as_bytes(), &self.text(CONFLICTS)].concat());
        }
        text
    }

    /// Tells the server that the synchronization ended.
    fn close(&self, session: i64, completed: i32, failed: i32) {
        if session <= 0 {
            return;
        }
        let path = format!("/api/sync/sessions/{session}/complete");
        let body = session_complete_body(completed, failed);
        let reply = self.client.post(path.as_bytes(), &body, false, self.cancel);
        if !reply.is_ok() {
            let start = format!("unable to complete save sync session {session}: ");
            self.log(Level::Warning, &[start.as_bytes(), &reply.detail()]);
        }
    }

    fn apply(&self, place: &Place, here: Option<&Slot>, operation: &Operation) -> Done {
        let Operation { action, slot, .. } = *operation;
        let can_hold = place.can_hold(slot);
        let of_game: [&[u8]; 4] = [&place.game.path, b" (", slot, b")"];
        let result = match step(action, slot, self.policy, here.is_some(), can_hold) {
            Step::Nothing => return Done::Nothing,
            Step::Archive => {
                let start = format!("save {} of ", operation.save);
                let end = b" has no slot, left as an archive";
                self.log(Level::Info, &[start.as_bytes(), &place.game.path, end]);
                return Done::Nothing;
            }
            Step::NoPlace => {
                let line = [
                    b"no local save location for ",
                    &of_game.concat()[..],
                    b", skipped",
                ];
                self.log(Level::Info, &line);
                return Done::Nothing;
            }
            Step::Conflict => return Done::Conflict,
            Step::Upload => match here {
                Some(here) => return self.upload(place, here, operation),
                None => Err(Vec::new()),
            },
            Step::NothingToUpload => Err(self.text(NOTHING_TO_UPLOAD)),
            Step::Download => self.download(place, here, operation),
            Step::Delete => here.map_or(Ok(()), |here| place.remove(self.host, here)),
            Step::Unknown => Err(Vec::new()),
        };
        result.map_or_else(Done::Failed, |()| Done::Changed)
    }

    fn download(
        &self,
        place: &Place,
        here: Option<&Slot>,
        operation: &Operation,
    ) -> Result<(), Vec<u8>> {
        let slot = operation.slot;
        let download = Download {
            client: self.client,
            config: self.config,
            cancel: self.cancel,
            session: operation.session,
            number: operation.save,
            file_name: operation.file_name,
        };
        place.download(&download, slot, here)?;
        let kind: &[u8] = if is_state_slot(slot) {
            b"save state"
        } else {
            b"save"
        };
        let path = &place.game.path;
        self.log(
            Level::Info,
            &[kind, b" downloaded for ", path, b" (", slot, b")"],
        );
        Ok(())
    }

    fn upload(&self, place: &Place, here: &Slot, operation: &Operation) -> Done {
        let Some(content) = place.content(here) else {
            return Done::Failed(Vec::new());
        };
        let boundary = boundary();
        let mut body = form_file(&boundary, b"saveFile", &here.file_name, &content);
        if let Some(image) = here.screenshot() {
            let name = file_name(image);
            let image = read_bytes(to_path(image));
            body.extend(form_file(&boundary, b"screenshotFile", name, &image));
        }
        body.extend([b"--", &boundary[..], b"--\r\n"].concat());
        let path = save_upload_request(
            place.game.number,
            &here.emulator,
            &here.name,
            here.hash.as_bytes(),
            &self.config.credentials.device_id,
            operation.session,
            // the player keeps the save of this device, even if the server has a newer one
            self.policy == Policy::KeepLocal,
        );
        let kind = [b"multipart/form-data; boundary=", &boundary[..]].concat();
        let query = Query {
            path: &path,
            content: Some((&body, &kind)),
            ..Query::default()
        };
        let reply = self.client.ask(&query, self.cancel, None);
        let path = &place.game.path;
        let of_game = [&path[..], b" (", &here.name, b")"].concat();
        if reply.is_ok() {
            self.log(Level::Info, &[b"save uploaded for ", &of_game]);
            return Done::Uploaded;
        }
        let detail = reply.detail();
        let line: [&[u8]; 4] = [b"save upload failed for ", &of_game, b": ", &detail];
        self.log(Level::Warning, &line);

        // The save of this device is newer, but it does not come from the one of the server: the player chooses
        let has_newer = reply.status == REFUSED && operation.save > 0;
        match self.policy {
            Policy::Skip if has_newer => Done::Conflict,
            Policy::UseServer if has_newer => self
                .download(place, Some(here), operation)
                .map_or_else(Done::Failed, |()| Done::Changed),
            _ => Done::Failed(Vec::new()),
        }
    }
}

/// What separates the parts of a request. It is never the same.
fn boundary() -> Vec<u8> {
    static COUNT: AtomicU32 = AtomicU32::new(0);
    let count = COUNT.fetch_add(1, SeqCst) + 1;
    let now = SystemTime::now().duration_since(UNIX_EPOCH);
    let seconds = now.map_or(0, |now| now.as_secs());
    format!("----es-romm-{seconds}-{count}").into_bytes()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_server::fake::FakeHost;
    use crate::state_layouts::Layout;
    use std::fs;

    static LOCK: Mutex<()> = Mutex::new(());

    fn game(number: i32, name: &str) -> Game {
        let states = Layout {
            emulator: b"libretro".to_vec(),
            directory: b"states".to_vec(),
            file: b"{{romfilename}}.state{{slot}}".to_vec(),
            ..Layout::default()
        };
        Game {
            number,
            path: format!("/roms/{name}.sfc").into(),
            name: name.into(),
            system: b"snes".to_vec(),
            emulator: b"libretro".to_vec(),
            core: b"snes9x".to_vec(),
            layouts: vec![states],
        }
    }

    fn operation(action: &str, game: i32, slot: &str, save: i32) -> String {
        format!(
            r#"{{"action":"{action}","rom_id":{game},"save_id":{save},"slot":"{slot}","file_name":"x.srm","server_updated_at":"2026-05-05"}}"#
        )
    }

    fn answer(host: &FakeHost, operations: &[String]) {
        let operations = operations.join(",");
        let body = format!(r#"{{"session_id":8,"operations":[{operations}]}}"#);
        host.answer(200, &body);
    }

    fn paired(name: &str) -> FakeHost {
        let host = FakeHost::paired(name, &[("romm.syncsaves", "1")]);
        host.write("saves/snes/Game.srm", "here");
        host
    }

    fn shown(outcome: &Outcome) -> (bool, i32, &str) {
        let message = std::str::from_utf8(&outcome.message).unwrap();
        (outcome.is_done, outcome.conflicts.count, message)
    }

    #[test]
    fn a_game() {
        let _lock = lock(&LOCK);
        let host = paired("saves-game");
        let operations = [
            operation("no_op", 7, "battery", 1),
            operation("upload", 7, "battery", 1),
            operation("download", 7, "state-2", 5),
            operation("download", 7, "other", 1),
            operation("delete", 7, "state-4", 1),
            operation("download", 7, "", 1),
            operation("upload", 7, "state-9", 1),
            operation("strange", 7, "battery", 1),
            operation("download", 99, "battery", 1),
            operation("conflict", 7, "battery", 1),
        ];
        answer(&host, &operations);
        for body in ["{}", "state", ""] {
            host.answer(200, body);
        }
        let (check, outcome) = before_launch(&host, game(7, "Game"));
        assert_eq!(check, Check::Conflict);
        let message = "saves synced: 3 (2 failed) - 1 conflicts";
        assert_eq!(shown(&outcome), (true, 1, message));
        assert_eq!(outcome.conflicts.server_date, b"2026-05-05");
        assert!(outcome.conflicts.local_date.ends_with('Z'));
        assert_eq!(status(), message.as_bytes());
        assert_eq!(FakeHost::taken(&host.notices), ["states"]);
        assert_eq!(
            host.files("saves/states"),
            ["saves/states/Game.state2: state"]
        );

        let requests = FakeHost::taken(&host.requests);
        assert_eq!(requests.len(), 4);
        assert!(requests[0].contains(r#""slot":"battery","emulator":"libretro","content_hash":""#));
        assert!(requests[0].contains(r#""rom_ids":[7],"emulators":["libretro","snes9x"]"#));
        let upload = "/api/saves?rom_id=7&emulator=libretro&slot=battery&content_hash=";
        assert!(requests[1].contains(upload));
        assert!(requests[1].contains("&session_id=8 Authorization: Bearer secret, Content-Type: multipart/form-data; boundary=----es-romm-"));
        assert!(requests[1].contains("name=\"saveFile\"; filename=\"Game.srm\"\r\n"));
        assert!(
            requests[1].contains("\r\n\r\nhere\r\n------es-romm-") && requests[1].ends_with("--")
        );
        assert!(requests[2].starts_with("http://romm/api/saves/5/content?session_id=8"));
        assert!(requests[3].starts_with("http://romm/api/sync/sessions/8/complete"));
        assert!(requests[3].ends_with(r#"{"operations_completed":3,"operations_failed":2}"#));
        let lines = FakeHost::taken(&host.lines);
        assert!(lines.contains(&"Warning RomM: save operation upload failed for /roms/Game.sfc: no local save to upload".into()));
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn what_the_player_chose() {
        let _lock = lock(&LOCK);
        let host = paired("saves-choice");
        // the save of this device does not come from the one of the server
        answer(&host, &[operation("upload", 7, "battery", 3)]);
        for status in [409, 200] {
            host.answer(status, "{}");
        }
        let (check, outcome) = before_launch(&host, game(7, "Game"));
        assert_eq!(
            (check, shown(&outcome)),
            (Check::Conflict, (true, 1, "1 save conflicts"))
        );

        // one that the server does not know is a failure
        answer(&host, &[operation("upload", 7, "battery", 0)]);
        for status in [409, 200] {
            host.answer(status, "{}");
        }
        let (check, outcome) = before_launch(&host, game(7, "Game"));
        let message = "saves synced: 0 (1 failed)";
        assert_eq!(
            (check, shown(&outcome)),
            (Check::Failed, (false, 0, message))
        );

        host.requests.lock().unwrap().clear();
        let conflict = [operation("conflict", 7, "battery", 3)];
        answer(&host, &conflict);
        host.answer(200, "{}");
        host.answer(200, "{}");
        assert!(resolve(&host, game(7, "Game"), false).is_done);
        assert!(host.asked()[1].ends_with("&session_id=8&overwrite=true"));

        answer(&host, &conflict);
        host.answer(200, "there");
        host.answer(200, "{}");
        assert_eq!(
            shown(&resolve(&host, game(7, "Game"), true)),
            (true, 0, "saves synced: 1")
        );
        assert_eq!(host.files("saves"), ["saves/snes/Game.srm: there"]);
        assert_eq!(host.files("save-backups").len(), 1);

        mark_checked(b"a");
        assert!(take_checked(b"a") && !take_checked(b"a"));
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn what_stops_it() {
        let _lock = lock(&LOCK);
        let host = paired("saves-stop");
        for (status, body, message) in [
            (500, "broken", "broken"),
            (200, "no", "invalid server response"),
            (200, r#"{"operations":1}"#, "invalid server response"),
        ] {
            host.answer(status, body);
            let (check, outcome) = before_launch(&host, game(7, "Game"));
            assert_eq!(
                (check, shown(&outcome)),
                (Check::Failed, (false, 0, message))
            );
        }
        // without a session there is nothing to close
        host.answer(200, r#"{"operations":[]}"#);
        let (check, outcome) = before_launch(&host, game(7, "Game"));
        assert_eq!(
            (check, shown(&outcome)),
            (Check::Ready, (true, 0, "saves up to date"))
        );
        assert!(host.answers.lock().unwrap().is_empty());
        let other = Game::default();
        assert_eq!(before_launch(&host, other).0, Check::Ready);
        assert!(!resolve(&host, Game::default(), true).is_done);

        let off = FakeHost::paired("saves-off", &[]);
        assert!(!is_enabled(&off) && !all(&off).is_done);
        let (check, outcome) = before_launch(&off, game(7, "Game"));
        assert_eq!(
            (check, shown(&outcome)),
            (Check::Failed, (false, 0, "save sync failed"))
        );
        fs::remove_dir_all(&host.folder).unwrap();
        fs::remove_dir_all(&off.folder).unwrap();
    }

    #[test]
    fn all_the_games() {
        let _lock = lock(&LOCK);
        let mut host = paired("saves-all");
        assert_eq!(shown(&all(&host)), (true, 0, "no romm saves to sync"));
        // the server accepts 500 of them; a game that is in two lists is there once
        host.games = (1..=501).map(|i| game(i, &format!("Game{i}"))).collect();
        host.games.push(game(1, "Game1"));
        answer(&host, &[operation("conflict", 1, "battery", 1)]);
        host.answer(200, "{}");
        answer(&host, &[operation("conflict", 501, "battery", 1)]);
        host.answer(200, "{}");
        assert_eq!(shown(&all(&host)), (true, 2, "2 save conflicts"));
        assert_eq!(status(), b"2 save conflicts");
        let requests = FakeHost::taken(&host.requests);
        assert!(requests[0].contains(",500]") && requests[2].contains(r#""rom_ids":[501]"#));

        host.answer(500, "broken");
        assert_eq!(shown(&all(&host)), (false, 0, "broken"));
        fs::remove_dir_all(&host.folder).unwrap();
    }
}
