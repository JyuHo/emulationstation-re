//! The date and time components: what `DateTimeComponent` and `DateTimeEditComponent` show, and the date they edit.

use crate::case;
use crate::text::until_zero;
use crate::time::{self, Date};

const ISO_FORMAT: &[u8] = b"%Y%m%dT%H%M%S";
const UNSET_ISO: &[u8] = b"00000000T000000";
const NOT_A_DATE_TIME: i64 = 0;
const RELATIVE_REFRESH: i32 = 1000;

/// The local fields of a timestamp, like `struct tm` of C, and whether local time is in DST.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct LocalDate {
    pub date: Date,
    /// `tm_isdst`: positive in summer time, zero in winter time, negative when unknown.
    pub is_dst: i32,
}

/// What the two components ask of C++: the time zone, the localized texts and the font.
pub trait Host {
    /// The current time, in seconds since 1970.
    fn now(&self) -> i64;
    /// `mktime`: the timestamp of local fields, or -1 when it cannot be made.
    fn to_time(&self, local: LocalDate) -> i64;
    /// `localtime`: the local fields of a timestamp.
    fn local_time(&self, time: i64) -> LocalDate;
    /// The date format of the locale (`Utils::Time::getSystemDateFormat`).
    fn system_date_format(&self) -> Vec<u8>;
    /// The localized elapsed text of `Utils::Time::getElapsedSinceString`.
    fn elapsed(&self, time: i64) -> Vec<u8>;
    /// The translated "Unknown".
    fn unknown(&self) -> Vec<u8>;
    /// The size of a text in the font, as `Font::sizeText` gives it.
    fn measure(&self, text: &[u8]) -> [f32; 2];
}

/// A date and time as `Utils::Time::DateTime` keeps it: the timestamp, its local fields and its ISO text.
#[derive(Clone, Debug, PartialEq, Eq)]
struct DateTimeValue {
    time: i64,
    local: LocalDate,
    iso: Vec<u8>,
}

impl DateTimeValue {
    /// The value of a default `DateTime`: the epoch, the first of January 1900 and its own ISO text.
    fn unset() -> Self {
        Self {
            time: NOT_A_DATE_TIME,
            local: LocalDate {
                date: Date {
                    year: 0,
                    month: 0,
                    day: 1,
                    hour: 0,
                    minute: 0,
                    second: 0,
                },
                is_dst: -1,
            },
            iso: UNSET_ISO.to_vec(),
        }
    }

    /// `DateTime::setTime`: a negative timestamp becomes zero; local time and the ISO text follow it.
    fn from_time(host: &impl Host, time: i64) -> Self {
        let time = if time < 0 { 0 } else { time };
        let local = host.local_time(time);
        let mut iso = Vec::with_capacity(ISO_FORMAT.len());
        time::format(&local.date, ISO_FORMAT, &mut iso);
        Self { time, local, iso }
    }

    /// `DateTime(const std::string&)`: the ISO text is read with the default format, then `setTime`.
    fn from_text(host: &impl Host, text: &[u8]) -> Self {
        let date = time::parse(text, ISO_FORMAT);
        let time = host.to_time(LocalDate { date, is_dst: -1 });
        Self::from_time(host, time)
    }

    /// `DateTime(const tm&)`: `mktime` reads the copied local fields, including their DST flag.
    fn from_local(host: &impl Host, local: LocalDate) -> Self {
        let time = host.to_time(local);
        Self::from_time(host, time)
    }
}

/// A component that shows a date, a time or the time since then.
pub struct DateTimeComponent {
    value: DateTimeValue,
    format: Vec<u8>,
    display_relative: bool,
}

impl DateTimeComponent {
    /// Starts unset, showing the translated "Unknown", with the system date format.
    pub fn new(host: &impl Host) -> Self {
        Self {
            value: DateTimeValue::unset(),
            format: host.system_date_format(),
            display_relative: false,
        }
    }

    /// Reads a value as the ISO format. A value that cannot be read becomes the epoch.
    pub fn set_value(&mut self, value: &[u8], host: &impl Host) {
        self.value = DateTimeValue::from_text(host, value);
    }

    /// The normalized ISO text of the value, as `DateTime` gives it.
    pub fn value(&self) -> &[u8] {
        &self.value.iso
    }

    pub fn set_format(&mut self, format: &[u8]) {
        self.format = format.to_vec();
    }

