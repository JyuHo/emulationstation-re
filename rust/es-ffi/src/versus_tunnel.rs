//! A match of Flycast, which goes through the server: C++ has the connection to the server, and Rust the one to Flycast.

use crate::text::{sink, Append, Text};
use crate::versus::{path, FilePrints};
use es_utils::online::Key;
use es_utils::versus::Versus;
use es_utils::versus_room::{Code, Prints};
use es_utils::versus_tunnel::{room, Hello, Tunnel};
use es_utils::versus_watch::{Messages, Watch};
use std::ffi::c_void;
use std::os::fd::AsRawFd;
use std::time::Instant;

/// The end of the tunnel on this computer: `port` is for Flycast, and `socket` can be read when it has sent something. Gives
/// null when it cannot.
#[no_mangle]
pub extern "C" fn es_versus_open_tunnel(port: &mut u16, socket: &mut i32) -> *mut Tunnel {
    let Ok(tunnel) = Tunnel::open() else {
        return std::ptr::null_mut();
    };
    let Ok(address) = tunnel.socket().local_addr() else {
        return std::ptr::null_mut();
    };
    *port = address.port();
    *socket = tunnel.socket().as_raw_fd();
    Box::into_raw(Box::new(tunnel))
}

/// # Safety
/// `tunnel` comes from `es_versus_open_tunnel` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_tunnel(tunnel: *mut Tunnel) {
    if !tunnel.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(tunnel) });
    }
}

/// `append` receives the message to send to the other player, if it is time to. Gives how long to wait for the next one, in
/// milliseconds.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_gather(
    tunnel: &mut Tunnel,
    out: *mut c_void,
    append: Append,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    let (message, wait) = tunnel.gather(Instant::now());
    if let Some(message) = message {
        append(&message);
    }
    // not 0, which would not wait at all
    i32::try_from(wait.as_millis()).map_or(1, |wait| wait.max(1))
}

/// Gives a message of the other player to Flycast
///
/// # Safety
/// The message is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_receive(tunnel: &Tunnel, message: Text) {
    // SAFETY: guaranteed by the caller
    tunnel.receive(unsafe { message.get() });
}

/// The room of a code on the server, or nothing when it is not a code
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_relay_room(code: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (code, mut append) = unsafe { (code.get(), sink(out, append)) };
    if let Some(code) = Code::read(code) {
        append(room(&code).as_bytes());
    }
}

/// How the server knows the player, or nothing when it is not a key
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_token(key: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (key, mut append) = unsafe { (key.get(), sink(out, append)) };
    if let Some(key) = Key::read(key) {
        append(&key.token());
    }
}

/// What both players say before the game starts. The text is in the message that was read.
#[repr(C)]
pub struct VersusHello {
    is_ready: bool,
    prints: FilePrints,
    /// The id of the definition
    game: Text,
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_write_hello(
    hello: &VersusHello,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (game, mut append) = unsafe { (hello.game.get(), sink(out, append)) };
    let FilePrints { game: rom, core } = hello.prints;
    let hello = Hello {
        is_ready: hello.is_ready,
        prints: Prints { game: rom, core },
        game,
    };
    append(&hello.write());
}

/// False when the message is something else
///
/// # Safety
/// The message is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_read_hello(message: Text, hello: &mut VersusHello) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(read) = Hello::read(unsafe { message.get() }) else {
        return false;
    };
    *hello = VersusHello {
        is_ready: read.is_ready,
        prints: read.prints.into(),
        game: read.game.into(),
    };
    true
}

/// As `es_versus_watch`, for Flycast: `folder` is where its script writes.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_watch_script(
    versus: &Versus,
    folder: Text,
    side: usize,
    started: Text,
    won: Text,
    lost: Text,
    draw: Text,
) -> *mut Watch {
    // SAFETY: guaranteed by the caller
    let (folder, messages) = unsafe {
        let messages = Messages {
            started: started.get().to_vec(),
            won: won.get().to_vec(),
            lost: lost.get().to_vec(),
            draw: draw.get().to_vec(),
        };
        (path(folder.get()), messages)
    };
    let duel = versus.duel.as_ref();
    let watch = duel.and_then(|duel| Watch::start_script(duel, folder, side, messages).ok());
    watch.map_or(std::ptr::null_mut(), |watch| Box::into_raw(Box::new(watch)))
}
