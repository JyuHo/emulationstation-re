//! Joins the match of a friend for `RetroArch`, and gives the password.
//!
//! `RetroArch` never reads the password of a match to join in its configuration: the player has to type it in its menu,
//! which is locked here. So `RetroArch` joins this bridge, on the same computer, and believes that there is no password.

use crate::sha256::Sha256;
use std::io::{self, ErrorKind, Read, Write};
use std::net::{Ipv4Addr, SocketAddr, TcpListener, TcpStream, ToSocketAddrs};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::thread::{self, JoinHandle};
use std::time::Duration;

/// What `RetroArch` says first to a relay: which match it wants
const SESSION: usize = 16;
const HEADER: usize = 6 * 4;
/// A number of the host, that changes the sum of the password at each connection. Zero: there is no password.
const SALT: std::ops::Range<usize> = 12..16;
const NICK: usize = 2 * 4 + 32;
const PASSWORD_COMMAND: u32 = 0x21;

const TICK: Duration = Duration::from_millis(50);
const PATIENCE: Duration = Duration::from_secs(10);

pub struct Bridge {
    port: u16,
    stop: Arc<AtomicBool>,
    thread: Option<JoinHandle<()>>,
}

impl Bridge {
    /// `relay`: the address is the one of a relay, not of the friend
    pub fn open(address: &[u8], port: u16, relay: bool, password: &[u8]) -> io::Result<Self> {
        // a relay can have a name
        let address = std::str::from_utf8(address).map_err(|_| ErrorKind::InvalidInput)?;
        let host = (address, port).to_socket_addrs()?.next();
        let host = host.ok_or(ErrorKind::NotFound)?;
        let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0))?;
        listener.set_nonblocking(true)?;
        let port = listener.local_addr()?.port();
        let stop = Arc::new(AtomicBool::new(false));
        let (stopped, password) = (Arc::clone(&stop), password.to_vec());
        let thread = thread::Builder::new()
            .name("versus bridge".into())
            .spawn(move || {
                while !stopped.load(Ordering::Relaxed) {
                    match listener.accept() {
                        // RetroArch says itself that the connection is lost
                        Ok((game, _)) => drop(join(&game, host, relay, &password, &stopped)),
                        Err(_) => thread::sleep(TICK),
                    }
                }
            })?;
        Ok(Self {
            port,
            stop,
            thread: Some(thread),
        })
    }

    /// Where `RetroArch` must go, on this computer
    pub const fn port(&self) -> u16 {
        self.port
    }
}

impl Drop for Bridge {
    fn drop(&mut self) {
        self.stop.store(true, Ordering::Relaxed);
        if let Some(thread) = self.thread.take() {
            // a panic there was already printed
            drop(thread.join());
        }
    }
}

fn password_packet(salt: u32, password: &[u8]) -> Vec<u8> {
    let mut sum = Sha256::new();
    sum.update(format!("{salt:08X}").as_bytes());
    sum.update(password);
    let sum: String = sum.digest().iter().map(|b| format!("{b:02x}")).collect();
    let length = u32::try_from(sum.len()).unwrap_or_default();
    let mut packet = PASSWORD_COMMAND.to_be_bytes().to_vec();
    packet.extend(length.to_be_bytes());
    packet.extend(sum.as_bytes());
    packet
}

/// Gives `length` bytes of one side to the other, and changes them on the way
fn pass(
    from: &TcpStream,
    mut to: &TcpStream,
    length: usize,
    change: impl FnOnce(&mut [u8]),
) -> io::Result<()> {
    let mut bytes = Vec::with_capacity(length);
    from.take(length as u64).read_to_end(&mut bytes)?;
    let complete = bytes.len() == length;
    if complete {
        change(&mut bytes);
    }
    // a host that refuses gives a shorter answer, and RetroArch knows how to read it
    to.write_all(&bytes)?;
    if complete {
        Ok(())
    } else {
        Err(ErrorKind::UnexpectedEof.into())
    }
}

fn join(
    game: &TcpStream,
    host: SocketAddr,
    relay: bool,
    password: &[u8],
    stop: &AtomicBool,
) -> io::Result<()> {
    game.set_nonblocking(false)?;
    let host = &TcpStream::connect_timeout(&host, PATIENCE)?;
    for side in [game, host] {
        side.set_nodelay(true)?;
        side.set_read_timeout(Some(PATIENCE))?;
        side.set_write_timeout(Some(PATIENCE))?;
    }

    if relay {
        pass(game, host, SESSION, |_| ())?;
    }
    pass(game, host, HEADER, |_| ())?;
    let mut salt = [0; 4];
    pass(host, game, HEADER, |header| {
        salt.copy_from_slice(&header[SALT]);
        header[SALT].fill(0);
    })?;
    pass(game, host, NICK, |_| ())?;
    let salt = u32::from_be_bytes(salt);
    if salt != 0 {
        let mut to = host;
        to.write_all(&password_packet(salt, password))?;
    }

    for side in [game, host] {
        side.set_read_timeout(Some(TICK))?;
    }
    let ended = AtomicBool::new(false);
    thread::scope(|scope| {
        scope.spawn(|| copy(game, host, stop, &ended));
        copy(host, game, stop, &ended);
    });
    Ok(())
}

