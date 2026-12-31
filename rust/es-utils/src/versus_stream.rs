//! A match of `RetroArch` goes through the server too, so that nobody learns the address of the other player. `RetroArch`
//! speaks on a connection, where nothing can be lost: this gives its bytes to ES, which sends them in messages, and the ES
//! of the other player gives them to its own `RetroArch`.

use crate::os::{AsRawFd, RawFd};
use crate::versus_tunnel::{GAP, LARGEST, PATIENCE};
use std::io::{self, ErrorKind, Read, Write};
use std::net::{Ipv4Addr, TcpListener, TcpStream};
use std::time::{Duration, Instant};

/// The first byte of a message
pub const STREAM: u8 = 2;

/// The parts of a message: what it is, the number of the connection, the length, then the bytes
const HEADER: usize = 4;
const OPEN: u8 = 0;
const DATA: u8 = 1;
const CLOSE: u8 = 2;

/// Below, reading waits for the next message
const SMALLEST: usize = 256;
/// The game of the host needs time to start
const START: Duration = Duration::from_secs(60);
/// While `RetroArch` does not take what it has to
const SOON: Duration = Duration::from_millis(5);
/// Far more than the whole state of a game
const MOST_LATE: usize = 32 * 1024 * 1024;

/// How `RetroArch` is reached on this computer
enum Side {
    /// The one of the host listens there; a connection is tried until then
    Host { port: u16, until: Option<Instant> },
    /// The one of the guest comes here
    Guest(TcpListener),
}

pub struct Stream {
    side: Side,
    game: Option<TcpStream>,
    /// Of the connection: the end of an old one can arrive after the start of the next one
    number: u8,
    /// For the other player
    message: Vec<u8>,
    sent: Option<Instant>,
    /// For the game, which was not ready for it
    late: Vec<u8>,
    /// The other side has ended the connection: it stops once `late` is given
    ends: bool,
}

/// The parts of a message
struct Parts<'a>(&'a [u8]);

impl<'a> Iterator for Parts<'a> {
    type Item = (u8, u8, &'a [u8]);

    fn next(&mut self) -> Option<Self::Item> {
        let (&[kind, number, a, b], rest) = self.0.split_first_chunk::<HEADER>()?;
        let (bytes, rest) = rest.split_at_checked(usize::from(u16::from_be_bytes([a, b])))?;
        self.0 = rest;
        Some((kind, number, bytes))
    }
}

fn is_later(why: &io::Error) -> bool {
    matches!(why.kind(), ErrorKind::WouldBlock | ErrorKind::Interrupted)
}

fn prepare(game: TcpStream) -> io::Result<TcpStream> {
    game.set_nonblocking(true)?;
    game.set_nodelay(true)?;
    Ok(game)
}

impl Stream {
    fn new(side: Side) -> Self {
        Self {
            side,
            game: None,
            number: 0,
            message: Vec::new(),
            sent: None,
            late: Vec::new(),
            ends: false,
        }
    }

    /// For the player whose `RetroArch` listens. The port is a free one.
    pub fn host() -> io::Result<Self> {
        let port = TcpListener::bind((Ipv4Addr::LOCALHOST, 0))?
            .local_addr()?
            .port();
        Ok(Self::new(Side::Host { port, until: None }))
    }

