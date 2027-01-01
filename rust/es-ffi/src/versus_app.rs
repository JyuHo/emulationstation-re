//! The remaining rules of the matches: server address and messages, joining a friend's match,
//! cartridges, and the games that ES has.

use crate::text::{append_to_vec, sink, Append, Text};
use crate::versus::FilePrints;
use es_utils::settings_page::Label;
use es_utils::versus::Versus;
use es_utils::versus_app::{self, Piece};
use es_utils::versus_room::Prints;
use std::ffi::c_void;

/// `EsVersusPiece` of `es_rust_versus_app.h`.
#[repr(C)]
pub struct PieceView {
    text: Text,
    is_translated: bool,
}

type Say = unsafe extern "C" fn(out: *mut c_void, piece: PieceView);

fn piece_view(piece: &Piece) -> PieceView {
    PieceView {
        text: (&piece.text[..]).into(),
        is_translated: piece.translated,
    }
}

fn label_view(label: Label) -> PieceView {
    PieceView {
        text: label.text.as_bytes().into(),
        is_translated: label.is_translated,
    }
}

/// # Safety
/// `say` accepts `out`.
unsafe fn emit(pieces: &[Piece], out: *mut c_void, say: Option<Say>) {
    if let Some(say) = say {
        for piece in pieces {
            // SAFETY: guaranteed by the caller; the text is valid during the call
            unsafe { say(out, piece_view(piece)) };
        }
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_server_page(chosen: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let page = versus_app::server_page(unsafe { chosen.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&page) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_server_socket(address: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let socket = versus_app::server_socket(unsafe { address.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&socket) }
}

#[no_mangle]
pub extern "C" fn es_versus_server_explain(status: i64) -> PieceView {
    label_view(versus_app::explain_status(status))
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_socket_explain(reason: Text) -> PieceView {
    // SAFETY: guaranteed by the caller
    label_view(versus_app::explain_socket(unsafe { reason.get() }))
}

/// # Safety
/// The text is valid, and `say` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_not_installed(
    is_flycast: bool,
    core: Text,
    out: *mut c_void,
    say: Option<Say>,
) {
    // SAFETY: guaranteed by the caller
    let pieces = versus_app::not_installed(is_flycast, unsafe { core.get() });
    // SAFETY: guaranteed by the caller
    unsafe { emit(&pieces, out, say) };
}

/// `EsVersusJoinHost` of `es_rust_versus_app.h`.
#[repr(C)]
pub struct JoinHost {
    context: *mut c_void,
    advice: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    read_prints: Option<unsafe extern "C" fn(*mut c_void, *mut FilePrints) -> bool>,
}

struct JoinAdapter<'a> {
    host: Option<&'a JoinHost>,
}

impl versus_app::JoinHost for JoinAdapter<'_> {
    fn advice(&self) -> Vec<u8> {
        let Some(host) = self.host else {
            return Vec::new();
        };
        let Some(callback) = host.advice else {
            return Vec::new();
        };
        let mut out = Vec::new();
        // SAFETY: the host copies its advice into `out` with append_to_vec
        unsafe { callback(host.context, (&raw mut out).cast(), append_to_vec) };
        out
    }

    fn read_prints(&self) -> Option<Prints> {
        let host = self.host?;
        let callback = host.read_prints?;
        let mut prints = FilePrints { game: 0, core: 0 };
        // SAFETY: the host writes the prints when it can read them
        let ok = unsafe { callback(host.context, &raw mut prints) };
        ok.then_some(Prints {
            game: prints.game,
            core: prints.core,
        })
    }
}

#[repr(u8)]
pub enum JoinResult {
    Ok,
    Error,
    Question,
}

/// # Safety
/// The texts are valid; `host` is valid when not null; `say` accepts `out`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_versus_join_check(
    is_flycast: bool,
    name: Text,
    core: Text,
    files_right: bool,
    files_different: bool,
    host: *const JoinHost,
    theirs: FilePrints,
    out: *mut c_void,
    say: Option<Say>,
) -> JoinResult {
    // SAFETY: guaranteed by the caller
    let (name, core) = unsafe { (name.get(), core.get()) };
    // SAFETY: checked non-null before making a reference
    let host = if host.is_null() {
        JoinAdapter { host: None }
    } else {
        // SAFETY: checked non-null above and guaranteed by the caller
        let host = unsafe { &*host };
        JoinAdapter { host: Some(host) }
    };
    let theirs = Prints {
        game: theirs.game,
        core: theirs.core,
    };
    let (kind, pieces) = versus_app::join_check(
        &host,
        is_flycast,
        name,
        core,
        files_right,
        files_different,
        theirs,
    );
    // SAFETY: guaranteed by the caller
    unsafe { emit(&pieces, out, say) };
    match kind {
        versus_app::JoinKind::Ok => JoinResult::Ok,
        versus_app::JoinKind::Error => JoinResult::Error,
        versus_app::JoinKind::Question => JoinResult::Question,
    }
}

/// # Safety
/// The texts are valid; `prints` and `host` are valid when not null; `say` accepts `out`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_versus_refusal(
    is_flycast: bool,
    name: Text,
    core: Text,
    files_right: bool,
    files_different: bool,
    host: *const JoinHost,
    prints: *mut FilePrints,
    out: *mut c_void,
    say: Option<Say>,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, core) = unsafe { (name.get(), core.get()) };
    let host = if host.is_null() {
        JoinAdapter { host: None }
    } else {
        // SAFETY: checked non-null above and guaranteed by the caller
        let host = unsafe { &*host };
        JoinAdapter { host: Some(host) }
    };
    let mut value = if prints.is_null() {
        Prints { game: 0, core: 0 }
    } else {
        // SAFETY: guaranteed by the caller
        let current = unsafe { *prints };
        Prints {
            game: current.game,
            core: current.core,
        }
    };
    let result = versus_app::refusal(
        &host,
        is_flycast,
        name,
        core,
        files_right,
        files_different,
        &mut value,
    );
    if let Some(pieces) = result {
        // SAFETY: guaranteed by the caller
        unsafe { emit(&pieces, out, say) };
        true
    } else {
        if !prints.is_null() {
            // SAFETY: guaranteed by the caller
            unsafe {
                *prints = FilePrints {
                    game: value.game,
                    core: value.core,
                };
            }
        }
        false
    }
}

