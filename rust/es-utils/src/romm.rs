//! What the synchronization with RomM does with texts: addresses, dates and requests.

use crate::{case, path, text};

const RESOURCES: &[u8] = b"/assets/romm/resources";

/// The address of a server without `/` at the end. HTTPS, unless the user wrote something else.
pub fn server(url: &[u8]) -> Vec<u8> {
    let url = text::trim(url);
    if url.is_empty() {
        return Vec::new();
    }
    let mut address = Vec::with_capacity(url.len() + 8);
    if find(url, b"://").is_none() {
        address.extend_from_slice(b"https://");
    }
    address.extend_from_slice(url);
    while address.last() == Some(&b'/') {
        address.pop();
    }
    address
}

fn find(text: &[u8], what: &[u8]) -> Option<usize> {
    text.windows(what.len()).position(|part| part == what)
}

fn without_slashes(path: &[u8]) -> &[u8] {
    let start = path.iter().position(|&byte| byte != b'/');
    &path[start.unwrap_or(path.len())..]
}

fn until(text: &[u8], byte: u8) -> &[u8] {
    text.split(|&other| other == byte).next().unwrap_or(text)
}

/// The path of a picture on the server. Nothing for another site: the token must stay on the server.
pub fn resource(url: &[u8]) -> Option<Vec<u8>> {
    if url.is_empty() || url.starts_with(b"http://") || url.starts_with(b"https://") {
        return None;
    }
    let mut path = Vec::with_capacity(url.len() + 32);
    if find(url, RESOURCES).is_none() {
        path.extend_from_slice(RESOURCES);
        path.push(b'/');
        encode(without_slashes(url), &mut path);
    } else {
        if !url.starts_with(b"/") {
            path.push(b'/');
        }
        encode(url, &mut path);
    }
    Some(path)
}

/// Adds the address with `%XX` for what is not valid in one, like the space of `?ts=2026-10-14 23:49:27`. What is
/// already written this way stays as it is.
fn encode(url: &[u8], out: &mut Vec<u8>) {
    const HEX: &[u8; 16] = b"0123456789ABCDEF";
    for &byte in url {
        if byte.is_ascii_alphanumeric() || b"-._~!$&'()*+,;=:@/?%".contains(&byte) {
            out.push(byte);
        } else {
            let digits = [HEX[usize::from(byte >> 4)], HEX[usize::from(byte & 15)]];
            out.push(b'%');
            out.extend_from_slice(&digits);
        }
    }
}

/// The path of a resource as the list of the stored files gives it.
pub fn resource_key(url: &[u8]) -> &[u8] {
    let path = until(url, b'?');
    let found = find(path, b"/assets/romm/resources/");
    without_slashes(found.map_or(path, |start| &path[start + RESOURCES.len()..]))
}

/// The extension of a file of the server in lower case, with its point. Nothing if it does not look like one.
pub fn media_extension(url: &[u8]) -> Option<Vec<u8>> {
    let extension = path::extension(until(url, b'?'), true).to_ascii_lowercase();
    let is_right =
        matches!(extension.len(), 2..=5) && extension[1..].iter().all(u8::is_ascii_alphanumeric);
    is_right.then_some(extension)
}

/// Writes a text for a request in JSON, without its quotes.
pub fn escape(text: &[u8], mut out: impl FnMut(&[u8])) {
    for &byte in text {
        match byte {
            b'"' => out(b"\\\""),
            b'\\' => out(b"\\\\"),
            b'\n' => out(b"\\n"),
            b'\r' => out(b"\\r"),
            b'\t' => out(b"\\t"),
            0..=0x1f => out(format!("\\u{byte:04x}").as_bytes()),
            _ => out(&[byte]),
        }
    }
}

/// The days since 1970, without the time zone of the program. The month and the day can be too large.
fn days(year: i64, month: i64, day: i64) -> i64 {
    // the year starts in March, so that the day that is sometimes missing is the last one
    let year = if month <= 2 { year - 1 } else { year };
    let month = if month > 2 { month - 3 } else { month + 9 };
    let (era, year) = (year.div_euclid(400), year.rem_euclid(400));
    let day_of_year = (153 * month + 2) / 5 + day - 1;
    era * 146_097 + year * 365 + year / 4 - year / 100 + day_of_year - 719_468
}

