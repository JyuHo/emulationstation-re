//! Numbers written in settings, themes and game lists. What is not a number gives 0.
//!
//! A number may have spaces before it and anything after a space that follows it. It is never written in
//! the way of a country: the decimal point is always a dot.

use crate::text::until_zero;

/// More decimals than this change nothing to a double, and would not fit in an i64.
const MAX_DECIMALS: u32 = 18;

struct Number<'a> {
    negative: bool,
    digits: &'a [u8],
}

fn number(text: &[u8]) -> Number<'_> {
    let text = until_zero(text);
    let start = text.iter().position(|b| *b != b' ').unwrap_or(text.len());
    match text[start..].split_first() {
        Some((sign @ (b'-' | b'+'), digits)) => Number {
            negative: *sign == b'-',
            digits,
        },
        _ => Number {
            negative: false,
            digits: &text[start..],
        },
    }
}

/// The value of `digits`, or `None` if there is something else. A number too large wraps around.
fn whole(digits: &[u8]) -> Option<i64> {
    digits.iter().try_fold(0i64, |value, byte| {
        let digit = byte.is_ascii_digit().then(|| i64::from(byte - b'0'))?;
        Some(value.wrapping_mul(10).wrapping_add(digit))
    })
}

fn until<'a>(text: &'a [u8], ends: &[u8]) -> &'a [u8] {
    let end = text.iter().position(|byte| ends.contains(byte));
    &text[..end.unwrap_or(text.len())]
}

/// The decimals are left out, not rounded.
pub fn to_integer(text: &[u8]) -> i32 {
    let number = number(text);
    let value = whole(until(number.digits, b". \r\n")).unwrap_or(0);
    let value = if number.negative {
        value.wrapping_neg()
    } else {
        value
    };
    value as i32 // keeps the low bits, as the C++ code did
}

/// A number with decimals, before it becomes a float or a double.
struct Decimal {
    negative: bool,
    value: i64,
    /// The decimals, and the power of ten that divides them
    decimals: Option<(i64, i64)>,
}

fn decimal(text: &[u8]) -> Option<Decimal> {
    let number = number(text);
    let digits = until(number.digits, b" ");
    let value = until(digits, b".");
    let decimals = match digits.get(value.len() + 1..) {
        None if digits.len() == value.len() => None,
        rest => {
            let rest = rest.unwrap_or_default();
            whole(rest)?; // all of them must be digits
            let kept = &rest[..rest.len().min(MAX_DECIMALS as usize)];
            Some((whole(kept)?, 10i64.pow(kept.len() as u32)))
        }
    };
    Some(Decimal {
        negative: number.negative,
        value: whole(value)?,
        decimals,
    })
}

macro_rules! to_floating {
    ($name:ident, $type:ty) => {
        pub fn $name(text: &[u8]) -> $type {
            let Some(number) = decimal(text) else {
                return 0.0;
            };
            let Some((decimals, weight)) = number.decimals else {
                let value = number.value;
                return if number.negative {
                    value.wrapping_neg()
                } else {
                    value
                } as $type;
            };
            let value = number.value as $type + decimals as $type / weight as $type;
            if number.negative {
                -value
            } else {
                value
            }
        }
    };
}

to_floating!(to_float, f32);
to_floating!(to_double, f64);

/// Hexadecimal, with or without `0x`. Spaces are ignored.
pub fn from_hex(text: &[u8]) -> u32 {
    let mut value = 0u32;
    let mut shift = 0;
    for byte in text.iter().rev() {
        let digit = match byte {
            b' ' => continue,
            b'x' | b'X' => return value,
            _ => match char::from(*byte).to_digit(16) {
                Some(digit) => digit,
                None => return 0,
            },
        };
        // beyond 8 digits it starts again from the lowest bits, like the processor
        value = value.wrapping_add(digit.wrapping_shl(shift));
        shift += 4;
    }
    value
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn integers() {
        for (text, value) in [
            ("42", 42),
            ("  -7", -7),
            ("+3.9", 3),
            ("12 px", 12),
            ("5\r\n", 5),
            ("", 0),
            ("-", 0),
            ("12px", 0),
            ("4294967297", 1),
        ] {
            assert_eq!(to_integer(text.as_bytes()), value, "{text}");
        }
    }

    #[test]
    fn decimals() {
        for (text, value) in [
            ("1.5", 1.5),
            (" -0.25 s", -0.25),
            ("3", 3.0),
            ("2.", 2.0),
            (".5", 0.5),
            ("1.5x", 0.0),
            ("1,5", 0.0),
            ("1.2.3", 0.0),
            ("0.50000000000000000000000000", 0.5),
        ] {
            assert_eq!(to_double(text.as_bytes()), value, "{text}");
            assert_eq!(to_float(text.as_bytes()), value as f32, "{text}");
        }
        assert_eq!(to_float(b"0.1"), 0.1);
    }

    #[test]
    fn hexadecimal() {
        assert_eq!(from_hex(b"FF00ff80"), 0xff00_ff80);
        assert_eq!(from_hex(b"0x1F"), 0x1f);
        assert_eq!(from_hex(b"1 2"), 0x12);
        assert_eq!(from_hex(b"12G"), 0);
        assert_eq!(from_hex(b""), 0);
    }
}
