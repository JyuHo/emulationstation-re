//! A match goes through the server, so that nobody sees the address of the other player: the game speaks to ES, which
//! gives what it says to the server.

use super::{server, Host, Message, Reason, Socket};
use crate::host::Level;
use crate::os::{AsRawFd, RawFd};
use crate::versus_room::Code;
use crate::versus_stream::Stream;
use crate::versus_tunnel::{self as packets, room, Hello};
use std::io;
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

/// Between two signs of life
const QUIET: Duration = Duration::from_secs(30);
/// When there is no game yet
const PATIENCE: Duration = Duration::from_millis(100);

fn lock<T>(shared: &Mutex<T>) -> MutexGuard<'_, T> {
    shared.lock().unwrap_or_else(PoisonError::into_inner)
}

/// How the game speaks
pub enum Way {
    /// Flycast, with packets
    Packets(packets::Tunnel),
    /// `RetroArch`, with a connection
    Stream(Stream),
}

impl Way {
    /// Gives the port for the game: it goes there, or the `RetroArch` of the host listens there
    pub fn open(is_flycast: bool, is_host: bool) -> io::Result<(Self, u16)> {
        if is_flycast {
            let tunnel = packets::Tunnel::open()?;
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

    /// What can be read once the game has something to say
    pub fn socket(&self) -> Option<RawFd> {
        match self {
            Way::Packets(tunnel) => Some(tunnel.socket().as_raw_fd()),
            Way::Stream(stream) => stream.descriptor(),
        }
    }

    /// The other player has left, or the server
    pub fn hang_up(&mut self) {
        // Flycast sees by itself that nothing comes any more
        if let Way::Stream(stream) = self {
            stream.hang_up();
        }
    }

    /// The message to send to the other player, if it is time to, and how long to wait for the next one
    pub fn gather(&mut self, now: Instant) -> (Option<Vec<u8>>, Duration) {
        match self {
            Way::Packets(tunnel) => tunnel.gather(now),
            Way::Stream(stream) => stream.gather(now),
        }
    }

    /// Gives a message of the other player to the game
    pub fn receive(&mut self, message: &[u8]) {
        match self {
            Way::Packets(tunnel) => tunnel.receive(message),
            Way::Stream(stream) => stream.receive(message, Instant::now()),
        }
    }
}

/// What the work of a match and the thread of its connection give to each other
#[derive(Default)]
struct Mail {
    /// What the other player receives each time they come
    offer: Vec<u8>,
    to_send: Vec<Vec<u8>>,
    /// What they said last
    hello: Option<Vec<u8>>,
    /// Why the connection has ended
    error: Option<Reason>,
}

#[derive(Default)]
struct Shared {
    stops: AtomicBool,
    mail: Mutex<Mail>,
    game: Mutex<Option<Way>>,
}

/// Works in its own thread, until it is dropped.
pub struct Tunnel {
    shared: Arc<Shared>,
    is_host: bool,
    thread: Option<JoinHandle<()>>,
}

impl Tunnel {
    pub fn open(host: &'static dyn Host, code: &Code, is_host: bool) -> io::Result<Self> {
        let side = if is_host { "host" } else { "join" };
        let path = format!("/v1/relay?room={}&side={side}", room(code));
        let shared = Arc::new(Shared::default());
        let own = Arc::clone(&shared);
        let thread = thread::Builder::new()
            .name("versus tunnel".into())
            .spawn(move || own.run(host, &path))?;
        Ok(Tunnel {
            shared,
            is_host,
            thread: Some(thread),
        })
    }

    /// Once both players agree on the game. Gives the port for it on this computer
    pub fn open_game(&self, is_flycast: bool) -> io::Result<u16> {
        let (way, port) = Way::open(is_flycast, self.is_host)?;
        *lock(&self.shared.game) = Some(way);
        Ok(port)
    }

    pub fn offer(&self, hello: Vec<u8>) {
        lock(&self.shared.mail).offer = hello;
    }

    pub fn send(&self, hello: Vec<u8>) {
        lock(&self.shared.mail).to_send.push(hello);
    }

    /// What the other player said, once. An error when the connection has ended
    pub fn take_hello(&self) -> Result<Option<Vec<u8>>, Reason> {
        let mut mail = lock(&self.shared.mail);
        match (mail.hello.take(), &mail.error) {
            (None, Some(error)) => Err(error.clone()),
            (hello, _) => Ok(hello),
        }
    }
}

impl Drop for Tunnel {
    fn drop(&mut self) {
        self.shared.stops.store(true, SeqCst);
        if let Some(thread) = self.thread.take() {
            // a panic there was already printed
            drop(thread.join());
        }
    }
}

impl Shared {
    fn run(&self, host: &dyn Host, path: &str) {
        let address = [&server::socket_address(host), path.as_bytes()].concat();
        // the server knows the players who have a profile
        let key = super::profile(host).and_then(|profile| profile.key);
        let token = key.map_or(Vec::new(), |key| key.token());
        let mut server = match host.connect(&address, &token, &self.stops) {
            Ok(server) => server,
            Err((status, why)) => {
                let mut reason = Reason::new();
                if !self.stops.load(SeqCst) {
                    let line = format!("Versus: relay: {status} ");
                    host.log(Level::Warning, &[line.as_bytes(), &why].concat());
                    reason = server::explain(host, status);
                }
                lock(&self.mail).error = Some(reason);
                return;
            }
        };
        let mut alive = Instant::now();
        while !self.stops.load(SeqCst) {
            if let Err(reason) = self.exchange(host, &mut *server) {
                lock(&self.mail).error = Some(reason);
                self.hang_up();
                return;
            }
            if alive.elapsed() >= QUIET {
                alive = Instant::now();
                server.keep_alive();
            }
        }
    }

    fn hang_up(&self) {
        if let Some(game) = &mut *lock(&self.game) {
            game.hang_up();
        }
    }

    /// One turn. An error when the connection has ended
    fn exchange(&self, host: &dyn Host, server: &mut dyn Socket) -> Result<(), Reason> {
        let mut messages = std::mem::take(&mut lock(&self.mail).to_send);
        let (packets, wait) = match &mut *lock(&self.game) {
            Some(game) => game.gather(Instant::now()),
            None => (None, PATIENCE),
        };
        messages.extend(packets);
        for message in messages {
            if !server.send(&message) {
                return Err(server::explain_end(host, b""));
            }
        }
        let game = lock(&self.game).as_ref().and_then(Way::socket);
        // not 0, which would not wait at all
        server.wait(game, wait.max(Duration::from_millis(1)));
        self.receive(host, server)
    }

    /// Everything that has arrived
    fn receive(&self, host: &dyn Host, server: &mut dyn Socket) -> Result<(), Reason> {
        loop {
            match server.receive() {
                Message::Nothing => return Ok(()),
                Message::Closed(reason) => {
                    host.log(Level::Info, b"Versus: the server closed the relay");
                    return Err(server::explain_end(host, &reason));
                }
                Message::Text(text) => self.meet(text == b"both"),
                Message::Packets(message) if Hello::read(&message).is_some() => {
                    lock(&self.mail).hello = Some(message);
                }
                Message::Packets(message) => {
                    if let Some(game) = &mut *lock(&self.game) {
                        game.receive(&message);
                    }
                }
            }
        }
    }

    /// The server says when the other player comes and goes
    fn meet(&self, is_there: bool) {
        let mut mail = lock(&self.mail);
        mail.hello = None; // from who was there before
        if is_there && !mail.offer.is_empty() {
            let offer = mail.offer.clone();
            mail.to_send.push(offer);
        }
        drop(mail);
        if !is_there {
            self.hang_up();
        }
    }
}
