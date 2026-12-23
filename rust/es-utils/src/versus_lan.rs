//! Looks for the match of a friend on the local network: `RetroArch` answers to a question that is sent to everybody.

use crate::versus_room::{Code, Room};
use std::io;
use std::net::{IpAddr, Ipv4Addr, SocketAddrV4, UdpSocket};
use std::time::{Duration, Instant};

/// It is always this one, whatever the port of the match is
const PORT: u16 = 55435;
const QUESTION: &[u8; 4] = b"RANQ";
const ANSWER: &[u8; 4] = b"RANS";
const PATIENCE: Duration = Duration::from_millis(1200);
const LENGTH: usize = 4 * 4 + 5 * 32 + 2 * 256;

fn text(field: &[u8]) -> &[u8] {
    field.split(|byte| *byte == 0).next().unwrap_or_default()
}

fn read_answer(answer: &[u8], from: IpAddr, code: &Code) -> Option<Room> {
    if answer.len() != LENGTH || !answer.starts_with(ANSWER) {
        return None;
    }
    let port = u32::from_be_bytes(answer[8..12].try_into().ok()?);
    let (name, game) = (text(&answer[16..48]), text(&answer[176..432]));
    let port = u16::try_from(port).ok().filter(|port| *port != 0)?;
    Room::read(name, game, from.to_string().as_bytes(), port, b"", code)
}

pub fn find(code: &Code) -> io::Result<Option<Room>> {
    ask(SocketAddrV4::new(Ipv4Addr::BROADCAST, PORT), code)
}

fn ask(place: SocketAddrV4, code: &Code) -> io::Result<Option<Room>> {
    let socket = UdpSocket::bind((Ipv4Addr::UNSPECIFIED, 0))?;
    socket.set_broadcast(true)?;
    socket.set_read_timeout(Some(Duration::from_millis(100)))?;
    socket.send_to(QUESTION, place)?;
    let end = Instant::now() + PATIENCE;
    let mut answer = [0; LENGTH + 1];
    while Instant::now() < end {
        // nothing yet, or a computer that refuses
        let Ok((length, from)) = socket.recv_from(&mut answer) else {
            continue;
        };
        let room = read_answer(&answer[..length], from.ip(), code);
        if room.is_some() {
            return Ok(room);
        }
    }
    Ok(None)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::versus_room::Prints;
    use std::thread;

    fn answer(name: &str) -> Vec<u8> {
        let mut answer = vec![0; LENGTH];
        answer[..4].copy_from_slice(ANSWER);
        answer[8..12].copy_from_slice(&55440_u32.to_be_bytes());
        answer[16..16 + name.len()].copy_from_slice(name.as_bytes());
        answer[176..182].copy_from_slice(b"sfiii3");
        answer
    }

    #[test]
    fn found() {
        let code = Code::read(b"7K3F-9QMT").unwrap();
        let host = UdpSocket::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
        let place = SocketAddrV4::new(Ipv4Addr::LOCALHOST, host.local_addr().unwrap().port());
        let thread = thread::spawn(move || {
            let mut question = [0; 8];
            let (length, from) = host.recv_from(&mut question).unwrap();
            assert_eq!(&question[..length], QUESTION);
            for packet in [
                b"RANS".to_vec(),
                answer("Ryu #ABCD00000000"),
                answer("Ken #7K3F0a2bfffe"),
            ] {
                host.send_to(&packet, from).unwrap();
            }
        });
        let room = ask(place, &code).unwrap().unwrap();
        thread.join().unwrap();
        assert_eq!(
            (&room.host[..], &room.game[..]),
            (&b"Ken"[..], &b"sfiii3"[..])
        );
        assert_eq!((&room.address[..], room.port), (&b"127.0.0.1"[..], 55440));
        assert_eq!(
            room.prints,
            Prints {
                game: 0x0a2b,
                core: 0xfffe
            }
        );
    }
}
