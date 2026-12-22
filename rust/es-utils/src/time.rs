//! Dates and durations: the part that is only text and calendar. The time zone belongs to the C library,
//! which C++ calls to go from a date to a number of seconds and back.

use crate::text::until_zero;

/// A date and a time of day, counted like the `tm` of C.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Date {
    /// Since 1900
    pub year: i32,
    /// 0 is January
    pub month: i32,
    /// 1 is the first day of the month
    pub day: i32,
    pub hour: i32,
    pub minute: i32,
    pub second: i32,
}

/// What a text that says nothing gives.
const UNSET: Date = Date {
    year: 0,
    month: 0,
    day: 1,
    hour: 0,
    minute: 0,
    second: 0,
};

/// The value of a field. A byte that is not a digit counts for what it is worth from `0`: the result is
/// then a date without meaning, as it always was, and never an error.
fn value(field: &[u8]) -> i32 {
    field.iter().fold(0, |value, byte| {
        value * 10 + i32::from(*byte as i8) - i32::from(b'0')
    })
}

/// Reads a date written like `format`, with `%Y %y %m %d %H %I %p %M %S`. A field the text does not have
/// keeps its first value: "1994" is January 1st, 1994. The other characters of the format stand for any
/// character of the text.
pub fn parse(text: &[u8], format: &[u8]) -> Date {
    let mut date = UNSET;
    if text == b"not-a-date-time" {
        return date;
    }

    let mut rest = text;
    // what the fields took, without the characters between them
    let mut taken = 0;
    let mut format = until_zero(format).iter();
    while taken < text.len() {
        let Some(byte) = format.next() else { break };
        if *byte != b'%' {
            rest = rest.get(1..).unwrap_or_default();
            continue;
        }

        let Some(spec) = format.next() else { break };
        let width = match spec {
            b'Y' => 4,
            b'y' | b'm' | b'd' | b'H' | b'I' | b'p' | b'M' | b'S' => 2,
            _ => continue,
        };
        taken += width;
        let (Some((field, after)), true) = (rest.split_at_checked(width), taken <= text.len())
        else {
            break;
        };

        if *spec == b'p' {
            // it takes nothing from the text, so it can only be the last field
            if field[0] == b'P' && date.hour < 12 {
                date.hour += 12;
            }
            continue;
        }

        rest = after;
        let value = value(field);
        match spec {
            b'Y' if value >= 1900 => date.year = value - 1900,
            b'Y' => date.year = value,
            b'y' if value < 50 => date.year = value + 100,
            b'y' => date.year = value,
            b'm' if value >= 1 => date.month = value - 1,
            b'm' => date.month = value,
            b'd' => date.day = value,
            b'H' | b'I' => date.hour = value,
            b'M' => date.minute = value,
            _ => date.second = value,
        }
    }
    date
}

/// Writes a date like a small `strftime`, with the same fields as [`parse`]. The numbers have all their
/// zeros, and AM and PM are in English whatever the language. An unknown field writes nothing.
pub fn format(date: &Date, format: &[u8], out: &mut Vec<u8>) {
    fn digits<const N: usize>(mut value: i32, out: &mut Vec<u8>) {
        let mut digits = [b'0'; N];
        for digit in digits.iter_mut().rev() {
            *digit = b'0'.wrapping_add((value % 10) as u8);
            value /= 10;
        }
        out.extend(digits);
    }

    let mut bytes = format.iter();
    while let Some(byte) = bytes.next() {
        if *byte != b'%' {
            out.push(*byte);
            continue;
        }
        match bytes.next() {
            Some(b'Y') => digits::<4>(date.year.wrapping_add(1900), out),
            Some(b'y') => digits::<2>(date.year.wrapping_add(1900) % 100, out),
            Some(b'm') => digits::<2>(date.month + 1, out),
            Some(b'd') => digits::<2>(date.day, out),
            Some(b'H') => digits::<2>(date.hour, out),
            Some(b'I') => digits::<2>((date.hour + 11) % 12 + 1, out),
            Some(b'M') => digits::<2>(date.minute, out),
            Some(b'S') => digits::<2>(date.second, out),
            Some(b'p') => out.extend(if date.hour < 12 { b"AM" } else { b"PM" }),
            _ => {}
        }
    }
}

fn is_leap(year: i32) -> bool {
    year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)
}

/// `month` starts at 1. Months go on in the next years and the previous ones: 13 is the next January.
pub fn days_in_month(year: i32, month: i32) -> i32 {
    let months = i64::from(month) - 1;
    // a leap year comes back every 400 years, so this stays small
    let year = (i64::from(year) + months.div_euclid(12)).rem_euclid(400) as i32;
    match months.rem_euclid(12) {
        1 if is_leap(year) => 29,
        1 => 28,
        3 | 5 | 8 | 10 => 30,
        _ => 31,
    }
}

pub fn days_in_year(year: i32) -> i32 {
    if is_leap(year) {
        366
    } else {
        365
    }
}

