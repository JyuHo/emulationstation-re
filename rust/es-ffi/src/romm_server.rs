//! The requests to a `RomM` server, the settings of the player, the pairing of this device and the play sessions.

use crate::disk::changer;
use crate::http::{Options, Request as WebRequest};
use crate::romm_client::Invitation;
use crate::romm_media_cache::Disk;
use crate::romm_save_sync::SaveGame;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::change::Changer;
use es_utils::http::AGENT;
use es_utils::romm_account::{self as account, Account, Config};
use es_utils::romm_config::Credentials;
use es_utils::romm_media_cache as cache;
use es_utils::romm_page::Answer;
use es_utils::romm_save_files::Game;
use es_utils::romm_server::{Client, Follow, Host, Level, Query, Request, Sent};
use es_utils::romm_sessions as sessions;
use std::ffi::c_void;
use std::sync::atomic::AtomicBool;

/// The rest of ES, for `RomM`. The functions can be called by any thread.
#[repr(C)]
pub struct RommHost {
    log: unsafe extern "C" fn(Level, Text),
    setting: unsafe extern "C" fn(name: Text, out: *mut c_void, Append),
    is_on: unsafe extern "C" fn(name: Text) -> bool,
    folder: unsafe extern "C" fn(out: *mut c_void, Append),
    device_name: unsafe extern "C" fn(out: *mut c_void, Append),
    version: unsafe extern "C" fn(out: *mut c_void, Append),
    uses_file_cache: unsafe extern "C" fn() -> bool,
    translate: unsafe extern "C" fn(text: Text, out: *mut c_void, Append),
    notify: unsafe extern "C" fn(text: Text),
    sync_saves: unsafe extern "C" fn(),
    lower_priority: unsafe extern "C" fn(),
    cache_folder: unsafe extern "C" fn(out: *mut c_void, Append),
    space: unsafe extern "C" fn(folder: Text, disk: &mut Disk) -> bool,
    local_time: unsafe extern "C" fn(out: *mut c_void, Append),
    bios_folder: unsafe extern "C" fn(out: *mut c_void, Append),
    saves_folder: unsafe extern "C" fn(out: *mut c_void, Append),
    games_with_saves:
        unsafe extern "C" fn(out: *mut c_void, give: unsafe extern "C" fn(*mut c_void, &SaveGame)),
    refresh_states: unsafe extern "C" fn(),
    collections_folder: unsafe extern "C" fn(out: *mut c_void, Append),
    shown_collections: unsafe extern "C" fn(out: *mut c_void, Append),
    show_collections: unsafe extern "C" fn(names: Text),
    game_line: unsafe extern "C" fn(path: Text, out: *mut c_void, Append),
    show_media: unsafe extern "C" fn(game: Text, media: i32, file: Text, image: i32),
    has_packages: bool,
}

fn read(give: unsafe extern "C" fn(*mut c_void, Append)) -> Vec<u8> {
    let mut text = Vec::new();
    // SAFETY: `append_to_vec` accepts a vector
    unsafe { give((&raw mut text).cast(), append_to_vec) };
    text
}

fn read_with(give: unsafe extern "C" fn(Text, *mut c_void, Append), name: &[u8]) -> Vec<u8> {
    let mut text = Vec::new();
    // SAFETY: the name is valid for the call, and `append_to_vec` accepts a vector
    unsafe { give(name.into(), (&raw mut text).cast(), append_to_vec) };
    text
}

/// A request, with the log for what goes wrong.
struct Running<'a>(WebRequest, &'a RommHost);

impl RommHost {
    fn uses_file_cache(&self) -> bool {
        // SAFETY: it has no argument
        unsafe { (self.uses_file_cache)() }
    }

    fn tell(&self, is_quiet: bool, status: i32, error: &[u8]) {
        let level = if is_quiet { Level::Debug } else { Level::Error };
        let start = format!("HttpReq::onError ({status}) : ");
        Host::log(self, level, &[start.as_bytes(), error].concat());
    }
}

impl Sent for Running<'_> {
    fn status(&self) -> i32 {
        let Running(request, host) = self;
        request.status(&|is_quiet, status, error| host.tell(is_quiet, status, error))
    }

    fn percent(&self) -> i32 {
        self.0.percent()
    }

    fn position(&self) -> i64 {
        self.0.position()
    }

    fn content(&self) -> Vec<u8> {
        self.0.content()
    }

    fn error(&self) -> Vec<u8> {
        self.0.error()
    }
}

