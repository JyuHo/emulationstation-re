//! What the clock at the bottom of the screen shows and when it changes.

use crate::time::{self, Date};

/// What one frame of the clock did.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Update {
    pub visible: bool,
    /// The new time, when it had to change.
    pub text: Option<Vec<u8>>,
}

/// `elapsed`: the milliseconds before the text changes again; it starts at 0. `is_shown`: the setting `DrawClock`.
/// `is_12`: the setting `ClockMode12`. `now` is only asked when the time has to be written.
pub fn update(
    elapsed: &mut i32,
    delta: i32,
    is_shown: bool,
    is_12: bool,
    now: impl FnOnce() -> Date,
) -> Update {
    if !is_shown {
        return Update {
            visible: false,
            text: None,
        };
    }
    *elapsed = elapsed.wrapping_sub(delta);
    let mut text = None;
    if *elapsed <= 0 {
        let date = now();
        // A computer without a clock that is set (a Raspberry Pi without a network) has no useful date.
        if date.year > 100 {
            let format: &[u8] = if is_12 { b"%I:%M %p" } else { b"%H:%M" };
            let mut out = Vec::with_capacity(8);
            time::format(&date, format, &mut out);
            text = Some(out);
        }
        *elapsed = 1000;
    }
    Update {
        visible: true,
        text,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn date(year: i32, hour: i32, minute: i32) -> Date {
        Date {
            year: year - 1900,
            month: 0,
            day: 1,
            hour,
            minute,
            second: 0,
        }
    }

    #[test]
    fn waits_one_second_and_asks_the_time_only_then() {
        let mut elapsed = 0;
        let mut asked = 0;
        let result = update(&mut elapsed, 16, true, false, || {
            asked += 1;
            date(2026, 13, 5)
        });
        assert!(result.visible);
        assert_eq!(result.text.as_deref(), Some(b"13:05".as_slice()));
        assert_eq!(asked, 1);

        let result = update(&mut elapsed, 500, true, false, || {
            asked += 1;
            date(2026, 13, 6)
        });
        assert_eq!((result.visible, result.text), (true, None));
        assert_eq!(asked, 1);

        let result = update(&mut elapsed, 500, true, false, || {
            asked += 1;
            date(2026, 13, 6)
        });
        assert_eq!(result.text.as_deref(), Some(b"13:06".as_slice()));
        assert_eq!(asked, 2);
    }

    #[test]
    fn hides_and_keeps_its_time_while_hidden() {
        let mut elapsed = 0;
        let hidden = update(&mut elapsed, -50, false, false, || {
            panic!("must not ask the time")
        });
        assert_eq!((hidden.visible, hidden.text), (false, None));
        // The timer was not changed while hidden
        let result = update(&mut elapsed, 16, true, false, || date(2026, 1, 2));
        assert_eq!(result.text.as_deref(), Some(b"01:02".as_slice()));
    }

    #[test]
    fn ignores_a_clock_that_is_not_set_and_uses_12_hours() {
        let mut elapsed = 0;
        let result = update(&mut elapsed, 16, true, true, || date(1970, 13, 5));
        assert_eq!((result.visible, result.text), (true, None));
        // The timer still waits a second after a date that was too old
        assert_eq!(
            update(&mut elapsed, 500, true, true, || panic!("too early")).text,
            None
        );
        let result = update(&mut elapsed, 500, true, true, || date(2026, 13, 5));
        assert_eq!(result.text.as_deref(), Some(b"01:05 PM".as_slice()));
        let mut elapsed = 0;
        assert_eq!(
            update(&mut elapsed, 0, true, true, || date(2026, 0, 5))
                .text
                .as_deref(),
            Some(b"12:05 AM".as_slice())
        );
    }
}
