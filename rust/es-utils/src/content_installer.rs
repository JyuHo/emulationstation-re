//! The progress that the notifications of the content installer show.

use crate::text::trim;
use std::collections::VecDeque;

/// Reads a line such as `Downloading theme>>> 42%`: the text before the mark, trimmed, and its percentage.
/// None when there is no `>>>`.
pub fn progress(info: &[u8]) -> Option<(Vec<u8>, i32)> {
    let mark = info.windows(3).position(|part| part == b">>>")?;
    let mut number = Vec::new();
    for &byte in &info[mark..] {
        if byte != b'>' && byte != b'%' && byte != b' ' {
            number.push(byte);
        }
    }
    Some((trim(&info[..mark]).to_vec(), atoi(&number)))
}

/// What C's `atoi` reads at the start of a text: spaces, an optional sign and the digits that follow.
fn atoi(text: &[u8]) -> i32 {
    let is_space = |byte: &u8| matches!(byte, b' ' | b'\t' | b'\n' | b'\x0b' | b'\x0c' | b'\r');
    let start = text
        .iter()
        .position(|byte| !is_space(byte))
        .unwrap_or(text.len());
    let (negative, digits) = match text.get(start) {
        Some(b'-') => (true, &text[start + 1..]),
        Some(b'+') => (false, &text[start + 1..]),
        _ => (false, &text[start..]),
    };
    let value = digits
        .iter()
        .take_while(|byte| byte.is_ascii_digit())
        .fold(0i32, |value, byte| {
            value.wrapping_mul(10).wrapping_add(i32::from(*byte - b'0'))
        });
    if negative {
        value.wrapping_neg()
    } else {
        value
    }
}

/// The ` current/size` at the end of the notification title.
pub fn counter(current: i32, size: i32) -> Vec<u8> {
    format!(" {current}/{size}").into_bytes()
}

/// A thing to install or remove.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Item {
    pub kind: i32,
    pub name: Vec<u8>,
}

/// The queue of the content installer: what waits and what is being installed. The same item is never queued twice.
#[derive(Default)]
pub struct Queue {
    waiting: VecDeque<Item>,
    processing: VecDeque<Item>,
}

impl Queue {
    pub fn enqueue(&mut self, kind: i32, name: &[u8]) -> bool {
        if self.is_queued(kind, name) {
            return false;
        }
        self.waiting.push_back(Item {
            kind,
            name: name.to_vec(),
        });
        true
    }

    pub fn is_queued(&self, kind: i32, name: &[u8]) -> bool {
        self.waiting
            .iter()
            .chain(&self.processing)
            .any(|item| item.kind == kind && item.name == name)
    }

    /// Takes the first item that waits, and keeps it as being processed until it is finished.
    pub fn take_next(&mut self) -> Option<Item> {
        let item = self.waiting.pop_front()?;
        self.processing.push_back(item.clone());
        Some(item)
    }

    pub fn finish(&mut self, kind: i32, name: &[u8]) {
        self.processing
            .retain(|item| !(item.kind == kind && item.name == name));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn progress_lines() {
        assert_eq!(
            progress(b"Downloading theme>>> 42%"),
            Some((b"Downloading theme".to_vec(), 42))
        );
        assert_eq!(
            progress(b"  Checking  >>>>>> 100 %"),
            Some((b"Checking".to_vec(), 100))
        );
        assert_eq!(progress(b">>> -3%"), Some((Vec::new(), -3)));
        assert_eq!(
            progress(b"Extracting>>> >50%"),
            Some((b"Extracting".to_vec(), 50))
        );
        assert_eq!(
            progress(b"Installing>>> abc"),
            Some((b"Installing".to_vec(), 0))
        );
        assert_eq!(progress(b"Installing"), None);
        assert_eq!(progress(b">>> 12%>>> 80%"), Some((Vec::new(), 1280)));
    }

    #[test]
    fn counters() {
        assert_eq!(counter(1, 3), b" 1/3");
        assert_eq!(counter(0, 0), b" 0/0");
    }
    #[test]
    fn queue_keeps_each_item_once() {
        let mut queue = Queue::default();
        assert!(queue.enqueue(0, b"theme"));
        assert!(!queue.enqueue(0, b"theme"));
        assert!(queue.is_queued(0, b"theme"));
        assert!(!queue.is_queued(1, b"theme"));
        assert!(queue.enqueue(1, b"other"));
        assert_eq!(
            queue.take_next(),
            Some(Item {
                kind: 0,
                name: b"theme".to_vec()
            })
        );
        assert!(queue.is_queued(0, b"theme"));
        assert!(!queue.enqueue(0, b"theme"));
        assert_eq!(
            queue.take_next(),
            Some(Item {
                kind: 1,
                name: b"other".to_vec()
            })
        );
        queue.finish(0, b"theme");
        assert!(queue.is_queued(1, b"other"));
        assert!(!queue.is_queued(0, b"theme"));
        assert!(queue.enqueue(0, b"theme"));
        queue.finish(1, b"other");
        assert_eq!(queue.take_next().map(|item| item.kind), Some(0));
        assert_eq!(queue.take_next(), None);
    }
}
