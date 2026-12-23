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

/// The number at the start of a text, and its length: `strtod` of C, for the expressions of themes. Blanks
/// before it are accepted, and there can be an exponent, or hexadecimal digits after `0x`.
pub fn leading_double(text: &[u8]) -> (f64, usize) {
    let blanks = count(text, |byte| matches!(byte, b' ' | b'\t'..=b'\r'));
    let negative = text.get(blanks) == Some(&b'-');
    let start = blanks + usize::from(negative || text.get(blanks) == Some(&b'+'));
    let digits = &text[start..];

    let (value, length) = if starts_with(digits, b"infinity") {
        (f64::INFINITY, 8)
    } else if starts_with(digits, b"inf") {
        (f64::INFINITY, 3)
    } else if starts_with(digits, b"nan") {
        (f64::NAN.copysign(1.0), 3)
    } else {
        hexadecimal(digits).unwrap_or_else(|| decimal_start(digits))
    };
    match length {
        0 => (0.0, 0),
        _ if negative => (-value, start + length),
        _ => (value, start + length),
    }
}

fn starts_with(text: &[u8], word: &[u8]) -> bool {
    text.get(..word.len())
        .is_some_and(|start| start.eq_ignore_ascii_case(word))
}

fn count(text: &[u8], accept: impl Fn(&u8) -> bool) -> usize {
    text.iter().take_while(|byte| accept(byte)).count()
}

/// The length of the digits and of the point among them. There must be a digit.
fn mantissa(text: &[u8], accept: fn(&u8) -> bool) -> Option<usize> {
    let whole = count(text, accept);
    let decimals = match text.get(whole) {
        Some(b'.') => count(&text[whole + 1..], accept),
        _ => return (whole > 0).then_some(whole),
    };
    (whole + decimals > 0).then_some(whole + 1 + decimals)
}

/// The length of an exponent, or 0 if it has no digits.
fn exponent(text: &[u8], letter: u8) -> usize {
    if !text
        .first()
        .is_some_and(|b| b.eq_ignore_ascii_case(&letter))
    {
        return 0;
    }
    let sign = usize::from(matches!(text.get(1), Some(b'-' | b'+')));
    match count(&text[1 + sign..], u8::is_ascii_digit) {
        0 => 0,
        digits => 1 + sign + digits,
    }
}

fn decimal_start(text: &[u8]) -> (f64, usize) {
    let Some(length) = mantissa(text, u8::is_ascii_digit) else {
        return (0.0, 0);
    };
    let length = length + exponent(&text[length..], b'e');
    let value = std::str::from_utf8(&text[..length]).map(str::parse);
    (value.ok().and_then(Result::ok).unwrap_or_default(), length)
}

fn hexadecimal(text: &[u8]) -> Option<(f64, usize)> {
    if !starts_with(text, b"0x") {
        return None;
    }
    let digits = &text[2..];
    let length = mantissa(digits, u8::is_ascii_hexdigit)?;
    let (mut value, mut power, mut decimals) = (0u64, 0i32, false);
    for byte in &digits[..length] {
        let Some(digit) = char::from(*byte).to_digit(16) else {
            decimals = true;
            continue;
        };
        if value >> 60 == 0 {
            value = (value << 4) | u64::from(digit);
            power -= if decimals { 4 } else { 0 };
        } else {
            value |= u64::from(digit != 0); // too small to count, but not for the rounding
            power += if decimals { 0 } else { 4 };
        }
    }
    let exponent = exponent(&digits[length..], b'p');
    let written = std::str::from_utf8(&digits[length..][..exponent]).unwrap_or_default();
    if let Some(written) = written.get(1..) {
        let limit = if written.starts_with('-') {
            -9999
        } else {
            9999
        };
        power = power.saturating_add(written.parse::<i32>().unwrap_or(limit).clamp(-9999, 9999));
    }
    Some((value as f64 * 2f64.powi(power), 2 + length + exponent))
}

/// The number that a text starts with, even as `0x1F`, as pugixml reads it. It stays between the bounds.
pub fn integer(text: &[u8], min: i64, max: i64) -> i64 {
    let text = text.trim_ascii_start();
    let is_negative = text.starts_with(b"-");
    let digits = text
        .strip_prefix(b"-")
        .or(text.strip_prefix(b"+"))
        .unwrap_or(text);
    let hexadecimal = digits.strip_prefix(b"0x").or(digits.strip_prefix(b"0X"));
    let (digits, radix) = hexadecimal.map_or((digits, 10), |digits| (digits, 16));

    let digits = digits
        .iter()
        .map_while(|byte| char::from(*byte).to_digit(radix));
    let value = digits.fold(0i64, |value, digit| {
        value
            .saturating_mul(i64::from(radix))
            .saturating_add(i64::from(digit))
    });
    let value = if is_negative { -value } else { value };
    value.clamp(min, max)
}

/// The shortest writing of a number with `digits` digits at most, as `%g` of C does.
pub fn general(value: f64, digits: usize) -> String {
    if !value.is_finite() {
        return value.to_string().to_ascii_lowercase();
    }
    let without_zeros = |text: &str| match text.contains('.') {
        true => text.trim_end_matches('0').trim_end_matches('.').to_string(),
        false => text.to_string(),
    };
    let text = format!("{value:.*e}", digits - 1);
    let (number, exponent) = text.split_once('e').unwrap_or((&text, "0"));
    let exponent: i32 = exponent.parse().unwrap_or(0);
    if exponent < -4 || exponent >= digits as i32 {
        let sign = if exponent < 0 { '-' } else { '+' };
        return format!("{}e{sign}{:02}", without_zeros(number), exponent.abs());
    }
    let decimals = (digits as i32 - 1 - exponent) as usize;
    without_zeros(&format!("{value:.decimals$}"))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn integers() {
        for (text, value) in [
            ("12", 12),
            (" -7x", -7),
            ("+0x1F", 31),
            ("", 0),
            ("x", 0),
            ("99999999999999999999999", i32::MAX),
            ("-2147483649", i32::MIN),
            ("-0xFFFFFFFFFF", i32::MIN),
        ] {
            let bounds = (i32::MIN.into(), i32::MAX.into());
            assert_eq!(
                integer(text.as_bytes(), bounds.0, bounds.1),
                value.into(),
                "{text}"
            );
        }
        assert_eq!(integer(b"4294967296", 0, u32::MAX.into()), u32::MAX.into());
    }

    #[test]
    fn general_writing() {
        for (value, text) in [
            (0.0, "0"),
            (2.5, "2.5"),
            (-100.0, "-100"),
            (f64::from(0.1f32), "0.100000001"),
            (1e9, "1e+09"),
            (123456789.0, "123456789"),
            (0.0001, "0.0001"),
            (0.00001234, "1.234e-05"),
        ] {
            assert_eq!(general(value, 9), text);
        }
    }

    #[test]
    fn numbers_at_the_start() {
        for (text, value, length) in [
            ("12", 12.0, 2),
            ("1.5.5", 1.5, 3),
            (" -.5e1x", -5.0, 6),
            ("2e", 2.0, 1),
            ("2e+", 2.0, 1),
            ("0x1Fg", 31.0, 4),
            ("0x.8p1", 1.0, 6),
            ("0x", 0.0, 1),
            ("Infinity", f64::INFINITY, 8),
            (".", 0.0, 0),
            ("abc", 0.0, 0),
            ("", 0.0, 0),
        ] {
            assert_eq!(leading_double(text.as_bytes()), (value, length), "{text}");
        }
    }

    #[test]
    fn bounded_integers() {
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