/// # Safety
/// The text is valid, and `say` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_unknown_game(id: Text, out: *mut c_void, say: Option<Say>) {
    // SAFETY: guaranteed by the caller
    let pieces = versus_app::unknown_game(unsafe { id.get() });
    // SAFETY: guaranteed by the caller
    unsafe { emit(&pieces, out, say) };
}

/// # Safety
/// `say` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_cannot_start(out: *mut c_void, say: Option<Say>) {
    let pieces = versus_app::cannot_start();
    // SAFETY: guaranteed by the caller
    unsafe { emit(&pieces, out, say) };
}

/// # Safety
/// `say` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_nobody_came(out: *mut c_void, say: Option<Say>) {
    let pieces = versus_app::nobody_came();
    // SAFETY: guaranteed by the caller
    unsafe { emit(&pieces, out, say) };
}

/// # Safety
/// `say` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_host_cannot_start(
    error_empty: bool,
    out: *mut c_void,
    say: Option<Say>,
) -> bool {
    match versus_app::host_cannot_start(error_empty) {
        Some(pieces) => {
            // SAFETY: guaranteed by the caller
            unsafe { emit(&pieces, out, say) };
            true
        }
        None => false,
    }
}

/// # Safety
/// `say` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_host_timeout(
    error_empty: bool,
    cancelled: bool,
    out: *mut c_void,
    say: Option<Say>,
) -> bool {
    match versus_app::host_timeout(error_empty, cancelled) {
        Some(pieces) => {
            // SAFETY: guaranteed by the caller
            unsafe { emit(&pieces, out, say) };
            true
        }
        None => false,
    }
}

#[no_mangle]
pub extern "C" fn es_versus_host_room_address() -> Text {
    versus_app::HOST_ROOM_ADDRESS.into()
}

/// # Safety
/// `id` is valid; `versus` points to `count` pointers when count is not 0.
#[no_mangle]
pub unsafe extern "C" fn es_versus_find_by_id(
    id: Text,
    versus: *const *const Versus,
    count: usize,
) -> i64 {
    if count == 0 {
        return -1;
    }
    if versus.is_null() {
        return -1;
    }
    // SAFETY: guaranteed by the caller
    let id = unsafe { id.get() };
    // SAFETY: guaranteed by the caller
    let pointers = unsafe { std::slice::from_raw_parts(versus, count) };
    if pointers.iter().any(|pointer| pointer.is_null()) {
        return -1;
    }
    let list: Vec<&Versus> = pointers
        .iter()
        .map(|pointer| {
            // SAFETY: checked above and guaranteed by the caller
            unsafe { &**pointer }
        })
        .collect();
    versus_app::find_by_id(id, &list).map_or(-1, |index| index as i64)
}