/// The year, the month and the day of a number of days since 1970.
fn date(days: i64) -> (i64, i64, i64) {
    let days = days + 719_468;
    let (era, day) = (days.div_euclid(146_097), days.rem_euclid(146_097));
    let year = (day - day / 1460 + day / 36524 - day / 146_096) / 365;
    let day_of_year = day - (365 * year + year / 4 - year / 100);
    let month = (5 * day_of_year + 2) / 153;
    let day = day_of_year - (153 * month + 2) / 5 + 1;
    let (month, next) = if month < 10 {
        (month + 3, 0)
    } else {
        (month - 9, 1)
    };
    (year + era * 400 + next, month, day)
}

fn digits(text: &[u8]) -> Option<i64> {
    text.iter().try_fold(0, |value, byte| {
        let digit = byte.is_ascii_digit().then(|| i64::from(byte - b'0'));
        digit.map(|digit| value * 10 + digit)
    })
}

/// The seconds since 1970 of a date like `2026-10-16T10:11:12.123456+02:00`.
pub fn seconds(date: &[u8]) -> Option<i64> {
    let (start, end) = date.split_at_checked(19)?;
    let marks = [start[4], start[7], start[10], start[13], start[16]];
    if marks != *b"--T::" {
        return None;
    }
    let number = |from: usize, to: usize| digits(&start[from..to]);
    let day = days(number(0, 4)?, number(5, 7)?, number(8, 10)?);
    let time = number(11, 13)? * 3600 + number(14, 16)? * 60 + number(17, 19)?;
    Some(day * 86400 + time - offset(end).unwrap_or(0))
}

/// The seconds between a time zone, written after a date, and UTC.
fn offset(text: &[u8]) -> Option<i64> {
    let start = text.iter().position(|byte| b"+-".contains(byte))?;
    let zone = text.get(start + 1..start + 6)?;
    if zone[2] != b':' {
        return None;
    }
    let seconds = digits(&zone[..2])? * 3600 + digits(&zone[3..])? * 60;
    Some(if text[start] == b'+' {
        seconds
    } else {
        -seconds
    })
}

/// The date of a game, as the gamelists have it. Nothing for a game without date.
pub fn release_date(milliseconds: i64) -> Option<String> {
    let (year, month, day) = date(milliseconds / 86_400_000);
    (milliseconds > 0).then(|| format!("{year:04}{month:02}{day:02}T000000"))
}

/// A time as `2026-10-16T10:11:12Z`, from its seconds since 1970.
pub fn utc(seconds: i64) -> String {
    let (year, month, day) = date(seconds.div_euclid(86400));
    let time = seconds.rem_euclid(86400);
    let (hour, minute, second) = (time / 3600, time / 60 % 60, time % 60);
    format!("{year}-{month:02}-{day:02}T{hour:02}:{minute:02}:{second:02}Z")
}

/// The extension of a file in lower case, with its point.
pub fn lower_extension(name: &[u8]) -> Vec<u8> {
    let mut extension = path::extension(name, true).to_vec();
    let length = case::make_lower(&mut extension);
    extension.truncate(length);
    extension
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn completes_the_address_of_a_server() {
        assert_eq!(server(b"  romm.local// "), b"https://romm.local");
        assert_eq!(server(b"http://romm.local"), b"http://romm.local");
        assert_eq!(server(b"  "), b"");
    }

    #[test]
    fn never_leaves_the_server() {
        assert_eq!(resource(b"https://example.com/a.png"), None);
        let path = resource(b"//roms/1/a.png?ts=2026-10-14 23:49").unwrap();
        assert_eq!(
            path,
            b"/assets/romm/resources/roms/1/a.png?ts=2026-10-14%2023:49"
        );
        assert_eq!(resource_key(&path), b"roms/1/a.png");
        assert_eq!(
            resource(b"assets/a%20b").unwrap(),
            b"/assets/romm/resources/assets/a%20b"
        );
    }

    #[test]
    fn reads_extensions() {
        assert_eq!(media_extension(b"a/b.PNG?ts=1.2").unwrap(), b".png");
        assert_eq!(media_extension(b"a/b.verylong"), None);
        assert_eq!(media_extension(b"a/b"), None);
    }

    #[test]
    fn reads_and_writes_dates() {
        assert_eq!(seconds(b"1970-01-02T00:00:01Z"), Some(86401));
        assert_eq!(seconds(b"2026-10-16T10:11:12.5+02:00"), Some(1_792_138_272));
        assert_eq!(seconds(b"2026-10-16"), None);
        assert_eq!(seconds(b"2026-10-16T10:11:xx"), None);
        assert_eq!(release_date(951_782_400_000).unwrap(), "20000229T000000");
        assert_eq!(release_date(0), None);
        for day in -800_000..800_000 {
            let (year, month, day_of_month) = date(day);
            assert_eq!(days(year, month, day_of_month), day);
        }
    }
}
