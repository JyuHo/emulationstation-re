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
use std::time::{Duration, Instant};

const HEADER: usize = 6 * 4;
/// A number of the host, that changes the sum of the password at each connection. Zero: there is no password.
const SALT: std::ops::Range<usize> = 12..16;
const NICK: usize = 2 * 4 + 32;
const PASSWORD_COMMAND: u32 = 0x21;

const TICK: Duration = Duration::from_millis(50);
const PATIENCE: Duration = Duration::from_secs(10);
/// The game of the host may still be starting
const START: Duration = Duration::from_secs(70);

pub struct Bridge {
    port: u16,
    stop: Arc<AtomicBool>,
    thread: Option<JoinHandle<()>>,
}

impl Bridge {
    pub fn open(address: &[u8], port: u16, password: &[u8]) -> io::Result<Self> {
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
                        Ok((game, _)) => drop(join(&game, host, &password, &stopped)),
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
    let sum = crate::hex(&sum.digest());
    let length = u32::try_from(sum.len()).unwrap_or_default();
    let mut packet = PASSWORD_COMMAND.to_be_bytes().to_vec();
    packet.extend(length.to_be_bytes());
    packet.extend(sum.as_bytes());
    packet
}

/// Nothing has arrived yet
fn is_later(why: &io::Error) -> bool {
    matches!(
        why.kind(),
        ErrorKind::WouldBlock | ErrorKind::TimedOut | ErrorKind::Interrupted
    )
}

/// `length` bytes, or fewer when the side leaves
fn read(mut from: &TcpStream, length: usize, stop: &AtomicBool) -> io::Result<Vec<u8>> {
    let (mut bytes, mut done) = (vec![0; length], 0);
    let end = Instant::now() + START;
    while done < length {
        match from.read(&mut bytes[done..]) {
            Ok(0) => break,
            Ok(more) => done += more,
            Err(why) if !is_later(&why) => return Err(why),
            Err(_) if stop.load(Ordering::Relaxed) || Instant::now() > end => {
                return Err(ErrorKind::TimedOut.into());
            }
            Err(_) => {}
        }
    }
    bytes.truncate(done);
    Ok(bytes)
}

/// Gives `length` bytes of one side to the other, and changes them on the way
fn pass(
    from: &TcpStream,
    mut to: &TcpStream,
    length: usize,
    stop: &AtomicBool,
    change: impl FnOnce(&mut [u8]),
) -> io::Result<()> {
    let mut bytes = read(from, length, stop)?;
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

fn join(game: &TcpStream, host: SocketAddr, password: &[u8], stop: &AtomicBool) -> io::Result<()> {
    game.set_nonblocking(false)?;
    let host = &TcpStream::connect_timeout(&host, PATIENCE)?;
    for side in [game, host] {
        side.set_nodelay(true)?;
        side.set_read_timeout(Some(TICK))?;
        side.set_write_timeout(Some(PATIENCE))?;
    }

    pass(game, host, HEADER, stop, |_| ())?;
    let mut salt = [0; 4];
    pass(host, game, HEADER, stop, |header| {
        salt.copy_from_slice(&header[SALT]);
        header[SALT].fill(0);
    })?;
    pass(game, host, NICK, stop, |_| ())?;
    let salt = u32::from_be_bytes(salt);
    if salt != 0 {
        let mut to = host;
        to.write_all(&password_packet(salt, password))?;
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
            Err(why) if is_later(&why) => {}
            _ => break,
        }
    }
    ended.store(true, Ordering::Relaxed);
}

#[cfg(test)]
mod tests {
    use super::*;

    fn take(mut stream: &TcpStream, length: usize) -> Vec<u8> {
        let mut bytes = vec![0; length];
        stream.read_exact(&mut bytes).unwrap();
        bytes
    }

    fn write(mut stream: &TcpStream, bytes: &[u8]) {
        stream.write_all(bytes).unwrap();
    }

    /// The two sides of a connection through the bridge
    fn connect() -> (Bridge, TcpStream, TcpStream) {
        let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
        let port = listener.local_addr().unwrap().port();
        let bridge = Bridge::open(b"127.0.0.1", port, b"7K3F9QMT").unwrap();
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
        let (bridge, game, host) = connect();
        write(&game, &[1; HEADER]);
        assert_eq!(take(&host, HEADER), [1; HEADER]);
        let mut header = [2; HEADER];
        write(&host, &header);
        header[SALT].fill(0);
        assert_eq!(take(&game, HEADER), header);
        write(&game, &[3; NICK]);
        assert_eq!(take(&host, NICK), [3; NICK]);
        assert_eq!(
            take(&host, 8 + 64),
            password_packet(0x0202_0202, b"7K3F9QMT")
        );
        write(&host, b"from the host");
        assert_eq!(take(&game, 13), b"from the host");
        write(&game, b"from the game");
        assert_eq!(take(&host, 13), b"from the game");

        // one side leaves: the other one knows it
        drop(host);
        assert_eq!((&game).read(&mut [0; 8]).unwrap_or(0), 0);
        drop(bridge);
    }

    #[test]
    fn host_without_password() {
        let (_bridge, game, host) = connect();
        write(&game, &[1; HEADER]);
        take(&host, HEADER);
        write(&host, &[0; HEADER]);
        take(&game, HEADER);
        write(&game, &[3; NICK]);
        take(&host, NICK);
        write(&game, b"next");
        assert_eq!(take(&host, 4), b"next");
    }

    #[test]
    fn host_that_refuses() {
        let (_bridge, game, host) = connect();
        write(&game, &[1; HEADER]);
        take(&host, HEADER);
        write(&host, b"FULL");
        drop(host);
        let mut answer = Vec::new();
        (&game).read_to_end(&mut answer).unwrap();
        assert_eq!(answer, b"FULL");
    }

    #[test]
    fn stops_before_the_host_answers() {
        let (bridge, game, _host) = connect();
        write(&game, &[1; HEADER]);
        let start = Instant::now();
        drop(bridge);
        assert!(start.elapsed() < Duration::from_secs(5));
    }

    #[test]
    fn stops_without_a_game() {
        assert!(Bridge::open(b"not an address", 1, b"").is_err());
        drop(Bridge::open(b"127.0.0.1", 1, b"").unwrap());
    }
}