/// # Safety
/// `files` points to `count` valid texts when count is not 0, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_definition_files(
    files: *const Text,
    count: usize,
    out: *mut c_void,
    add: Append,
) {
    if count == 0 || files.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    let files = unsafe { std::slice::from_raw_parts(files, count) };
    let files: Vec<Vec<u8>> = files
        .iter()
        .map(|file| {
            // SAFETY: guaranteed by the caller
            unsafe { file.get() }.to_vec()
        })
        .collect();
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for file in versus_app::definition_files(&files) {
        add(&file);
    }
}

/// # Safety
/// `versus` points to `count` valid pointers when count is not 0, and `order` points to `count`
/// places.
#[no_mangle]
pub unsafe extern "C" fn es_versus_sort_by_name(
    versus: *const *const Versus,
    count: usize,
    order: *mut usize,
) -> bool {
    if count == 0 {
        return true;
    }
    if versus.is_null() || order.is_null() {
        return false;
    }
    // SAFETY: guaranteed by the caller
    let pointers = unsafe { std::slice::from_raw_parts(versus, count) };
    if pointers.iter().any(|pointer| pointer.is_null()) {
        return false;
    }
    let names: Vec<Vec<u8>> = pointers
        .iter()
        .map(|pointer| {
            // SAFETY: checked above and guaranteed by the caller
            unsafe { &**pointer }.name.clone()
        })
        .collect();
    let places = versus_app::sort_by_name(&names);
    // SAFETY: `order` has room for `count` places
    let order = unsafe { std::slice::from_raw_parts_mut(order, count) };
    order.copy_from_slice(&places);
    true
}

/// `EsVersusGamesHost` of `es_rust_versus_app.h`.
#[repr(C)]
pub struct GamesHost {
    context: *mut c_void,
    system_count: Option<unsafe extern "C" fn(*mut c_void) -> usize>,
    system_at: Option<unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void>,
    is_game_system: Option<unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool>,
    is_collection: Option<unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool>,
    has_root: Option<unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool>,
    has_platform_id: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, u32) -> bool>,
    list_files: Option<unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool>,
    file_count: Option<unsafe extern "C" fn(*mut c_void) -> usize>,
    file_at: Option<unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void>,
    is_remote: Option<unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool>,
    file_path: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append)>,
    file_is_right: Option<unsafe extern "C" fn(*mut c_void, *const Versus, *mut c_void) -> bool>,
}

struct GamesAdapter<'a> {
    host: Option<&'a GamesHost>,
}

impl GamesAdapter<'_> {
    fn context(&self) -> *mut c_void {
        self.host.map_or(std::ptr::null_mut(), |host| host.context)
    }
}

impl versus_app::GamesHost for GamesAdapter<'_> {
    type System = *mut c_void;
    type File = *mut c_void;

    fn system_count(&self) -> usize {
        self.host
            .and_then(|host| host.system_count)
            .map_or(0, |callback| {
                // SAFETY: guaranteed by the host
                unsafe { callback(self.context()) }
            })
    }

    fn system_at(&self, index: usize) -> Option<Self::System> {
        let callback = self.host?.system_at?;
        // SAFETY: guaranteed by the host
        let system = unsafe { callback(self.context(), index) };
        (!system.is_null()).then_some(system)
    }

    fn is_game_system(&self, system: Self::System) -> bool {
        self.host
            .and_then(|host| host.is_game_system)
            .is_some_and(|callback| {
                // SAFETY: guaranteed by the host
                unsafe { callback(self.context(), system) }
            })
    }

    fn is_collection(&self, system: Self::System) -> bool {
        self.host
            .and_then(|host| host.is_collection)
            .is_some_and(|callback| {
                // SAFETY: guaranteed by the host
                unsafe { callback(self.context(), system) }
            })
    }

    fn has_root(&self, system: Self::System) -> bool {
        self.host
            .and_then(|host| host.has_root)
            .is_some_and(|callback| {
                // SAFETY: guaranteed by the host
                unsafe { callback(self.context(), system) }
            })
    }

    fn has_platform_id(&self, system: Self::System, platform: u32) -> bool {
        self.host
            .and_then(|host| host.has_platform_id)
            .is_some_and(|callback| {
                // SAFETY: guaranteed by the host
                unsafe { callback(self.context(), system, platform) }
            })
    }

    fn files(&self, system: Self::System) -> Vec<Self::File> {
        let Some(host) = self.host else {
            return Vec::new();
        };
        let Some(list_files) = host.list_files else {
            return Vec::new();
        };
        // SAFETY: guaranteed by the host
        if !unsafe { list_files(host.context, system) } {
            return Vec::new();
        }
        let count = host.file_count.map_or(0, |callback| {
            // SAFETY: guaranteed by the host
            unsafe { callback(host.context) }
        });
        let Some(file_at) = host.file_at else {
            return Vec::new();
        };
        let mut files = Vec::with_capacity(count);
        for index in 0..count {
            // SAFETY: guaranteed by the host
            let file = unsafe { file_at(host.context, index) };
            if !file.is_null() {
                files.push(file);
            }
        }
        files
    }

    fn is_remote(&self, file: Self::File) -> bool {
        self.host
            .and_then(|host| host.is_remote)
            .is_some_and(|callback| {
                // SAFETY: guaranteed by the host
                unsafe { callback(self.context(), file) }
            })
    }

    fn file_path(&self, file: Self::File) -> Vec<u8> {
        let Some(host) = self.host else {
            return Vec::new();
        };
        let Some(callback) = host.file_path else {
            return Vec::new();
        };
        let mut path = Vec::new();
        // SAFETY: the callback appends the path to `path` with append_to_vec
        unsafe {
            callback(host.context, file, (&raw mut path).cast(), append_to_vec);
        }
        path
    }

    fn file_is_right(&self, versus: &Versus, file: Self::File) -> bool {
        self.host
            .and_then(|host| host.file_is_right)
            .is_some_and(|callback| {
                // SAFETY: guaranteed by the host
                unsafe { callback(self.context(), std::ptr::from_ref(versus), file) }
            })
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_cartridge_title(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let title = versus_app::title(unsafe { path.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&title) }
}

/// # Safety
/// `versus` and `host` are valid; the callbacks follow the contract of `EsVersusGamesHost`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_find_arcade(
    versus: *const Versus,
    host: *const GamesHost,
) -> *mut c_void {
    if versus.is_null() || host.is_null() {
        return std::ptr::null_mut();
    }
    // SAFETY: checked non-null and guaranteed by the caller
    let (versus, host) = unsafe { (&*versus, &*host) };
    let adapter = GamesAdapter { host: Some(host) };
    versus_app::find_arcade(versus, &adapter).unwrap_or(std::ptr::null_mut())
}