// The texts are valid for the time of each call, and C++ copies them.
impl Host for RommHost {
    fn log(&self, level: Level, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.log)(level, text.into()) }
    }

    fn setting(&self, name: &[u8]) -> Vec<u8> {
        read_with(self.setting, name)
    }

    fn is_on(&self, name: &[u8]) -> bool {
        // SAFETY: see above
        unsafe { (self.is_on)(name.into()) }
    }

    fn folder(&self) -> Vec<u8> {
        read(self.folder)
    }

    fn device_name(&self) -> Vec<u8> {
        read(self.device_name)
    }

    fn version(&self) -> Vec<u8> {
        read(self.version)
    }

    fn translate(&self, text: &str) -> Vec<u8> {
        read_with(self.translate, text.as_bytes())
    }

    fn notify(&self, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.notify)(text.into()) }
    }

    fn sync_saves(&self) {
        // SAFETY: it has no argument
        unsafe { (self.sync_saves)() }
    }

    fn lower_priority(&self) {
        // SAFETY: it has no argument
        unsafe { (self.lower_priority)() }
    }

    fn cache_folder(&self) -> Vec<u8> {
        read(self.cache_folder)
    }

    fn bios_folder(&self) -> Vec<u8> {
        read(self.bios_folder)
    }

    fn has_packages(&self) -> bool {
        self.has_packages
    }

    fn space(&self, folder: &[u8]) -> Option<cache::Disk> {
        let mut disk = Disk::default();
        // SAFETY: see above
        unsafe { (self.space)(folder.into(), &mut disk) }.then_some((&disk).into())
    }

    fn local_time(&self) -> Vec<u8> {
        read(self.local_time)
    }

    fn saves_folder(&self) -> Vec<u8> {
        read(self.saves_folder)
    }

    fn games_with_saves(&self, give: &mut dyn FnMut(Game)) {
        type Give<'a> = &'a mut dyn FnMut(Game);
        unsafe extern "C" fn add(out: *mut c_void, game: &SaveGame) {
            // SAFETY: `out` is the function below, and C++ gives a game that is valid for the call
            unsafe { (*out.cast::<Give>())(game.get()) }
        }
        let mut give: Give = give;
        // SAFETY: `add` accepts this function
        unsafe { (self.games_with_saves)((&raw mut give).cast(), add) }
    }

    fn refresh_states(&self) {
        // SAFETY: it has no argument
        unsafe { (self.refresh_states)() }
    }

    fn collections_folder(&self) -> Vec<u8> {
        read(self.collections_folder)
    }

    fn shown_collections(&self) -> Vec<u8> {
        read(self.shown_collections)
    }

    fn show_collections(&self, names: &[u8]) {
        // SAFETY: see above
        unsafe { (self.show_collections)(names.into()) }
    }

    fn game_line(&self, path: &[u8]) -> Vec<u8> {
        read_with(self.game_line, path)
    }

    fn show_media(&self, game: &[u8], media: usize, file: &[u8], image: Option<usize>) {
        let number = |media: usize| i32::try_from(media).unwrap_or(-1);
        let (media, image) = (number(media), image.map_or(-1, number));
        // SAFETY: see above
        unsafe { (self.show_media)(game.into(), media, file.into(), image) }
    }

    fn disk(&self) -> Changer<'_> {
        changer(self.uses_file_cache())
    }

    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a> {
        let options = Options {
            file: request.file,
            headers: request.headers.iter().map(Vec::as_slice).collect(),
            content: request.content,
            agent: AGENT,
            cookies: b"",
            connect_timeout: 10_000,
            is_verified: request.is_verified,
            is_compressed: request.is_compressed,
            is_quiet: request.is_quiet,
            use_cache: self.uses_file_cache(),
        };
        let tell = |is_quiet, status, error: &[u8]| self.tell(is_quiet, status, error);
        Box::new(Running(
            WebRequest::open(request.address, &options, &tell),
            self,
        ))
    }
}

#[repr(C)]
pub struct RommRequest {
    /// As `es_romm_server` writes it
    server: Text,
    token: Text,
    path: Text,
    /// Where to write the answer, or nothing to have it
    file: Text,
    content: Text,
    content_type: Text,
    /// In seconds, or 0 for the usual one
    timeout: i32,
    allow_self_signed: bool,
    is_posted: bool,
    is_quiet: bool,
}

#[repr(C)]
pub struct RommReply {
    status: i32,
    is_cancelled: bool,
    body: Text,
}