    pub fn set_display_relative(&mut self, display_relative: bool) {
        self.display_relative = display_relative;
    }

    /// The text shown: the localized elapsed time, "Unknown" for an unset value, or the formatted date.
    pub fn display(&self, host: &impl Host) -> Vec<u8> {
        if self.display_relative {
            return host.elapsed(self.value.time);
        }
        if self.value.time == NOT_A_DATE_TIME {
            return host.unknown();
        }
        let local = host.local_time(self.value.time);
        let mut text = Vec::new();
        time::format(&local.date, &self.format, &mut text);
        text
    }
}

/// How `DateTimeEditComponent` shows its value.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum DisplayMode {
    Date = 0,
    DateTime = 1,
    RelativeToNow = 2,
}

impl DisplayMode {
    pub fn from_u8(value: u8) -> Self {
        match value {
            1 => Self::DateTime,
            2 => Self::RelativeToNow,
            _ => Self::Date,
        }
    }
}

/// What a key of the pad does while the date is edited.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Action {
    Ok,
    Back,
    Up,
    Down,
    Left,
    Right,
}

/// What `input` did.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct InputResult {
    pub handled: bool,
    /// The text cache and the field boxes have to be rebuilt.
    pub update_text: bool,
}

/// A date and time that can be edited with the pad.
pub struct DateTimeEditComponent {
    time: DateTimeValue,
    time_before_edit: DateTimeValue,
    editing: bool,
    edit_index: i32,
    display_mode: DisplayMode,
    relative_update_accumulator: i32,
    uppercase: bool,
    auto_size: bool,
    date_format: Vec<u8>,
    day_index: i32,
    month_index: i32,
    year_index: i32,
    cursor_boxes: Vec<[f32; 4]>,
}

impl DateTimeEditComponent {
    /// The fields of a component before it gets its display mode, as the C++ constructor starts.
    pub fn new() -> Self {
        Self {
            time: DateTimeValue::unset(),
            time_before_edit: DateTimeValue::unset(),
            editing: false,
            edit_index: 0,
            display_mode: DisplayMode::Date,
            relative_update_accumulator: 0,
            uppercase: false,
            auto_size: true,
            date_format: Vec::new(),
            day_index: 0,
            month_index: 1,
            year_index: 2,
            cursor_boxes: Vec::new(),
        }
    }

    /// Chooses the mode, its date format and where the day, month and year fields are in it.
    pub fn set_display_mode(&mut self, mode: DisplayMode, host: &impl Host) {
        self.display_mode = mode;
        self.date_format = match mode {
            DisplayMode::Date => host.system_date_format(),
            DisplayMode::DateTime => {
                let mut format = host.system_date_format();
                format.extend_from_slice(b" %H:%M:%S");
                format
            }
            DisplayMode::RelativeToNow => Vec::new(),
        };

        self.day_index = 0;
        self.month_index = 1;
        self.year_index = 2;

        if !self.date_format.is_empty() {
            let format_length = until_zero(&self.date_format).len();
            let mut index = 0;
            let mut i = 0;
            while i < format_length {
                if self.date_format[i] == b'%' {
                    i += 1;
                    if let Some(specifier) = self.date_format.get(i) {
                        match *specifier {
                            b'y' | b'Y' => {
                                self.year_index = index;
                                index += 1;
                            }
                            b'm' => {
                                self.month_index = index;
                                index += 1;
                            }
                            b'd' => {
                                self.day_index = index;
                                index += 1;
                            }
                            _ => {}
                        }
                    }
                }
                i += 1;
            }
        }
    }

    pub fn set_value(&mut self, value: &[u8], host: &impl Host) {
        self.time = DateTimeValue::from_text(host, value);
    }

    pub fn value(&self) -> &[u8] {
        &self.time.iso
    }

    pub fn set_uppercase(&mut self, uppercase: bool) {
        self.uppercase = uppercase;
    }

    pub fn set_auto_size(&mut self, auto_size: bool) {
        self.auto_size = auto_size;
    }

    /// Counts a frame. True when the relative text has to be rebuilt; the timer restarts from zero.
    pub fn update(&mut self, delta: i32) -> bool {
        if self.display_mode == DisplayMode::RelativeToNow {
            self.relative_update_accumulator = self.relative_update_accumulator.wrapping_add(delta);
            if self.relative_update_accumulator > RELATIVE_REFRESH {
                self.relative_update_accumulator = 0;
                return true;
            }
        }
        false
    }

