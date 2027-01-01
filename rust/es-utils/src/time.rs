//! Dates and durations: the part that is only text and calendar. The time zone belongs to the C library,
//! which C++ calls to go from a date to a number of seconds and back.

use crate::text::{format_ints, until_zero};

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

/// The date format of the locale, or the default one when the locale has none.
pub fn system_date_format(
    locale_format: &[u8],
    include_hours: bool,
    clock_mode_12: bool,
) -> Vec<u8> {
    if !locale_format.is_empty() {
        return locale_format.to_vec();
    }
    if !include_hours {
        b"%m/%d/%Y".to_vec()
    } else if clock_mode_12 {
        b"%m/%d/%Y %I:%M %p".to_vec()
    } else {
        b"%m/%d/%Y %H:%M".to_vec()
    }
}

/// A text that `seconds_to_string` asks to translate, as `_` of gettext gives it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Phrase {
    Never,
    Days,
    Hours,
    Minutes,
    Seconds,
}

impl Phrase {
    /// The English text that gettext translates.
    pub fn template(self) -> &'static [u8] {
        match self {
            Phrase::Never => b"never",
            Phrase::Days => b"%d d",
            Phrase::Hours => b"%d h",
            Phrase::Minutes => b"%d mn",
            Phrase::Seconds => b"%d sec",
        }
    }
}

/// The unit of an elapsed time, as `ngettext` chooses it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ElapsedUnit {
    Year,
    Day,
    Hour,
    Minute,
    Second,
}

impl ElapsedUnit {
    pub fn singular(self) -> &'static [u8] {
        match self {
            ElapsedUnit::Year => b"%d year ago",
            ElapsedUnit::Day => b"%d day ago",
            ElapsedUnit::Hour => b"%d hour ago",
            ElapsedUnit::Minute => b"%d minute ago",
            ElapsedUnit::Second => b"%d second ago",
        }
    }

    pub fn plural(self) -> &'static [u8] {
        match self {
            ElapsedUnit::Year => b"%d years ago",
            ElapsedUnit::Day => b"%d days ago",
            ElapsedUnit::Hour => b"%d hours ago",
            ElapsedUnit::Minute => b"%d minutes ago",
            ElapsedUnit::Second => b"%d seconds ago",
        }
    }
}

/// The translated texts that the host (gettext) gives to the elapsed time helpers.
pub trait Texts {
    /// `_` of gettext.
    fn phrase(&mut self, phrase: Phrase) -> Vec<u8>;
    /// `ngettext(singular, plural, count)` of gettext, without filling the count.
    fn elapsed(&mut self, unit: ElapsedUnit, count: u32) -> Vec<u8>;
}

/// The `%d` of a translated template, as `snprintf` writes it in a buffer of 256 bytes.
fn format_count(template: &[u8], count: i32) -> Vec<u8> {
    let mut text = format_ints(template, &[count]);
    text.truncate(255);
    text
}

/// A number of seconds as a readable text, 0 being "never". With `as_time`, a clock; otherwise the
/// largest units with their translated names and no seconds once there is a minute.
pub fn seconds_to_string(seconds: i64, as_time: bool, texts: &mut impl Texts) -> Vec<u8> {
    if seconds == 0 {
        return texts.phrase(Phrase::Never);
    }
    if as_time {
        return clock(seconds).into_bytes();
    }

    let days = seconds / 86_400;
    let mut hours = (seconds / 3_600) % 24;
    let minutes = (seconds / 60) % 60;
    let rest = seconds % 60;

    // Days are shown from two on; a single day is folded into the hours ("26 h").
    let mut text = if days > 1 {
        format_count(&texts.phrase(Phrase::Days), days as i32)
    } else {
        Vec::new()
    };
    if days <= 1 {
        hours += days * 24;
    }
    if hours > 0 {
        if !text.is_empty() {
            text.push(b' ');
        }
        text.extend(format_count(&texts.phrase(Phrase::Hours), hours as i32));
    }
    if minutes > 0 {
        if !text.is_empty() {
            text.push(b' ');
        }
        text.extend(format_count(&texts.phrase(Phrase::Minutes), minutes as i32));
    }
    if text.is_empty() {
        format_count(&texts.phrase(Phrase::Seconds), rest as i32)
    } else {
        text
    }
}

