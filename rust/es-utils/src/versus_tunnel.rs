//! A match of Flycast goes through the server, so that neither player learns the address of the other. Flycast sends its
//! packets to this tunnel, on the same computer; ES puts several of them in a message, and the ES of the other player gives
//! them to its own Flycast. A packet can be lost, as on a usual network: Flycast sends it again.

use crate::sha256::Sha256;
use crate::versus_room::{Code, Prints};
use std::io;
use std::net::{Ipv4Addr, SocketAddr, UdpSocket};
use std::time::{Duration, Instant};

/// The first byte of a message
const PACKETS: u8 = 0;
const HELLO: u8 = 1;

/// Between two messages: the server counts them. A game sends one or two packets for each image.
pub(crate) const GAP: Duration = Duration::from_millis(30);
pub(crate) const PATIENCE: Duration = Duration::from_millis(100);
/// What the server accepts
pub(crate) const LARGEST: usize = 8 * 1024;
const PACKET: usize = 4 * 1024;

/// The room of a code, on the server: it does not tell the code
pub fn room(code: &Code) -> String {
    let mut sum = Sha256::new();
    sum.update(b"relay");
    sum.update(code.password());
    crate::hex(&sum.digest()[..16])
}

/// What both players say before the game starts
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Hello<'a> {
    /// The host proposes the game, then the other one is ready
    pub is_ready: bool,
    pub prints: Prints,
    /// The id of the definition
    pub game: &'a [u8],
}

impl<'a> Hello<'a> {
    pub fn write(&self) -> Vec<u8> {
        let mut message = vec![HELLO, u8::from(self.is_ready)];
        message.extend(self.prints.game.to_be_bytes());
        message.extend(self.prints.core.to_be_bytes());
        message.extend(self.game);
        message
    }

    pub fn read(message: &'a [u8]) -> Option<Self> {
        let &[HELLO, is_ready, a, b, c, d, ref game @ ..] = message else {
            return None;
        };
        Some(Hello {
            is_ready: is_ready != 0,
            prints: Prints {
                game: u16::from_be_bytes([a, b]),
                core: u16::from_be_bytes([c, d]),
            },
            game,
        })
    }
}

/// The packets of a message, each one after its length
struct Packets<'a>(&'a [u8]);

impl<'a> Iterator for Packets<'a> {
    type Item = &'a [u8];

    fn next(&mut self) -> Option<&'a [u8]> {
        let (length, rest) = self.0.split_first_chunk()?;
        let (packet, rest) = rest.split_at_checked(usize::from(u16::from_be_bytes(*length)))?;
        self.0 = rest;
        Some(packet)
    }
}

pub struct Tunnel {
    socket: UdpSocket,
    /// Where Flycast listens, once it has sent something
    game: Option<SocketAddr>,
    /// The next message
    message: Vec<u8>,
    sent: Option<Instant>,
}

impl Tunnel {
    pub fn open() -> io::Result<Self> {
        let socket = UdpSocket::bind((Ipv4Addr::LOCALHOST, 0))?;
        socket.set_nonblocking(true)?;
        Ok(Tunnel {
            socket,
            game: None,
            message: Vec::new(),
            sent: None,
        })
    }

    /// Where Flycast sends its packets
    pub const fn socket(&self) -> &UdpSocket {
        &self.socket
    }

    /// Takes what Flycast has sent. Gives the message when it is time to send it, and how long to wait for the next one.
    pub fn gather(&mut self, now: Instant) -> (Option<Vec<u8>>, Duration) {
        let mut packet = [0; PACKET];
        while let Ok((length, from)) = self.socket.recv_from(&mut packet) {
            self.game = Some(from);
            let Ok(size) = u16::try_from(length) else {
                continue;
            };
            if self.message.is_empty() {
                self.message.push(PACKETS);
            }
            if self.message.len() + 2 + length <= LARGEST {
                self.message.extend(size.to_be_bytes());
                self.message.extend(&packet[..length]);
            }
        }
        if self.message.is_empty() {
            return (None, PATIENCE);
        }
        let since = self.sent.map_or(GAP, |sent| now - sent);
        if since < GAP {
            return (None, GAP - since);
        }
        self.sent = Some(now);
        (Some(std::mem::take(&mut self.message)), PATIENCE)
    }