    pub fn guest() -> io::Result<Self> {
        let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0))?;
        listener.set_nonblocking(true)?;
        Ok(Self::new(Side::Guest(listener)))
    }

    /// Where `RetroArch` must listen, or go
    pub fn port(&self) -> io::Result<u16> {
        match &self.side {
            Side::Host { port, .. } => Ok(*port),
            Side::Guest(listener) => Ok(listener.local_addr()?.port()),
        }
    }

    /// What can be read when there is something to do. None while nothing more can be taken.
    pub fn descriptor(&self) -> Option<RawFd> {
        if self.room() < SMALLEST {
            return None;
        }
        match (&self.game, &self.side) {
            (Some(game), _) => Some(game.as_raw_fd()),
            (None, Side::Guest(listener)) => Some(listener.as_raw_fd()),
            (None, Side::Host { .. }) => None,
        }
    }

    /// How much the next message can still take
    fn room(&self) -> usize {
        LARGEST.saturating_sub(self.message.len() + 1 + HEADER)
    }

    fn write(&mut self, kind: u8, bytes: &[u8]) {
        let Ok(length) = u16::try_from(bytes.len()) else {
            return;
        };
        if self.message.is_empty() {
            self.message.push(STREAM);
        }
        self.message.extend([kind, self.number]);
        self.message.extend(length.to_be_bytes());
        self.message.extend(bytes);
    }

    /// The game has left, or cannot be reached
    fn end(&mut self) {
        self.hang_up();
        self.write(CLOSE, &[]);
    }

    /// The other player has left
    pub fn hang_up(&mut self) {
        self.game = None;
        self.late.clear();
        self.ends = false;
        if let Side::Host { until, .. } = &mut self.side {
            *until = None;
        }
    }

    fn connect(&mut self, now: Instant) {
        match &mut self.side {
            Side::Guest(listener) => {
                let Some(game) = listener
                    .accept()
                    .ok()
                    .and_then(|(game, _)| prepare(game).ok())
                else {
                    return;
                };
                // RetroArch may have started again
                self.hang_up();
                self.number = self.number.wrapping_add(1);
                self.game = Some(game);
                self.write(OPEN, &[]);
            }
            Side::Host { port, until } => {
                let Some(end) = *until else {
                    return;
                };
                // on the same computer, the answer comes at once
                let game = TcpStream::connect((Ipv4Addr::LOCALHOST, *port)).and_then(prepare);
                // when nobody listens, the system can connect a port to itself
                let game = game.ok().filter(|game| {
                    let ends = (game.local_addr().ok(), game.peer_addr().ok());
                    ends.0 != ends.1
                });
                if let Some(game) = game {
                    *until = None;
                    self.game = Some(game);
                } else if now > end {
                    self.end();
                }
            }
        }
    }

    /// Gives to the game what waits for it
    fn give(&mut self) {
        let Some(game) = &mut self.game else {
            return;
        };
        while !self.late.is_empty() {
            match game.write(&self.late) {
                Ok(length) if length > 0 => drop(self.late.drain(..length)),
                Err(why) if is_later(&why) => return,
                _ => return self.end(),
            }
        }
        if self.ends {
            self.hang_up();
        }
    }

    fn take(&mut self) {
        let mut bytes = [0; LARGEST];
        while self.room() >= SMALLEST {
            let room = self.room();
            let Some(game) = &mut self.game else {
                return;
            };
            match game.read(&mut bytes[..room]) {
                Ok(length) if length > 0 => self.write(DATA, &bytes[..length]),
                Err(why) if is_later(&why) => return,
                _ => return self.end(),
            }
        }
    }

    /// Gives the message when it is time to send it, and how long to wait for the next one
    pub fn gather(&mut self, now: Instant) -> (Option<Vec<u8>>, Duration) {
        self.connect(now);
        self.give();
        self.take();
        let patience = if self.late.is_empty() { PATIENCE } else { SOON };
        if self.message.is_empty() {
            return (None, patience);
        }
        let since = self.sent.map_or(GAP, |sent| now - sent);
        if since < GAP {
            return (None, patience.min(GAP - since));
        }
        self.sent = Some(now);
        (Some(std::mem::take(&mut self.message)), patience)
    }

    /// Takes a message of the other player
    pub fn receive(&mut self, message: &[u8], now: Instant) {
        let Some((&STREAM, parts)) = message.split_first() else {
            return;
        };
        for (kind, number, bytes) in Parts(parts) {
            if kind == OPEN {
                self.open(number, now);
            } else if number != self.number {
                // of a connection that has ended
            } else if kind == CLOSE {
                self.ends = true;
            } else if self.is_wanted() {
                self.late.extend(bytes);
            }
        }
        if self.late.len() > MOST_LATE || (self.ends && self.game.is_none()) {
            self.end();
        }
        self.give();
    }

    /// Only the guest starts a connection
    fn open(&mut self, number: u8, now: Instant) {
        if matches!(self.side, Side::Host { .. }) {
            self.hang_up();
            self.number = number;
            if let Side::Host { until, .. } = &mut self.side {
                *until = Some(now + START);
            }
        }
    }

    /// Is there a game for these bytes, or will there be one?
    const fn is_wanted(&self) -> bool {
        self.game.is_some() || matches!(self.side, Side::Host { until: Some(_), .. })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::thread;

    /// Two players, and the server between them
    struct Match {
        host: Stream,
        guest: Stream,
        now: Instant,
    }

    impl Match {
        fn new() -> Self {
            Self {
                host: Stream::host().unwrap(),
                guest: Stream::guest().unwrap(),
                now: Instant::now(),
            }
        }

        fn turn(&mut self) {
            self.now += GAP;
            if let Some(message) = self.guest.gather(self.now).0 {
                assert!(message.len() <= LARGEST);
                self.host.receive(&message, self.now);
            }
            if let Some(message) = self.host.gather(self.now).0 {
                assert!(message.len() <= LARGEST);
                self.guest.receive(&message, self.now);
            }
            // the system gives the bytes a little later
            thread::sleep(Duration::from_millis(1));
        }

        fn join(&self) -> TcpStream {
            let game = TcpStream::connect((Ipv4Addr::LOCALHOST, self.guest.port().unwrap()));
            quick(game.unwrap())
        }

        fn listen(&mut self) -> TcpListener {
            loop {
                let port = self.host.port().unwrap();
                match TcpListener::bind((Ipv4Addr::LOCALHOST, port)) {
                    Ok(listener) => return listener,
                    // another test could have taken the free port since it was chosen
                    Err(why) if why.kind() == io::ErrorKind::AddrInUse => {
                        self.host = Stream::host().unwrap();
                    }
                    Err(why) => panic!("{why}"),
                }
            }
        }

        /// Until the game has read `length` bytes
        fn read(&mut self, game: &mut TcpStream, length: usize) -> Vec<u8> {
            let mut read = Vec::new();
            for _ in 0..5000 {
                let mut bytes = vec![0; length - read.len()];
                match game.read(&mut bytes) {
                    Ok(got) => read.extend(&bytes[..got]),
                    Err(why) => assert!(is_later(&why), "{why}"),
                }
                if read.len() == length {
                    return read;
                }
                self.turn();
            }
            panic!("{} bytes of {length}", read.len());
        }

        fn is_over(&mut self, game: &mut TcpStream) -> bool {
            (0..200).any(|_| {
                self.turn();
                matches!(game.read(&mut [0; 8]), Ok(0))
            })
        }
    }

    fn quick(game: TcpStream) -> TcpStream {
        prepare(game).unwrap()
    }

    #[test]
    fn both_games_speak() {
        let mut both = Match::new();
        let mut join = both.join();
        join.write_all(b"hello").unwrap();
        // the game of the host starts later than the one of the guest
        for _ in 0..5 {
            both.turn();
        }
        let listener = both.listen();
        both.turn();
        let mut host = quick(listener.accept().unwrap().0);
        assert_eq!(both.read(&mut host, 5), b"hello");
        host.write_all(b"welcome").unwrap();
        assert_eq!(both.read(&mut join, 7), b"welcome");

        // more than a message, and more than what the system keeps
        let state: Vec<u8> = (0..700_000_u32).map(|at| at.to_le_bytes()[0] ^ 7).collect();
        let sent = state.clone();
        let mut writer = host.try_clone().unwrap();
        let thread = thread::spawn(move || {
            let mut rest = &sent[..];
            while !rest.is_empty() {
                match writer.write(rest) {
                    Ok(length) => rest = &rest[length..],
                    Err(_) => thread::sleep(Duration::from_millis(1)),
                }
            }
        });
        assert!(both.read(&mut join, state.len()) == state);
        thread.join().unwrap();

        // what is said last arrives before the end
        host.write_all(b"bye").unwrap();
        drop(host);
        assert_eq!(both.read(&mut join, 3), b"bye");
        assert!(both.is_over(&mut join));
    }

    #[test]
    fn starts_again() {
        let mut both = Match::new();
        let listener = both.listen();
        let first = both.join();
        both.turn();
        let mut old = quick(listener.accept().unwrap().0);
        drop(first);
        assert!(both.is_over(&mut old));

        let mut second = both.join();
        second.write_all(b"again").unwrap();
        both.turn();
        let mut host = quick(listener.accept().unwrap().0);
        assert_eq!(both.read(&mut host, 5), b"again");

        both.guest.hang_up();
        assert!(both.is_over(&mut second));
    }

    #[test]
    fn a_host_that_does_not_start() {
        let mut both = Match::new();
        let mut join = both.join();
        both.turn();
        both.turn();
        both.now += START;
        assert!(both.is_over(&mut join));
    }

    #[test]
    fn a_message_has_a_limit() {
        let mut both = Match::new();
        let mut join = both.join();
        join.write_all(&[1; 3 * LARGEST]).unwrap();
        thread::sleep(Duration::from_millis(20));
        let (message, _) = both.guest.gather(both.now);
        let length = message.unwrap().len();
        assert!(length <= LARGEST && length > LARGEST - SMALLEST - HEADER - 1);
        // the next one is full, and has to wait
        let (message, wait) = both.guest.gather(both.now);
        assert_eq!((message, wait), (None, GAP));
        assert_eq!(both.guest.descriptor(), None);
    }

    #[test]
    fn wrong_messages() {
        let mut both = Match::new();
        for wrong in [
            &b""[..],
            b"\x02",
            b"\0\0\x01a",
            b"\x02\x01\x07\0\x05abc",
            b"\x02\x01\0\0\x01a",
            b"\x02\x09\0\0\0",
        ] {
            both.host.receive(wrong, both.now);
            both.guest.receive(wrong, both.now);
        }
        assert!(both.host.late.is_empty() && both.guest.late.is_empty());
        // the guest does not open a connection for the host
        both.guest.receive(b"\x02\0\x05\0\0", both.now);
        assert_eq!(both.guest.number, 0);
    }
}
