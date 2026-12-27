//! What the pages and the windows of `RomM` say, and how a device is paired.

use crate::settings_page::{tr, Label};

fn has_scope(scopes: &[u8], scope: &str) -> bool {
    let mut names = scopes.split(|byte| *byte == b',');
    names.any(|name| name.trim_ascii() == scope.as_bytes())
}

/// The first versions did not keep what the server allows: `scopes` is empty.
fn is_allowed(scopes: &[u8], needed: &[&str]) -> bool {
    scopes.is_empty() || needed.iter().all(|scope| has_scope(scopes, scope))
}

/// `is_refused`: the server refused the last one.
pub fn about_play_time(scopes: &[u8], is_refused: bool) -> Label {
    if !is_allowed(scopes, &["roms.user.write"]) {
        tr("Pair this device again to allow it.")
    } else if is_refused {
        tr("Refused by RomM: pair this device again.")
    } else {
        tr("Send the play time of RomM games to RomM.")
    }
}

pub fn about_saves(scopes: &[u8]) -> Label {
    if is_allowed(scopes, &["assets.write", "devices.read", "devices.write"]) {
        tr("Save files and save states follow you between devices.")
    } else {
        tr("Pair this device again to allow it.")
    }
}

/// How many games the file of a system has. It is not read as XML: it can be a big one.
pub fn count_games(library: &[u8]) -> usize {
    let start = b"<rom ";
    library.windows(start.len()).filter(|w| w == start).count()
}

const MEGABYTE: f64 = 1024.0 * 1024.0;
const GIGABYTE: f64 = 1024.0 * MEGABYTE;

fn size(bytes: u64, digits: [usize; 2]) -> String {
    let bytes = bytes as f64;
    if bytes >= GIGABYTE {
        format!("{:.*} GB", digits[0], bytes / GIGABYTE)
    } else {
        format!("{:.*} MB", digits[1], bytes / MEGABYTE)
    }
}

/// The size of the cache of the medias, then its limit if it has one.
pub fn cache_use(used: u64, limit: Option<u64>) -> String {
    let digits = [1, 0];
    match limit {
        Some(limit) => format!("{} / {}", size(used, digits), size(limit, digits)),
        None => size(used, digits),
    }
}

/// The window of a download keeps its size: a long name is cut, but not in the middle of a letter.
pub fn short_name(name: &[u8], longest: usize) -> Vec<u8> {
    if name.len() <= longest {
        return name.to_vec();
    }
    let mut end = longest.saturating_sub(3);
    while end > 0 && name[end] & 0xC0 == 0x80 {
        end -= 1;
    }
    [&name[..end], b"..."].concat()
}

/// What follows "DOWNLOADING FROM ROMM". `percent`: what the download says, that is negative if it does not know. The
/// size of the game that the server gave is better: `expected`, or 0. The text has two lines, that need "\r\n".
pub fn progress(name: &[u8], percent: i32, bytes: u64, expected: u64) -> Vec<u8> {
    let percent = match bytes.saturating_mul(100).checked_div(expected) {
        Some(percent) => percent.min(100),
        None => u64::try_from(percent).unwrap_or(0),
    };
    let digits = [2, 1];
    let sizes = match (bytes, expected) {
        (0, _) => String::new(),
        (_, 0) => format!("  ({})", size(bytes, digits)),
        _ => format!("  ({} / {})", size(bytes, digits), size(expected, digits)),
    };
    [
        format!("  {percent}%\r\n").as_bytes(),
        name,
        sizes.as_bytes(),
    ]
    .concat()
}

/// What the server answers while someone is asked to accept the device. In the order of `Romm::PollState` in C++.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Answer {
    Pending,
    SlowDown,
    Denied,
    Expired,
    Approved,
    Failed,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Pairing {
    /// The server is asked again.
    Waits,
    Paired,
    Denied,
    Expired,
    /// The error of the server is shown.
    Failed,
}

/// How often the server is asked.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Pace {
    /// In seconds.
    pub interval: i32,
    pub errors_in_a_row: i32,
}

impl Pace {
    /// The Wi-Fi can be lost for a moment: only several errors in a row are the end.
    const TOO_MANY_ERRORS: i32 = 3;

    pub fn follow(&mut self, answer: Answer) -> Pairing {
        match answer {
            Answer::Pending => self.errors_in_a_row = 0,
            Answer::SlowDown => {
                self.errors_in_a_row = 0;
                self.interval += 5;
            }
            Answer::Failed => {
                self.errors_in_a_row += 1;
                if self.errors_in_a_row >= Self::TOO_MANY_ERRORS {
                    return Pairing::Failed;
                }
            }
            Answer::Approved => return Pairing::Paired,
            Answer::Denied => return Pairing::Denied,
            Answer::Expired => return Pairing::Expired,
        }
        Pairing::Waits
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_device_is_paired_again_for_what_it_may_not_do() {
        let again = tr("Pair this device again to allow it.");
        assert_ne!(about_play_time(b"", false), again);
        assert_eq!(about_play_time(b"roms.read", true), again);
        assert_ne!(about_play_time(b"roms.read, roms.user.write", false), again);
        assert_ne!(about_play_time(b"", true), about_play_time(b"", false));
        assert_eq!(about_saves(b"assets.write,devices.read"), again);
        assert_ne!(
            about_saves(b"assets.write,devices.read,devices.write"),
            again
        );
    }

    #[test]
    fn games_are_counted() {
        assert_eq!(
            count_games(b"<roms><rom id=\"1\"/><rom id=\"2\"/></roms>"),
            2
        );
        assert_eq!(count_games(b""), 0);
    }

    #[test]
    fn sizes_have_a_unit() {
        assert_eq!(cache_use(3 << 20, None), "3 MB");
        assert_eq!(cache_use(1536 << 20, Some(5 << 30)), "1.5 GB / 5.0 GB");
    }

    #[test]
    fn a_name_is_cut_between_two_letters() {
        assert_eq!(short_name(b"abcdef", 6), b"abcdef");
        assert_eq!(short_name(b"abcdefg", 6), b"abc...");
        assert_eq!(short_name("abéfgh".as_bytes(), 6), b"ab...");
        assert_eq!(short_name(b"abc", 2), b"...");
    }

    #[test]
    fn the_size_of_the_server_is_better_than_the_one_of_the_download() {
        assert_eq!(progress(b"a", -1, 0, 0), b"  0%\r\na");
        assert_eq!(progress(b"a", 40, 1 << 20, 0), b"  40%\r\na  (1.0 MB)");
        let half = progress(b"a", -1, 1 << 20, 2 << 20);
        assert_eq!(half, b"  50%\r\na  (1.0 MB / 2.0 MB)");
        assert!(progress(b"a", 0, 3 << 20, 2 << 20).starts_with(b"  100%"));
    }

    #[test]
    fn a_few_errors_do_not_stop_the_pairing() {
        let mut pace = Pace {
            interval: 5,
            errors_in_a_row: 0,
        };
        for answer in [Answer::Failed, Answer::Failed, Answer::SlowDown] {
            assert_eq!(pace.follow(answer), Pairing::Waits);
        }
        assert_eq!(pace.interval, 10);
        pace.follow(Answer::Failed);
        pace.follow(Answer::Failed);
        assert_eq!(pace.follow(Answer::Failed), Pairing::Failed);
        assert_eq!(pace.follow(Answer::Denied), Pairing::Denied);
        assert_eq!(pace.follow(Answer::Approved), Pairing::Paired);
    }
}