/// A number of seconds, cut into days, hours, minutes and seconds.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Duration {
    pub days: u32,
    pub hours: u32,
    pub minutes: u32,
    pub seconds: u32,
}

impl From<u32> for Duration {
    fn from(seconds: u32) -> Self {
        Duration {
            days: seconds / 86_400,
            hours: seconds / 3_600 % 24,
            minutes: seconds / 60 % 60,
            seconds: seconds % 60,
        }
    }
}

/// "mm:ss", "hh:mm:ss" from one hour, "dd hh:mm:ss" from one day.
pub fn clock(seconds: i64) -> String {
    let days = (seconds / 86_400) as i32;
    let hours = seconds / 3_600 % 24;
    let minutes = seconds / 60 % 60;
    let rest = seconds % 60;
    if seconds >= 86_400 {
        format!("{days:02} {hours:02}:{minutes:02}:{rest:02}")
    } else if hours > 0 {
        format!("{hours:02}:{minutes:02}:{rest:02}")
    } else {
        format!("{minutes:02}:{rest:02}")
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const ISO: &[u8] = b"%Y%m%dT%H%M%S";

    fn date(year: i32, month: i32, day: i32, hour: i32, minute: i32, second: i32) -> Date {
        Date {
            year: year - 1900,
            month: month - 1,
            day,
            hour,
            minute,
            second,
        }
    }

    fn written(date: Date, pattern: &str) -> String {
        let mut out = Vec::new();
        format(&date, pattern.as_bytes(), &mut out);
        String::from_utf8(out).expect("only ASCII")
    }

    #[test]
    fn reads_the_dates_of_game_lists_and_scrapers() {
        let day = date(1994, 11, 21, 0, 0, 0);
        assert_eq!(
            parse(b"19941121T183005", ISO),
            date(1994, 11, 21, 18, 30, 5)
        );
        assert_eq!(parse(b"19941121T000000", ISO), day);
        assert_eq!(parse(b"1994-11-21", b"%Y-%m-%d"), day);
        assert_eq!(parse(b"1994", b"%Y"), date(1994, 1, 1, 0, 0, 0));
        assert_eq!(
            parse(b"1994-11-21T18:30:05", b"%Y-%m-%dT%H:%M:%S"),
            date(1994, 11, 21, 18, 30, 5)
        );
        assert_eq!(parse(b"21/11/94", b"%d/%m/%y"), day);
        assert_eq!(parse(b"01/02/03", b"%d/%m/%y"), date(2003, 2, 1, 0, 0, 0));
        assert_eq!(parse(b"06:15 PM", b"%I:%M %p").hour, 18);
    }

    #[test]
    fn a_missing_field_keeps_its_first_value() {
        for text in ["", "0", "199", "not-a-date-time"] {
            assert_eq!(parse(text.as_bytes(), ISO), UNSET, "{text}");
        }
        let long = b"%Y-%m-%dT%H:%M:%S";
        assert_eq!(parse(b"1994-11-21", long), date(1994, 11, 21, 0, 0, 0));
        assert_eq!(parse(b"1994-11-2", long), date(1994, 11, 1, 0, 0, 0));
        assert_eq!(parse(b"1994-1", long), date(1994, 1, 1, 0, 0, 0));
        assert_eq!(parse(b"1994", b"%Y%"), date(1994, 1, 1, 0, 0, 0));
    }

    #[test]
    fn writes_dates() {
        let evening = date(1994, 3, 1, 18, 5, 9);
        assert_eq!(written(evening, "%Y%m%dT%H%M%S"), "19940301T180509");
        assert_eq!(written(evening, "%d/%m/%y %I:%M %p"), "01/03/94 06:05 PM");
        assert_eq!(written(date(2000, 1, 1, 0, 0, 0), "%I %p"), "12 AM");
        assert_eq!(written(date(2000, 1, 1, 12, 0, 0), "%I %p"), "12 PM");
        assert_eq!(written(evening, "a%qb%%c%"), "abc");
    }

    #[test]
    fn calendar() {
        assert_eq!(days_in_month(2023, 2), 28);
        assert_eq!(days_in_month(2024, 2), 29);
        assert_eq!(days_in_month(1900, 2), 28);
        assert_eq!(days_in_month(2000, 2), 29);
        assert_eq!(days_in_month(2023, 14), 29); // February 2024
        assert_eq!(days_in_month(2025, -10), 29); // the same one
        assert_eq!(days_in_month(2024, 0), 31);
        assert_eq!((1..=12).map(|m| days_in_month(2024, m)).sum::<i32>(), 366);
        assert_eq!((days_in_year(2023), days_in_year(2024)), (365, 366));
    }

    #[test]
    fn durations() {
        assert_eq!(clock(59), "00:59");
        assert_eq!(clock(3_600), "01:00:00");
        assert_eq!(clock(90_061), "01 01:01:01");
        let duration = Duration::from(90_061);
        assert_eq!((duration.days, duration.hours, duration.minutes), (1, 1, 1));
        assert_eq!(duration.seconds, 1);
    }
}