/// Sends a request and waits for its end. `follow` can be null, as `cancel`.
///
/// # Safety
/// The texts are valid, `follow` accepts `follower`, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_send(
    host: &RommHost,
    request: &RommRequest,
    cancel: Option<&AtomicBool>,
    follower: *mut c_void,
    follow: Option<unsafe extern "C" fn(*mut c_void, percent: i32, bytes: i64)>,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &RommReply),
) {
    // SAFETY: guaranteed by the caller
    let (client, query) = unsafe {
        let client = Client {
            host,
            server: request.server.get().to_vec(),
            token: request.token.get().to_vec(),
            allow_self_signed: request.allow_self_signed,
        };
        let content = (request.content.get(), request.content_type.get());
        let query = Query {
            path: request.path.get(),
            content: request.is_posted.then_some(content),
            file: request.file.get(),
            timeout: request.timeout,
            is_quiet: request.is_quiet,
        };
        (client, query)
    };
    let mut told = follow.map(|follow| {
        move |percent, bytes| {
            // SAFETY: guaranteed by the caller
            unsafe { follow(follower, percent, bytes) }
        }
    });
    let follow: Follow = match &mut told {
        Some(told) => Some(told),
        None => None,
    };
    let reply = client.ask(&query, cancel, follow);
    let given = RommReply {
        status: reply.status,
        is_cancelled: reply.is_cancelled,
        body: reply.body[..].into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &given) }
}

/// The server and what it gave to this device.
#[repr(C)]
pub struct RommCredentials {
    server: Text,
    token: Text,
    token_expires_at: Text,
    username: Text,
    device_id: Text,
    client_device_id: Text,
    scopes: Text,
}

impl RommCredentials {
    /// # Safety
    /// The texts are valid.
    unsafe fn get(&self) -> Credentials {
        // SAFETY: guaranteed by the caller
        let text = |text: Text| unsafe { text.get() }.to_vec();
        Credentials {
            server: text(self.server),
            token: text(self.token),
            token_expires_at: text(self.token_expires_at),
            username: text(self.username),
            device_id: text(self.device_id),
            client_device_id: text(self.client_device_id),
            scopes: text(self.scopes),
        }
    }

    /// The result is valid as long as `credentials`.
    pub(crate) fn new(credentials: &Credentials) -> Self {
        RommCredentials {
            server: credentials.server[..].into(),
            token: credentials.token[..].into(),
            token_expires_at: credentials.token_expires_at[..].into(),
            username: credentials.username[..].into(),
            device_id: credentials.device_id[..].into(),
            client_device_id: credentials.client_device_id[..].into(),
            scopes: credentials.scopes[..].into(),
        }
    }
}

#[repr(C)]
pub struct RommSettings {
    url: Text,
    image: Text,
    cache_size: Text,
    sync_media: Texts,
    with_rom_media: Texts,
    hidden_systems: Texts,
    collections: Texts,
    credentials: RommCredentials,
    is_enabled: bool,
    allow_self_signed: bool,
    sync_favorites: bool,
    sync_play_sessions: bool,
    sync_saves: bool,
}

/// Reads what the player chose, and the credentials.
///
/// # Safety
/// `set` accepts `out`, and copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_romm_settings_load(
    host: &RommHost,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &RommSettings),
) {
    let config = Config::load(host);
    let keys =
        |keys: &[&str]| -> Vec<Text> { keys.iter().map(|key| key.as_bytes().into()).collect() };
    let names =
        |names: &[Vec<u8>]| -> Vec<Text> { names.iter().map(|name| name[..].into()).collect() };
    let (sync_media, with_rom_media) = (keys(&config.sync_media), keys(&config.with_rom_media));
    let (hidden_systems, collections) = (names(&config.hidden_systems), names(&config.collections));
    let settings = RommSettings {
        url: config.url[..].into(),
        image: config.image[..].into(),
        cache_size: config.cache_size[..].into(),
        sync_media: sync_media[..].into(),
        with_rom_media: with_rom_media[..].into(),
        hidden_systems: hidden_systems[..].into(),
        collections: collections[..].into(),
        credentials: RommCredentials::new(&config.credentials),
        is_enabled: config.is_enabled,
        allow_self_signed: config.allow_self_signed,
        sync_favorites: config.sync_favorites,
        sync_play_sessions: config.sync_play_sessions,
        sync_saves: config.sync_saves,
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &settings) }
}

/// Only the player can read the file.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_credentials_save(
    host: &RommHost,
    credentials: &RommCredentials,
) -> bool {
    // SAFETY: guaranteed by the caller
    account::save_credentials(host, &unsafe { credentials.get() })
}