/// # Safety
/// `versus` and `host` are valid; the callbacks follow the contract of `EsVersusGamesHost`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_find_cartridge(
    versus: *const Versus,
    host: *const GamesHost,
) -> *mut c_void {
    if versus.is_null() || host.is_null() {
        return std::ptr::null_mut();
    }
    // SAFETY: checked non-null and guaranteed by the caller
    let (versus, host) = unsafe { (&*versus, &*host) };
    let adapter = GamesAdapter { host: Some(host) };
    versus_app::find_cartridge(versus, &adapter).unwrap_or(std::ptr::null_mut())
}

/// # Safety
/// `versus` and `host` are valid; the callbacks follow the contract of `EsVersusGamesHost`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_find_game(
    versus: *const Versus,
    host: *const GamesHost,
) -> *mut c_void {
    if versus.is_null() || host.is_null() {
        return std::ptr::null_mut();
    }
    // SAFETY: checked non-null and guaranteed by the caller
    let (versus, host) = unsafe { (&*versus, &*host) };
    let adapter = GamesAdapter { host: Some(host) };
    versus_app::find_game(versus, &adapter).unwrap_or(std::ptr::null_mut())
}

/// # Safety
/// The text is valid; `versus` points to `count` valid pointers when count is not 0; `host` is
/// valid; `game` is written when not null.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_versus_find_in_list(
    room_game: Text,
    room_prints: FilePrints,
    versus: *const *const Versus,
    count: usize,
    host: *const GamesHost,
    game: *mut *mut c_void,
) -> i64 {
    if !game.is_null() {
        // SAFETY: guaranteed by the caller
        unsafe { *game = std::ptr::null_mut() };
    }
    if count == 0 {
        return -1;
    }
    if versus.is_null() || host.is_null() {
        return -1;
    }
    // SAFETY: guaranteed by the caller
    let pointers = unsafe { std::slice::from_raw_parts(versus, count) };
    if pointers.iter().any(|pointer| pointer.is_null()) {
        return -1;
    }
    let list: Vec<&Versus> = pointers
        .iter()
        .map(|pointer| {
            // SAFETY: checked above and guaranteed by the caller
            unsafe { &**pointer }
        })
        .collect();
    // SAFETY: guaranteed by the caller
    let room_game = unsafe { room_game.get() };
    let prints = Prints {
        game: room_prints.game,
        core: room_prints.core,
    };
    // SAFETY: guaranteed by the caller
    let host = unsafe { &*host };
    let adapter = GamesAdapter { host: Some(host) };
    match versus_app::find_in_list(room_game, prints, &list, &adapter) {
        Some((index, found)) => {
            if !game.is_null() {
                // SAFETY: guaranteed by the caller
                unsafe { *game = found.unwrap_or(std::ptr::null_mut()) };
            }
            index as i64
        }
        None => -1,
    }
}