/// "3 days ago" for a past time, in its largest unit (years count 365 days). 0 and -1 read "never".
pub fn elapsed_since(now: i64, time: i64, texts: &mut impl Texts) -> Vec<u8> {
    if time == 0 || time == -1 {
        return texts.phrase(Phrase::Never);
    }

    // DateTime::now() clamps a negative clock to the epoch.
    let now = if now < 0 { 0 } else { now };
    let duration = Duration::from(now.wrapping_sub(time) as u32);
    let (unit, count) = if duration.days > 365 {
        (ElapsedUnit::Year, duration.days / 365)
    } else if duration.days > 0 {
        (ElapsedUnit::Day, duration.days)
    } else if duration.hours > 0 {
        (ElapsedUnit::Hour, duration.hours)
    } else if duration.minutes > 0 {
        (ElapsedUnit::Minute, duration.minutes)
    } else {
        (ElapsedUnit::Second, duration.seconds)
    };
    format_count(&texts.elapsed(unit, count), count as i32)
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

    #[derive(Default)]
    struct English {
        calls: Vec<(ElapsedUnit, u32)>,
    }

    impl Texts for English {
        fn phrase(&mut self, phrase: Phrase) -> Vec<u8> {
            phrase.template().to_vec()
        }

        fn elapsed(&mut self, unit: ElapsedUnit, count: u32) -> Vec<u8> {
            self.calls.push((unit, count));
            if count == 1 {
                unit.singular().to_vec()
            } else {
                unit.plural().to_vec()
            }
        }
    }

    #[test]
    fn system_formats() {
        assert_eq!(system_date_format(b"%d/%m/%Y", false, false), b"%d/%m/%Y");
        assert_eq!(system_date_format(b"%d/%m/%Y", true, true), b"%d/%m/%Y");
        assert_eq!(system_date_format(b"", false, true), b"%m/%d/%Y");
        assert_eq!(system_date_format(b"", true, false), b"%m/%d/%Y %H:%M");
        assert_eq!(system_date_format(b"", true, true), b"%m/%d/%Y %I:%M %p");
    }

    #[test]
    fn readable_durations() {
        let mut texts = English::default();
        let text = |seconds, as_time, texts: &mut English| {
            String::from_utf8(seconds_to_string(seconds, as_time, texts)).unwrap()
        };
        assert_eq!(text(0, false, &mut texts), "never");
        assert_eq!(text(0, true, &mut texts), "never");
        assert_eq!(text(45, false, &mut texts), "45 sec");
        assert_eq!(text(60, false, &mut texts), "1 mn");
        assert_eq!(text(3 * 3_600 + 5 * 60, false, &mut texts), "3 h 5 mn");
        assert_eq!(text(26 * 3_600, false, &mut texts), "26 h");
        assert_eq!(text(86_400, false, &mut texts), "24 h");
        assert_eq!(
            text(4 * 86_400 + 2 * 3_600 + 30 * 60, false, &mut texts),
            "4 d 2 h 30 mn"
        );
        assert_eq!(text(-4_000, false, &mut texts), "-40 sec");
        assert_eq!(text(45, true, &mut texts), "00:45");
        assert_eq!(text(90_061, true, &mut texts), "01 01:01:01");
    }

    struct Translated;

    impl Texts for Translated {
        fn phrase(&mut self, phrase: Phrase) -> Vec<u8> {
            match phrase {
                Phrase::Never => "jamais".as_bytes().to_vec(),
                Phrase::Days => "100%% %d jours".as_bytes().to_vec(),
                Phrase::Hours => "%d heures".as_bytes().to_vec(),
                Phrase::Minutes => "%d minutes".as_bytes().to_vec(),
                Phrase::Seconds => "%d secondes".as_bytes().to_vec(),
            }
        }

        fn elapsed(&mut self, unit: ElapsedUnit, count: u32) -> Vec<u8> {
            let template: &[u8] = match (unit, count <= 1) {
                (ElapsedUnit::Year, true) => "il y a %d an".as_bytes(),
                (ElapsedUnit::Year, false) => "il y a %d ans".as_bytes(),
                (ElapsedUnit::Day, true) => "il y a %d jour".as_bytes(),
                (ElapsedUnit::Day, false) => "il y a %d jours".as_bytes(),
                (ElapsedUnit::Hour, true) => "il y a %d heure".as_bytes(),
                (ElapsedUnit::Hour, false) => "il y a %d heures".as_bytes(),
                (ElapsedUnit::Minute, true) => "il y a %d minute".as_bytes(),
                (ElapsedUnit::Minute, false) => "il y a %d minutes".as_bytes(),
                (ElapsedUnit::Second, true) => "il y a %d seconde".as_bytes(),
                (ElapsedUnit::Second, false) => "il y a %d secondes".as_bytes(),
            };
            template.to_vec()
        }
    }

    #[test]
    fn translated_durations_and_elapsed_times() {
        let mut texts = Translated;
        let seconds = |seconds, texts: &mut Translated| {
            String::from_utf8(seconds_to_string(seconds, false, texts)).unwrap()
        };
        assert_eq!(seconds(0, &mut texts), "jamais");
        assert_eq!(
            seconds(2 * 86_400 + 3 * 3_600 + 4 * 60, &mut texts),
            "100% 2 jours 3 heures 4 minutes"
        );
        assert_eq!(seconds(60, &mut texts), "1 minutes");
        // Same singular/plural rule as the host's ngettext (French counts 0 and 1 as singular here)
        let mut words = Translated;
        // A time in the future wraps the unsigned duration, as the old cast did
        assert_eq!(
            String::from_utf8(elapsed_since(1_000_000, 1_000_001, &mut words)).unwrap(),
            "il y a 136 ans"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(1_000_000, 999_970, &mut words)).unwrap(),
            "il y a 30 secondes"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(1_000_000, 1_000_000 - 60, &mut words)).unwrap(),
            "il y a 1 minute"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(1_000_000, 1_000_000 - 3 * 3_600, &mut words)).unwrap(),
            "il y a 3 heures"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(1_000_000, 1_000_000 - 2 * 86_400, &mut words))
                .unwrap(),
            "il y a 2 jours"
        );
        // Exactly 365 days is still in days; 366 days counts as one year
        assert_eq!(
            String::from_utf8(elapsed_since(
                1_000_000,
                1_000_000 - 365 * 86_400,
                &mut words
            ))
            .unwrap(),
            "il y a 365 jours"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(
                1_000_000,
                1_000_000 - 366 * 86_400,
                &mut words
            ))
            .unwrap(),
            "il y a 1 an"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(
                1_000_000,
                1_000_000 - 730 * 86_400,
                &mut words
            ))
            .unwrap(),
            "il y a 2 ans"
        );
        // Unset values, and a negative clock clamped to the epoch
        assert_eq!(
            String::from_utf8(elapsed_since(10, 0, &mut words)).unwrap(),
            "jamais"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(10, -1, &mut words)).unwrap(),
            "jamais"
        );
        assert_eq!(
            String::from_utf8(elapsed_since(-5, -30, &mut words)).unwrap(),
            "il y a 30 secondes"
        );
        let mut english = English::default();
        assert_eq!(
            String::from_utf8(elapsed_since(1_000_000, 1_000_000 - 1, &mut english)).unwrap(),
            "1 second ago"
        );
        assert_eq!(english.calls, vec![(ElapsedUnit::Second, 1)]);
    }

    #[test]
    fn elapsed_time_truncates_like_snprintf() {
        struct Long;
        impl Texts for Long {
            fn phrase(&mut self, _: Phrase) -> Vec<u8> {
                Vec::new()
            }

            fn elapsed(&mut self, _: ElapsedUnit, _: u32) -> Vec<u8> {
                let mut text = vec![b'x'; 253];
                text.extend_from_slice(b" %d");
                text
            }
        }
        let text = elapsed_since(41, 1, &mut Long);
        assert_eq!(text.len(), 255);
        assert_eq!(&text[253..], b" 4");
    }
}
