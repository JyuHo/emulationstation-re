//! A match that goes through the server: C++ has the connection to the server, and Rust the one to the game.

use crate::text::{sink, Append, Text};
use crate::versus::{path, FilePrints};
use es_utils::online::Key;
use es_utils::os::AsRawFd;
use es_utils::versus::Versus;
use es_utils::versus_room::{Code, Prints};
use es_utils::versus_stream::Stream;
use es_utils::versus_tunnel::{room, Hello, Tunnel};
use es_utils::versus_watch::{Messages, Watch};
use std::ffi::c_void;
use std::io;
use std::time::Instant;

/// How the game speaks
pub enum Way {
    /// Flycast, with packets
    Packets(Tunnel),
    /// `RetroArch`, with a connection
    Stream(Stream),
}

impl Way {
    fn open(is_flycast: bool, is_host: bool) -> io::Result<(Self, u16)> {
        if is_flycast {
            let tunnel = Tunnel::open()?;
            let port = tunnel.socket().local_addr()?.port();
            return Ok((Way::Packets(tunnel), port));
        }
        let stream = if is_host {
            Stream::host()
        } else {
            Stream::guest()
        }?;
        let port = stream.port()?;
        Ok((Way::Stream(stream), port))
    }
}

/// The end of the tunnel on this computer. `port` is for the game, which goes there; the `RetroArch` of the host listens
/// there. Gives null when it cannot.
#[no_mangle]
pub extern "C" fn es_versus_open_tunnel(
    is_flycast: bool,
    is_host: bool,
    port: &mut u16,
) -> *mut Way {
    let Ok((way, open)) = Way::open(is_flycast, is_host) else {
        return std::ptr::null_mut();
    };
    *port = open;
    Box::into_raw(Box::new(way))
}

/// # Safety
/// `tunnel` comes from `es_versus_open_tunnel` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_tunnel(tunnel: *mut Way) {
    if !tunnel.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(tunnel) });
    }
}

/// What can be read once the game has something to say, until the next call to a function of the tunnel. -1 when there is
/// nothing to wait for.
#[no_mangle]
pub extern "C" fn es_versus_tunnel_socket(tunnel: &Way) -> i32 {
    match tunnel {
        Way::Packets(tunnel) => tunnel.socket().as_raw_fd(),
        Way::Stream(stream) => stream.descriptor().unwrap_or(-1),
    }
}

/// The other player has left, or the server
#[no_mangle]
pub extern "C" fn es_versus_hang_up(tunnel: &mut Way) {
    // Flycast sees by itself that nothing comes any more
    if let Way::Stream(stream) = tunnel {
        stream.hang_up();
    }
}

/// `append` receives the message to send to the other player, if it is time to. Gives how long to wait for the next one, in
/// milliseconds.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_gather(
    tunnel: &mut Way,
    out: *mut c_void,
    append: Append,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    let now = Instant::now();
    let (message, wait) = match tunnel {
        Way::Packets(tunnel) => tunnel.gather(now),
        Way::Stream(stream) => stream.gather(now),
    };
    if let Some(message) = message {
        append(&message);
    }
    // not 0, which would not wait at all
    i32::try_from(wait.as_millis()).map_or(1, |wait| wait.max(1))
}

/// Gives a message of the other player to the game
///
/// # Safety
/// The message is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_receive(tunnel: &mut Way, message: Text) {
    // SAFETY: guaranteed by the caller
    let message = unsafe { message.get() };
    match tunnel {
        Way::Packets(tunnel) => tunnel.receive(message),
        Way::Stream(stream) => stream.receive(message, Instant::now()),
    }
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