    /// The text shown, in uppercase when it was asked for.
    pub fn display(&self, host: &impl Host) -> Vec<u8> {
        let mut text = if self.display_mode == DisplayMode::RelativeToNow {
            host.elapsed(self.time.time)
        } else if self.time.time == NOT_A_DATE_TIME {
            Vec::new()
        } else {
            let local = host.local_time(self.time.time);
            let mut text = Vec::new();
            time::format(&local.date, &self.date_format, &mut text);
            text
        };
        if self.uppercase {
            let length = case::make_upper(&mut text);
            text.truncate(length);
        }
        text
    }

    /// After a text cache was built for `display`: sets the new size in auto-size mode and rebuilds the field boxes.
    /// Gives the new size when auto-size took it.
    pub fn text_built(
        &mut self,
        display: &[u8],
        width: f32,
        height: f32,
        host: &impl Host,
    ) -> Option<[f32; 2]> {
        let size = self.auto_size.then_some([width, height]);

        self.cursor_boxes.clear();
        if display.is_empty() || self.display_mode == DisplayMode::RelativeToNow {
            return size;
        }

        let bytes = until_zero(display);
        let mut last_separator = 0usize;
        let mut i = 0usize;
        loop {
            let byte = bytes.get(i).copied().unwrap_or(0);
            if byte == b'/' || byte == b'-' || byte == b'.' || byte == 0 {
                let before: &[u8] = if last_separator == 0 {
                    &[]
                } else {
                    bytes.get(..last_separator).unwrap_or(&[])
                };
                let offset = host.measure(before);
                let field: &[u8] = bytes.get(last_separator..i).unwrap_or(&[]);
                let field_size = host.measure(field);
                self.cursor_boxes.push([
                    offset[0],
                    offset[1] - field_size[1],
                    field_size[0],
                    field_size[1],
                ]);
                last_separator = i + 1;
            }
            if byte == 0 {
                break;
            }
            i += 1;
        }

        size
    }

    /// Handles a key of the date. Keys that the component does not use are left to its parent.
    pub fn input(&mut self, action: Action, host: &impl Host) -> InputResult {
        match action {
            Action::Ok => {
                if self.display_mode != DisplayMode::RelativeToNow {
                    self.editing = !self.editing;
                }

                let mut update_text = false;
                if self.editing {
                    self.time_before_edit = self.time.clone();
                    if self.time.time == NOT_A_DATE_TIME {
                        let time = host.now();
                        self.time = DateTimeValue::from_time(host, time);
                        update_text = true;
                    }
                }
                InputResult {
                    handled: true,
                    update_text,
                }
            }
            _ if self.editing => match action {
                Action::Back => {
                    self.editing = false;
                    self.time = self.time_before_edit.clone();
                    InputResult {
                        handled: true,
                        update_text: true,
                    }
                }
                Action::Up | Action::Down => {
                    let increment = if action == Action::Up { 1 } else { -1 };
                    let mut local = self.time.local;

                    if self.edit_index == self.month_index {
                        local.date.month += increment;
                        if local.date.month > 11 {
                            local.date.month = 0;
                        } else if local.date.month < 0 {
                            local.date.month = 11;
                        }
                    } else if self.edit_index == self.day_index {
                        let days =
                            time::days_in_month(local.date.year + 1900, local.date.month + 1);
                        local.date.day += increment;
                        if local.date.day > days {
                            local.date.day = 1;
                        } else if local.date.day < 1 {
                            local.date.day = days;
                        }
                    } else if self.edit_index == self.year_index {
                        local.date.year += increment;
                        if local.date.year < 0 {
                            local.date.year = 0;
                        }
                    }

                    let days = time::days_in_month(local.date.year + 1900, local.date.month + 1);
                    if local.date.day > days {
                        local.date.day = days;
                    }

                    self.time = DateTimeValue::from_local(host, local);
                    InputResult {
                        handled: true,
                        update_text: true,
                    }
                }
                Action::Right => {
                    self.edit_index += 1;
                    if self.edit_index >= self.cursor_boxes.len() as i32 {
                        self.edit_index -= 1;
                    }
                    InputResult {
                        handled: true,
                        update_text: false,
                    }
                }
                Action::Left => {
                    self.edit_index -= 1;
                    if self.edit_index < 0 {
                        self.edit_index += 1;
                    }
                    InputResult {
                        handled: true,
                        update_text: false,
                    }
                }
                Action::Ok => InputResult {
                    handled: false,
                    update_text: false,
                },
            },
            _ => InputResult {
                handled: false,
                update_text: false,
            },
        }
    }

