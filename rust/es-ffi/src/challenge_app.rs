//! The remaining rules of the challenges: server address and cache, folders of definitions,
//! order, sent run, and the game of the player.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::case;
use es_utils::challenge::Challenge;
use es_utils::challenge_app::{self, SentRun};
use es_utils::compare;
use es_utils::path;
use es_utils::versus::Versus;
use std::ffi::c_void;

/// `EsChallengesFindHost` of `es_rust_challenge_app.h`.
#[repr(C)]
pub struct FindHost {
    context: *mut c_void,
    versus_list: Option<unsafe extern "C" fn(*mut c_void, *mut usize) -> *const *const Versus>,
    find_versus_game: Option<unsafe extern "C" fn(*mut c_void, *const Versus) -> *mut c_void>,
    list_files: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
    file_count: Option<unsafe extern "C" fn(*mut c_void) -> usize>,
    file_at: Option<unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void>,
    is_remote: Option<unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool>,
    file_path: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append)>,
}

/// `EsChallengesVersionHost` of `es_rust_challenge_app.h`.
#[repr(C)]
pub struct VersionHost {
    context: *mut c_void,
    versus_list: Option<unsafe extern "C" fn(*mut c_void, *mut usize) -> *const *const Versus>,
    versus_files_right: Option<unsafe extern "C" fn(*mut c_void, *const Versus) -> bool>,
    md5: Option<unsafe extern "C" fn(*mut c_void, bool, *mut c_void, Append)>,
}

/// # Safety
/// `ptr` points to `count` pointers, or is null when count is 0. Each non-null pointer is valid
/// during 'a.
unsafe fn versus_slice<'a>(ptr: *const *const Versus, count: usize) -> Vec<&'a Versus> {
    if count == 0 || ptr.is_null() {
        return Vec::new();
    }
    // SAFETY: guaranteed by the caller
    let pointers = unsafe { std::slice::from_raw_parts(ptr, count) };
    pointers
        .iter()
        .copied()
        .filter(|pointer| !pointer.is_null())
        .map(|pointer| {
            // SAFETY: guaranteed by the caller and checked non-null above
            unsafe { &*pointer }
        })
        .collect()
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_cache_path(
    cache_root: Text,
    server_url: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (cache_root, server_url) = unsafe { (cache_root.get(), server_url.get()) };
    let path = challenge_app::cache_path(cache_root, server_url);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_normalize_url(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let url = unsafe { url.get() };
    let normalized = challenge_app::normalize_url(url);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&normalized) }
}

/// Gives each selected file to `add`, as one item.
///
/// # Safety
/// `paths` points to `count` valid texts when count is not 0, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_json_files(
    paths: *const Text,
    count: usize,
    out: *mut c_void,
    add: Append,
) {
    if count == 0 || paths.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    let paths = unsafe { std::slice::from_raw_parts(paths, count) };
    let files: Vec<Vec<u8>> = paths
        .iter()
        .map(|path| {
            // SAFETY: guaranteed by the caller
            unsafe { path.get() }.to_vec()
        })
        .collect();
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for file in challenge_app::json_files(&files) {
        add(&file);
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_challenges_send_body(
    key: Text,
    player: Text,
    score: i64,
    seconds: i64,
    finished: bool,
    time: i64,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key, player) = unsafe { (key.get(), player.get()) };
    let body = challenge_app::send_body(&SentRun {
        key,
        player,
        score,
        seconds,
        finished,
        time,
    });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&body) }
}

/// Writes the places of the kept definitions and returns how many. A null pointer or a null item
/// gives 0.
///
/// # Safety
/// `items` points to `count` valid challenge pointers when count is not 0, and `out` points to
/// `count` places.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_order(
    items: *const *const Challenge,
    count: usize,
    out: *mut usize,
) -> usize {
    if count == 0 {
        return 0;
    }
    if items.is_null() || out.is_null() {
        return 0;
    }
    // SAFETY: guaranteed by the caller
    let pointers = unsafe { std::slice::from_raw_parts(items, count) };
    if pointers.iter().any(|pointer| pointer.is_null()) {
        return 0;
    }
    let challenges: Vec<&Challenge> = pointers
        .iter()
        .map(|pointer| {
            // SAFETY: checked above and guaranteed by the caller
            unsafe { &**pointer }
        })
        .collect();
    let order = challenge_app::order_challenges(&challenges);
    // SAFETY: `out` has room for `count` places and order has at most count items
    let out = unsafe { std::slice::from_raw_parts_mut(out, order.len()) };
    for (place, index) in out.iter_mut().zip(order) {
        *place = index;
    }
    out.len()
}

