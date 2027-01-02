//! A connection to the matchmaking server that stays open, for a match whose packets go through it. For one thread.

use crate::curl::{Easy, FrameKind, Number, Words};
use crate::online_play_host::AGENT;
use es_utils::online_play::{Message, Socket};
use es_utils::os::RawFd;
use std::sync::atomic::AtomicBool;
use std::time::Duration;

/// Waits until `socket` has something to read, or can send when `sends`, or until `other` has something to read. False when
/// the time is over. `other` can be -1.
pub type Wait =
    unsafe extern "C" fn(socket: i32, sends: bool, other: i32, milliseconds: i32) -> bool;

pub struct VersusSocket {
    easy: Easy,
    socket: i32,
    wait: Wait,
    /// Of a message that is not complete
    part: Vec<u8>,
}

const SWITCHING: i64 = 101;

fn prepare(easy: &mut Easy, address: &[u8], token: &[u8]) -> Result<(), &'static [u8]> {
    easy.set_words(Words::Url, address)?;
    easy.set(Number::ConnectOnly, 2)?; // up to the answer of the server
    if !token.is_empty() {
        let header = [b"x-versus-token: ", token].concat();
        easy.set_headers(std::iter::once(&header[..]))?;
    }
    easy.set_words(Words::Agent, AGENT)?;
    easy.set(Number::ConnectTimeout, 5_000)?;
    easy.set(Number::Timeout, 10_000)?;
    easy.set(Number::HasNoSignal, 1)?;
    easy.set(Number::SendsAtOnce, 1)?;
    easy.set(Number::HasNoProgress, 0)
}

impl VersusSocket {
    /// The error is the status of the server and why: an old libcurl has no `WebSocket`, for example.
    pub fn open(
        address: &[u8],
        token: &[u8],
        stops: &AtomicBool,
        wait: Wait,
    ) -> Result<Self, (i64, Vec<u8>)> {
        let failed = |why: &[u8]| (0, why.to_vec());
        let mut easy = Easy::new().ok_or_else(|| failed(b"curl_easy_init failed"))?;
        prepare(&mut easy, address, token).map_err(failed)?;
        let (status, why) = easy.connect(stops);
        match easy.socket() {
            Some(socket) if status == SWITCHING => Ok(VersusSocket {
                easy,
                socket,
                wait,
                part: Vec::new(),
            }),
            _ => Err((status, why.to_vec())),
        }
    }

    fn send_as(&self, message: &[u8], kind: FrameKind) -> bool {
        const PATIENCE: i32 = 1000;
        let mut left = message;
        loop {
            match self.easy.send_frame(left, kind) {
                Ok(Some(sent)) => left = &left[sent.min(left.len())..],
                // SAFETY: any number is accepted
                Ok(None) if unsafe { (self.wait)(self.socket, true, -1, PATIENCE) } => {}
                _ => return false,
            }
            if left.is_empty() {
                return true;
            }
        }
    }
}

impl Socket for VersusSocket {
    fn send(&mut self, message: &[u8]) -> bool {
        self.send_as(message, FrameKind::Packets)
    }

    fn keep_alive(&mut self) {
        // the end is seen when something is read
        let _ = self.send_as(b"es", FrameKind::Ping);
    }

    fn receive(&mut self) -> Message {
        let mut buffer = [0; 8192];
        loop {
            let received = match self.easy.receive_frame(&mut buffer) {
                Ok(Some(received)) => received,
                Ok(None) => return Message::Nothing,
                Err(()) => return Message::Closed(Vec::new()),
            };
            if received.is(FrameKind::Ping) || received.is(FrameKind::Pong) {
                continue;
            }
            self.part.extend_from_slice(&buffer[..received.length]);
            if received.is_followed || received.is(FrameKind::Part) {
                continue;
            }
            let message = std::mem::take(&mut self.part);
            return if received.is(FrameKind::Close) {
                Message::Closed(message)
            } else if received.is(FrameKind::Text) {
                Message::Text(message)
            } else {
                Message::Packets(message)
            };
        }
    }

    fn wait(&self, other: Option<RawFd>, time: Duration) {
        let time = i32::try_from(time.as_millis()).unwrap_or(1);
        // SAFETY: any number is accepted
        unsafe { (self.wait)(self.socket, false, other.unwrap_or(-1), time) };
    }
}