    /// The box of the field that is being edited, when there is one.
    pub fn selected_box(&self) -> Option<[f32; 4]> {
        if !self.editing || self.edit_index < 0 {
            return None;
        }
        let index = usize::try_from(self.edit_index).ok()?;
        self.cursor_boxes.get(index).copied()
    }
}

impl Default for DateTimeEditComponent {
    fn default() -> Self {
        Self::new()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;

    #[derive(Default)]
    struct Fake {
        now: i64,
        format: Vec<u8>,
        elapsed: Vec<u8>,
        unknown: Vec<u8>,
        measured: RefCell<Vec<Vec<u8>>>,
        to_time_is_dst: RefCell<Vec<i32>>,
    }

    impl Fake {
        fn new() -> Self {
            Self {
                now: 1_700_000_000,
                format: b"%m/%d/%Y".to_vec(),
                elapsed: b"never".to_vec(),
                unknown: b"Unknown".to_vec(),
                ..Self::default()
            }
        }
    }

    /// A UTC calendar for the tests, without any time zone rule.
    fn timestamp(local: LocalDate) -> i64 {
        let date = local.date;
        let year = date.year + 1900;
        let mut days = 0i64;
        if year >= 1970 {
            for past in 1970..year {
                days += i64::from(time::days_in_year(past));
            }
        } else {
            for past in year..1970 {
                days -= i64::from(time::days_in_year(past));
            }
        }
        for month in 1..date.month + 1 {
            days += i64::from(time::days_in_month(year, month));
        }
        days += i64::from(date.day - 1);
        days * 86_400
            + i64::from(date.hour) * 3_600
            + i64::from(date.minute) * 60
            + i64::from(date.second)
    }

    fn date_from_timestamp(time: i64) -> Date {
        let mut days = time.div_euclid(86_400);
        let rest = time.rem_euclid(86_400);
        let mut year = 1970;
        while days < 0 {
            year -= 1;
            days += i64::from(time::days_in_year(year));
        }
        loop {
            let length = i64::from(time::days_in_year(year));
            if days >= length {
                days -= length;
                year += 1;
            } else {
                break;
            }
        }
        let mut month = 0;
        loop {
            let length = i64::from(time::days_in_month(year, month + 1));
            if days >= length {
                days -= length;
                month += 1;
            } else {
                break;
            }
        }
        Date {
            year: year - 1900,
            month,
            day: days as i32 + 1,
            hour: (rest / 3_600) as i32,
            minute: (rest / 60 % 60) as i32,
            second: (rest % 60) as i32,
        }
    }

    impl Host for Fake {
        fn now(&self) -> i64 {
            self.now
        }

        fn to_time(&self, local: LocalDate) -> i64 {
            self.to_time_is_dst.borrow_mut().push(local.is_dst);
            timestamp(local)
        }

        fn local_time(&self, time: i64) -> LocalDate {
            LocalDate {
                date: date_from_timestamp(time),
                is_dst: 0,
            }
        }

        fn system_date_format(&self) -> Vec<u8> {
            self.format.clone()
        }

        fn elapsed(&self, _time: i64) -> Vec<u8> {
            self.elapsed.clone()
        }

        fn unknown(&self) -> Vec<u8> {
            self.unknown.clone()
        }

        fn measure(&self, text: &[u8]) -> [f32; 2] {
            self.measured.borrow_mut().push(text.to_vec());
            if text.is_empty() {
                [0.0, 0.0]
            } else {
                [text.len() as f32 * 10.0, 20.0]
            }
        }
    }

    #[test]
    fn shows_unknown_elapsed_or_formatted_dates() {
        let host = Fake::new();
        let mut component = DateTimeComponent::new(&host);
        assert_eq!(component.value(), b"00000000T000000");
        assert_eq!(component.display(&host), b"Unknown");

        component.set_display_relative(true);
        assert_eq!(component.display(&host), b"never");
        component.set_display_relative(false);

        component.set_value(b"20240229T123456", &host);
        assert_eq!(component.value(), b"20240229T123456");
        assert_eq!(component.display(&host), b"02/29/2024");

        component.set_format(b"%Y-%m-%d %H:%M:%S");
        assert_eq!(component.display(&host), b"2024-02-29 12:34:56");
        component.set_format(b"");
        assert_eq!(component.display(&host), b"");

        // A value that cannot be read becomes the epoch, not the default unset value
        component.set_format(b"%Y");
        component.set_value(b"not-a-date-time", &host);
        assert_eq!(component.value(), b"19700101T000000");
        assert_eq!(component.display(&host), b"Unknown");

        // The epoch itself is also Unknown, while relative mode asks for its elapsed text
        component.set_value(b"", &host);
        assert_eq!(component.value(), b"19700101T000000");
        component.set_display_relative(true);
        assert_eq!(component.display(&host), b"never");
    }

    #[test]
    fn reads_and_normalizes_dates_like_datetime() {
        let host = Fake::new();
        let mut component = DateTimeComponent::new(&host);
        component.set_value(b"19941121T183005", &host);
        assert_eq!(component.value(), b"19941121T183005");
        component.set_value(b"1994", &host);
        assert_eq!(component.value(), b"19940101T000000");
        component.set_value(b"199411", &host);
        assert_eq!(component.value(), b"19941101T000000");
        component.set_value(b"20240229T123456", &host);
        assert_eq!(component.value(), b"20240229T123456");
        // The 29th of February 2023 does not exist: the time library moves it to March 1st
        component.set_value(b"20230229T000000", &host);
        assert_eq!(component.value(), b"20230301T000000");
    }

    #[test]
    fn formats_edit_fields_in_the_order_of_the_system() {
        let mut host = Fake::new();
        type Indices = (i32, i32, i32);
        let formats: [(&[u8], Indices); 6] = [
            (b"%m/%d/%Y", (1, 0, 2)),
            (b"%d/%m/%Y", (0, 1, 2)),
            (b"%Y-%m-%d", (2, 1, 0)),
            (b"%d.%m.%y", (0, 1, 2)),
            (b"%Y", (0, 1, 0)),
            (b"%d/%m/%Y %H:%M", (0, 1, 2)),
        ];
        for (format, expected) in formats {
            host.format = format.to_vec();
            let mut edit = DateTimeEditComponent::new();
            edit.set_display_mode(DisplayMode::Date, &host);
            assert_eq!(
                (edit.day_index, edit.month_index, edit.year_index),
                expected,
                "{:?}",
                String::from_utf8_lossy(format)
            );
        }

        // A format that ends with a percent and one with a zero byte are scanned safely
        host.format = b"%d/%m/%Y%".to_vec();
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        assert_eq!(
            (edit.day_index, edit.month_index, edit.year_index),
            (0, 1, 2)
        );
        host.format = b"%Y\0%d".to_vec();
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        assert_eq!(
            (edit.day_index, edit.month_index, edit.year_index),
            (0, 1, 0)
        );
        assert_eq!(edit.date_format, b"%Y\0%d");

        host.format = b"%d/%m/%Y".to_vec();
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::DateTime, &host);
        assert_eq!(edit.date_format, b"%d/%m/%Y %H:%M:%S");
        edit.set_display_mode(DisplayMode::RelativeToNow, &host);
        assert_eq!(edit.date_format, b"");
    }