/// Until one of the two sides leaves
fn copy(mut from: &TcpStream, mut to: &TcpStream, stop: &AtomicBool, ended: &AtomicBool) {
    let mut bytes = [0; 16 * 1024];
    while !stop.load(Ordering::Relaxed) && !ended.load(Ordering::Relaxed) {
        match from.read(&mut bytes) {
            Ok(0) => break,
            Ok(length) if to.write_all(&bytes[..length]).is_ok() => (),
            Err(why)
                if matches!(
                    why.kind(),
                    ErrorKind::WouldBlock | ErrorKind::TimedOut | ErrorKind::Interrupted
                ) => {}
            _ => break,
        }
    }
    ended.store(true, Ordering::Relaxed);
}

#[cfg(test)]
mod tests {
    use super::*;

    fn read(mut stream: &TcpStream, length: usize) -> Vec<u8> {
        let mut bytes = vec![0; length];
        stream.read_exact(&mut bytes).unwrap();
        bytes
    }

    fn write(mut stream: &TcpStream, bytes: &[u8]) {
        stream.write_all(bytes).unwrap();
    }

    /// The two sides of a connection through the bridge
    fn connect(relay: bool) -> (Bridge, TcpStream, TcpStream) {
        let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
        let port = listener.local_addr().unwrap().port();
        let bridge = Bridge::open(b"127.0.0.1", port, relay, b"7K3F9QMT").unwrap();
        let game = TcpStream::connect((Ipv4Addr::LOCALHOST, bridge.port())).unwrap();
        let host = listener.accept().unwrap().0;
        for side in [&game, &host] {
            side.set_read_timeout(Some(PATIENCE)).unwrap();
        }
        (bridge, game, host)
    }

    #[test]
    fn sum_of_the_password() {
        // printf 0000ABCD7K3F9QMT | sha256sum
        let packet = password_packet(0xabcd, b"7K3F9QMT");
        assert_eq!(packet[..8], [0, 0, 0, 0x21, 0, 0, 0, 64]);
        assert_eq!(
            std::str::from_utf8(&packet[8..]).unwrap(),
            "16ddc5998161f5a7ad725b57c5aad8f9e7ffed13b19dfe8f34cb3273c1cc0e69"
        );
    }

    #[test]
    fn gives_the_password() {
        for relay in [false, true] {
            let (bridge, game, host) = connect(relay);
            if relay {
                write(&game, &[9; SESSION]);
                assert_eq!(read(&host, SESSION), [9; SESSION]);
            }
            write(&game, &[1; HEADER]);
            assert_eq!(read(&host, HEADER), [1; HEADER]);
            let mut header = [2; HEADER];
            write(&host, &header);
            header[SALT].fill(0);
            assert_eq!(read(&game, HEADER), header);
            write(&game, &[3; NICK]);
            assert_eq!(read(&host, NICK), [3; NICK]);
            assert_eq!(
                read(&host, 8 + 64),
                password_packet(0x0202_0202, b"7K3F9QMT")
            );
            write(&host, b"from the host");
            assert_eq!(read(&game, 13), b"from the host");
            write(&game, b"from the game");
            assert_eq!(read(&host, 13), b"from the game");

            // one side leaves: the other one knows it
            drop(host);
            assert_eq!((&game).read(&mut [0; 8]).unwrap_or(0), 0);
            drop(bridge);
        }
    }

    #[test]
    fn host_without_password() {
        let (_bridge, game, host) = connect(false);
        write(&game, &[1; HEADER]);
        read(&host, HEADER);
        write(&host, &[0; HEADER]);
        read(&game, HEADER);
        write(&game, &[3; NICK]);
        read(&host, NICK);
        write(&game, b"next");
        assert_eq!(read(&host, 4), b"next");
    }

    #[test]
    fn host_that_refuses() {
        let (_bridge, game, host) = connect(false);
        write(&game, &[1; HEADER]);
        read(&host, HEADER);
        write(&host, b"FULL");
        drop(host);
        let mut answer = Vec::new();
        (&game).read_to_end(&mut answer).unwrap();
        assert_eq!(answer, b"FULL");
    }

    #[test]
    fn stops_without_a_game() {
        assert!(Bridge::open(b"not an address", 1, false, b"").is_err());
        drop(Bridge::open(b"127.0.0.1", 1, false, b"").unwrap());
    }
}