/// Forgets the server. `keeps_device`: a later pairing is for the same device.
#[no_mangle]
pub extern "C" fn es_romm_credentials_clear(host: &RommHost, keeps_device: bool) {
    account::clear_credentials(host, keeps_device);
}

#[repr(C)]
pub struct RommServer {
    version: Text,
    /// Nothing if it answered
    error: Text,
    is_reachable: bool,
    can_pair: bool,
}

/// Looks whether there is a server at an address.
///
/// # Safety
/// The text is valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_probe(
    host: &RommHost,
    url: Text,
    allow_self_signed: bool,
    cancel: Option<&AtomicBool>,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &RommServer),
) {
    // SAFETY: guaranteed by the caller
    let found = account::probe(host, unsafe { url.get() }, allow_self_signed, cancel);
    let server = RommServer {
        version: found.version[..].into(),
        error: found.error[..].into(),
        is_reachable: found.is_reachable,
        can_pair: found.can_pair,
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &server) }
}

/// The server that this device is being paired with. `set` receives the credentials at the end of each call.
#[repr(C)]
pub struct RommAccount<'a> {
    host: &'a RommHost,
    url: Text,
    credentials: RommCredentials,
    allow_self_signed: bool,
    cancel: Option<&'a AtomicBool>,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &RommCredentials),
}

impl RommAccount<'_> {
    /// # Safety
    /// The texts are valid, and `set` accepts `out`.
    unsafe fn change<T>(&self, change: impl FnOnce(&mut Account) -> T) -> T {
        // SAFETY: guaranteed by the caller
        let mut account = unsafe {
            Account {
                host: self.host,
                url: self.url.get(),
                allow_self_signed: self.allow_self_signed,
                credentials: self.credentials.get(),
            }
        };
        let result = change(&mut account);
        // SAFETY: guaranteed by the caller
        unsafe { (self.set)(self.out, &RommCredentials::new(&account.credentials)) };
        result
    }
}

/// Asks the server to show its page to the player. False if it cannot, with the reason in `error`.
///
/// # Safety
/// The account is valid, `set` accepts `out`, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_pairing_start(
    account: &RommAccount,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &Invitation),
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    match unsafe { account.change(|paired| paired.start_pairing(account.cancel)) } {
        Ok(found) => {
            // SAFETY: guaranteed by the caller
            unsafe { set(out, &Invitation::new(&found)) };
            true
        }
        Err(wrong) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(error, append)(&wrong) };
            false
        }
    }
}

/// Asks once whether the player accepted the device. `error` is only given with `Failed`.
///
/// # Safety
/// The account and the text are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_pairing_poll(
    account: &RommAccount,
    device_code: Text,
    error: *mut c_void,
    append: Append,
) -> Answer {
    // SAFETY: guaranteed by the caller
    let answer = unsafe { account.change(|paired| paired.poll(device_code.get(), account.cancel)) };
    answer.unwrap_or_else(|wrong| {
        // SAFETY: guaranteed by the caller
        unsafe { sink(error, append)(&wrong) };
        Answer::Failed
    })
}

/// Uses a code that the page of the server gave to the player.
///
/// # Safety
/// The account and the text are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_pairing_exchange(
    account: &RommAccount,
    code: Text,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let result = unsafe { account.change(|paired| paired.exchange(code.get(), account.cancel)) };
    // SAFETY: guaranteed by the caller
    let result = result.map_err(|wrong| unsafe { sink(error, append)(&wrong) });
    result.is_ok()
}

/// Keeps a play session, then sends it in another thread. Nothing if it is not a game of `RomM`. The times are in seconds.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_play_sessions_record(
    host: &'static RommHost,
    game: Text,
    start: i64,
    end: i64,
) {
    // SAFETY: guaranteed by the caller
    sessions::record(host, unsafe { game.get() }, start, end);
}

/// Sends the play sessions that wait, and waits for the server.
#[no_mangle]
pub extern "C" fn es_romm_play_sessions_flush(host: &RommHost) {
    sessions::flush(host);
}

#[no_mangle]
pub extern "C" fn es_romm_play_sessions_flush_in_background(host: &'static RommHost) {
    sessions::flush_in_background(host);
}

/// Stops what is being sent, and waits for its end.
#[no_mangle]
pub extern "C" fn es_romm_play_sessions_stop() {
    sessions::stop();
}

#[no_mangle]
pub extern "C" fn es_romm_play_sessions_pending(host: &RommHost) -> usize {
    sessions::pending(host)
}

/// The device must be paired again to send its play sessions.
#[no_mangle]
pub extern "C" fn es_romm_play_sessions_refused() -> bool {
    sessions::is_refused()
}