/// The game of the challenge, or null. `knownGame` and the scan of the files of the system are
/// both done by `challenge_app`, with the host listing the loaded games and the files.
///
/// # Safety
/// `challenge` and `host` are valid during the call, and their callbacks follow the contract of
/// `EsChallengesFindHost`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_find_game(
    challenge: *const Challenge,
    host: *const FindHost,
) -> *mut c_void {
    if challenge.is_null() || host.is_null() {
        return std::ptr::null_mut();
    }
    // SAFETY: checked non-null and guaranteed by the caller
    let (challenge, host) = unsafe { (&*challenge, &*host) };

    if challenge.hashes.is_empty() {
        if let Some(list) = host.versus_list {
            let mut count = 0;
            // SAFETY: guaranteed by the host
            let pointer = unsafe { list(host.context, &raw mut count) };
            // SAFETY: guaranteed by the host
            let games = unsafe { versus_slice(pointer, count) };
            let known = challenge_app::known_game_index(
                &challenge.system,
                &challenge.games,
                games
                    .iter()
                    .map(|versus| (versus.system.as_slice(), versus.games.as_slice())),
            );
            if let Some(index) = known {
                return match host.find_versus_game {
                    // SAFETY: guaranteed by the host
                    Some(find) => unsafe { find(host.context, games[index]) },
                    None => std::ptr::null_mut(),
                };
            }
        }
    }

    let Some(list_files) = host.list_files else {
        return std::ptr::null_mut();
    };
    // SAFETY: guaranteed by the host
    if !unsafe { list_files(host.context, (&challenge.system[..]).into()) } {
        return std::ptr::null_mut();
    }
    let count = host.file_count.map_or(0, |callback| {
        // SAFETY: guaranteed by the host
        unsafe { callback(host.context) }
    });
    let (Some(file_at), Some(is_remote), Some(file_path)) =
        (host.file_at, host.is_remote, host.file_path)
    else {
        return std::ptr::null_mut();
    };
    for name in &challenge.games {
        for index in 0..count {
            // SAFETY: guaranteed by the host
            let file = unsafe { file_at(host.context, index) };
            if file.is_null() {
                continue;
            }
            // SAFETY: guaranteed by the host
            if unsafe { is_remote(host.context, file) } {
                continue;
            }
            let mut path = Vec::new();
            // SAFETY: guaranteed by the host; append_to_vec appends to `path`
            unsafe {
                file_path(host.context, file, (&raw mut path).cast(), append_to_vec);
            }
            if compare::compare_ignore_case(path::stem(&path), name) == 0 {
                return file;
            }
        }
    }
    std::ptr::null_mut()
}

/// Whether the game is the right version of the challenge: the known game's files when there is
/// no MD5, otherwise the MD5 of the archive or of the file. Null pointers give false.
///
/// # Safety
/// `challenge` and `host` are valid during the call, and their callbacks follow the contract of
/// `EsChallengesVersionHost`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_is_right_version(
    challenge: *const Challenge,
    host: *const VersionHost,
) -> bool {
    if challenge.is_null() || host.is_null() {
        return false;
    }
    // SAFETY: checked non-null and guaranteed by the caller
    let (challenge, host) = unsafe { (&*challenge, &*host) };
    if challenge.hashes.is_empty() {
        let Some(list) = host.versus_list else {
            return true;
        };
        let mut count = 0;
        // SAFETY: guaranteed by the host
        let pointer = unsafe { list(host.context, &raw mut count) };
        // SAFETY: guaranteed by the host
        let games = unsafe { versus_slice(pointer, count) };
        let known = challenge_app::known_game_index(
            &challenge.system,
            &challenge.games,
            games
                .iter()
                .map(|versus| (versus.system.as_slice(), versus.games.as_slice())),
        );
        return match (known, host.versus_files_right) {
            (Some(index), Some(check)) => {
                // SAFETY: guaranteed by the host
                unsafe { check(host.context, games[index]) }
            }
            _ => true,
        };
    }
    let Some(md5) = host.md5 else {
        return false;
    };
    challenge_app::right_version_hashes(&challenge.hashes, |in_archive| {
        let mut sum = Vec::new();
        // SAFETY: guaranteed by the host; append_to_vec appends the sum to `sum`
        unsafe {
            md5(
                host.context,
                in_archive,
                (&raw mut sum).cast(),
                append_to_vec,
            );
        }
        case::lower(&sum)
    })
}