    #[test]
    fn clamps_edited_dates_and_restores_the_value_before_editing() {
        let host = Fake::new();
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"20240131T101112", &host);
        let display = edit.display(&host);
        assert_eq!(display, b"01/31/2024");
        edit.text_built(&display, 120.0, 20.0, &host);
        assert_eq!(edit.selected_box(), None);

        // OK starts editing and remembers the value
        assert_eq!(
            edit.input(Action::Ok, &host),
            InputResult {
                handled: true,
                update_text: false
            }
        );
        edit.text_built(&display, 120.0, 20.0, &host);
        assert_eq!(edit.selected_box(), Some([0.0, -20.0, 20.0, 20.0]));

        // The format is m/d/Y: month, day, year. January 31st + 1 month -> February 29th
        let result = edit.input(Action::Up, &host);
        assert_eq!(
            result,
            InputResult {
                handled: true,
                update_text: true
            }
        );
        let display = edit.display(&host);
        assert_eq!(display, b"02/29/2024");
        edit.text_built(&display, 120.0, 20.0, &host);

        // On the day field, Down from the 1st goes to the last day of the month
        edit.set_value(b"20240201T000000", &host);
        edit.input(Action::Right, &host);
        let result = edit.input(Action::Down, &host);
        assert!(result.update_text);
        assert_eq!(edit.display(&host), b"02/29/2024");