    /// Gives the packets of the other player to Flycast
    pub fn receive(&self, message: &[u8]) {
        let (Some((&PACKETS, packets)), Some(game)) = (message.split_first(), self.game) else {
            return;
        };
        for packet in Packets(packets) {
            // Flycast may be closed
            drop(self.socket.send_to(packet, game));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A Flycast, and its tunnel
    fn side() -> (UdpSocket, Tunnel) {
        let tunnel = Tunnel::open().unwrap();
        let game = UdpSocket::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
        game.connect(tunnel.socket().local_addr().unwrap()).unwrap();
        game.set_read_timeout(Some(Duration::from_secs(2))).unwrap();
        (game, tunnel)
    }

    #[test]
    fn the_packets_go_through() {
        let ((left, mut from), (right, mut to)) = (side(), side());
        // its address is only known once it has said something
        right.send(b"hi").unwrap();
        let start = Instant::now();
        assert_eq!(to.gather(start), (Some(b"\0\0\x02hi".to_vec()), PATIENCE));

        left.send(b"one").unwrap();
        left.send(b"").unwrap();
        left.send(&[7; 300]).unwrap();
        let (message, _) = from.gather(start);
        to.receive(&message.unwrap());
        let mut packet = [0; 512];
        for expected in [&b"one"[..], b"", &[7; 300]] {
            let length = right.recv(&mut packet).unwrap();
            assert_eq!(&packet[..length], expected);
        }

        // not two messages at once
        left.send(b"two").unwrap();
        assert_eq!(from.gather(start), (None, GAP));
        let (message, _) = from.gather(start + GAP);
        assert_eq!(message.unwrap(), b"\0\0\x03two");
        assert_eq!(from.gather(start + GAP), (None, PATIENCE));
    }

    #[test]
    fn a_message_has_a_limit() {
        let (game, mut tunnel) = side();
        for _ in 0..5 {
            game.send(&[1; 3000]).unwrap();
        }
        let (message, _) = tunnel.gather(Instant::now());
        assert_eq!(message.unwrap().len(), 1 + 2 * 3002);
    }

    #[test]
    fn wrong_messages() {
        let (game, mut tunnel) = side();
        game.send(b"hi").unwrap();
        tunnel.gather(Instant::now());
        for wrong in [&b""[..], b"\0", b"\0\0", b"\0\0\x05abc", b"\x09\0\x01a"] {
            tunnel.receive(wrong);
        }
        tunnel.receive(b"\0\0\x01b\0");
        let mut packet = [0; 8];
        assert_eq!((game.recv(&mut packet).unwrap(), packet[0]), (1, b'b'));
    }

    #[test]
    fn what_the_players_say_first() {
        let prints = Prints {
            game: 0x1a2b,
            core: 0xff,
        };
        let hello = Hello {
            is_ready: true,
            prints,
            game: b"mvsc2",
        };
        assert_eq!(Hello::read(&hello.write()), Some(hello));
        assert_eq!(Hello::read(b"\x01\x01\x01"), None);
        assert_eq!(Hello::read(b"\0\x01\0\0\0\0a"), None);
    }

    #[test]
    fn rooms() {
        let of = |text: &[u8]| room(&Code::read(text).unwrap());
        assert_eq!(of(b"7K3F-9QMT"), of(b"7k3f9qmt"));
        assert_ne!(of(b"7K3F-9QMT"), of(b"7K3F-9QMV"));
        assert_eq!(of(b"7K3F-9QMT").len(), 32);
    }
}