        // Months wrap without changing the year
        edit.set_value(b"20240115T000000", &host);
        edit.input(Action::Left, &host); // month field
        for _ in 0..12 {
            edit.input(Action::Up, &host);
        }
        assert_eq!(edit.display(&host), b"01/15/2024");
        edit.input(Action::Down, &host);
        assert_eq!(edit.display(&host), b"12/15/2024");

        // The day follows leap years and a date before 1970 is clamped to the epoch
        edit.set_value(b"20240229T000000", &host);
        edit.input(Action::Right, &host);
        edit.input(Action::Right, &host); // year field
        let result = edit.input(Action::Down, &host);
        assert!(result.update_text);
        assert_eq!(edit.display(&host), b"02/28/2023");
        edit.set_value(b"19720101T000000", &host);
        edit.input(Action::Down, &host);
        assert_eq!(edit.display(&host), b"01/01/1971");
        edit.set_value(b"19700102T000000", &host);
        edit.input(Action::Down, &host);
        assert_eq!(edit.value(), b"19700101T000000");
        assert_eq!(edit.display(&host), b"");
        edit.input(Action::Up, &host);
        assert_eq!(edit.display(&host), b"01/01/1971");

        // BACK restores the value from before the first OK
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"20240131T101112", &host);
        edit.input(Action::Ok, &host);
        edit.input(Action::Up, &host);
        assert_eq!(edit.display(&host), b"02/29/2024");
        let result = edit.input(Action::Back, &host);
        assert!(result.handled && result.update_text);
        assert_eq!(edit.selected_box(), None);
        assert_eq!(edit.value(), b"20240131T101112");
        assert_eq!(edit.display(&host), b"01/31/2024");

        // Leaving editing with OK keeps the edited value; the next edit remembers it
        edit.input(Action::Ok, &host);
        edit.input(Action::Up, &host);
        assert_eq!(edit.display(&host), b"02/29/2024");
        edit.input(Action::Ok, &host);
        assert_eq!(edit.selected_box(), None);
        let result = edit.input(Action::Up, &host);
        assert!(!result.handled && !result.update_text);
        edit.set_value(b"20240515T000000", &host);
        edit.input(Action::Ok, &host);
        edit.input(Action::Up, &host);
        edit.input(Action::Up, &host);
        assert_eq!(edit.display(&host), b"07/15/2024");
        edit.input(Action::Back, &host);
        assert_eq!(edit.value(), b"20240515T000000");

        // Left and right stop at the first and last boxes
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"20240131T000000", &host);
        let display = edit.display(&host);
        edit.text_built(&display, 120.0, 20.0, &host);
        edit.input(Action::Ok, &host);
        edit.input(Action::Left, &host);
        edit.input(Action::Left, &host);
        edit.input(Action::Left, &host);
        assert_eq!(edit.selected_box(), Some([0.0, -20.0, 20.0, 20.0]));
        edit.input(Action::Right, &host);
        assert_eq!(edit.selected_box(), Some([30.0, 0.0, 20.0, 20.0]));
        edit.input(Action::Right, &host);
        assert_eq!(edit.selected_box(), Some([60.0, 0.0, 40.0, 20.0]));
        edit.input(Action::Right, &host);
        assert_eq!(edit.selected_box(), Some([60.0, 0.0, 40.0, 20.0]));
    }

    #[test]
    fn starts_from_now_when_editing_an_unset_value() {
        let mut host = Fake::new();
        host.now = 1_700_000_000;
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        assert_eq!(edit.display(&host), b"");
        let result = edit.input(Action::Ok, &host);
        assert_eq!(
            result,
            InputResult {
                handled: true,
                update_text: true
            }
        );
        assert_eq!(edit.value(), b"20231114T221320");
        assert_eq!(edit.display(&host), b"11/14/2023");
    }

    #[test]
    fn relative_mode_is_read_only_and_refreshes_every_second() {
        let host = Fake::new();
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::RelativeToNow, &host);
        edit.set_value(b"20230101T000000", &host);
        edit.set_uppercase(true);
        assert_eq!(edit.display(&host), b"NEVER");
        let display = edit.display(&host);
        edit.text_built(&display, 50.0, 20.0, &host);
        assert_eq!(edit.selected_box(), None);
        assert_eq!(
            edit.text_built(&display, 50.0, 20.0, &host),
            Some([50.0, 20.0])
        );

        // OK is consumed but does not start editing
        assert_eq!(
            edit.input(Action::Ok, &host),
            InputResult {
                handled: true,
                update_text: false
            }
        );
        assert_eq!(edit.selected_box(), None);
        assert_eq!(
            edit.input(Action::Back, &host),
            InputResult {
                handled: false,
                update_text: false
            }
        );

        assert!(!edit.update(1000));
        assert!(edit.update(1));
        assert!(!edit.update(500));
        assert!(edit.update(501));
        assert!(!edit.update(-100));
    }

    #[test]
    fn text_cache_size_and_boxes_follow_font_measures() {
        let mut host = Fake::new();
        host.format = b"%d/%m/%Y".to_vec();
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"20240131T000000", &host);
        let display = edit.display(&host);
        assert_eq!(display, b"31/01/2024");

        // Auto size takes the metrics, and the boxes use sizeText
        let size = edit.text_built(&display, 130.0, 24.0, &host);
        assert_eq!(size, Some([130.0, 24.0]));
        assert_eq!(
            edit.cursor_boxes,
            vec![
                [0.0, -20.0, 20.0, 20.0],
                [30.0, 0.0, 20.0, 20.0],
                [60.0, 0.0, 40.0, 20.0],
            ]
        );
        assert_eq!(
            *host.measured.borrow(),
            vec![
                b"".to_vec(),
                b"31".to_vec(),
                b"31/".to_vec(),
                b"01".to_vec(),
                b"31/01/".to_vec(),
                b"2024".to_vec()
            ]
        );

        // Without auto size the size is not taken
        edit.set_auto_size(false);
        assert_eq!(edit.text_built(&display, 200.0, 30.0, &host), None);

        // Relative and empty displays have no boxes
        edit.set_display_mode(DisplayMode::RelativeToNow, &host);
        let display = edit.display(&host);
        edit.text_built(&display, 10.0, 10.0, &host);
        assert!(edit.cursor_boxes.is_empty());
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"19700101T000000", &host);
        assert_eq!(edit.display(&host), b"");
        edit.text_built(b"", 10.0, 10.0, &host);
        assert!(edit.cursor_boxes.is_empty());

        // Separators at the end make an empty last box, and only / - . split fields
        host.format = b"%d.%m-%Y/".to_vec();
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"20240131T000000", &host);
        let display = edit.display(&host);
        assert_eq!(display, b"31.01-2024/");
        edit.text_built(&display, 10.0, 10.0, &host);
        assert_eq!(
            edit.cursor_boxes,
            vec![
                [0.0, -20.0, 20.0, 20.0],
                [30.0, 0.0, 20.0, 20.0],
                [60.0, 0.0, 40.0, 20.0],
                [110.0, 20.0, 0.0, 0.0],
            ]
        );
        host.format = b"%d/%m/%Y".to_vec();
        edit.set_display_mode(DisplayMode::DateTime, &host);
        edit.set_value(b"20240131T123456", &host);
        let display = edit.display(&host);
        assert_eq!(display, b"31/01/2024 12:34:56");
        edit.text_built(&display, 10.0, 10.0, &host);
        assert_eq!(edit.cursor_boxes.len(), 3);
        assert_eq!(edit.cursor_boxes[2], [60.0, 0.0, 130.0, 20.0]);

        // Uppercase is applied before the boxes are cut
        host.format = b"abc %d/%m".to_vec();
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"20240131T000000", &host);
        assert_eq!(edit.display(&host), b"abc 31/01");
        edit.set_uppercase(true);
        assert_eq!(edit.display(&host), b"ABC 31/01");
        edit.set_uppercase(false);
        assert_eq!(edit.display(&host), b"abc 31/01");
    }

    #[test]
    fn keeps_the_dst_flag_when_a_date_is_edited() {
        let host = Fake::new();
        let mut edit = DateTimeEditComponent::new();
        edit.set_display_mode(DisplayMode::Date, &host);
        edit.set_value(b"20240715T120000", &host);
        edit.time.local.is_dst = 1;
        edit.input(Action::Ok, &host);
        edit.input(Action::Up, &host);
        assert_eq!(*host.to_time_is_dst.borrow(), vec![-1, 1]);
    }
}
