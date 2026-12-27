//! The values of the properties.

use super::{Host, Level};
use crate::{color, numbers, text};

/// What a property expects.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Rect,
    Pair,
    Path,
    Text,
    Color,
    Float,
    Bool,
}

#[derive(Clone, Debug, PartialEq)]
pub enum Value {
    Rect([f32; 4]),
    Pair([f32; 2]),
    /// Also the paths.
    Text(Box<[u8]>),
    Color(u32),
    Float(f32),
    Bool(bool),
}

impl From<&[u8]> for Value {
    fn from(text: &[u8]) -> Self {
        Value::Text(text.into())
    }
}

/// A path is taken as it is.
pub fn read(kind: Kind, text: &[u8], host: &dyn Host) -> Value {
    match kind {
        Kind::Rect => Value::Rect(rect(text)),
        Kind::Pair => Value::Pair(pair(text)),
        Kind::Path | Kind::Text => text.into(),
        Kind::Color => Value::Color(color::parse(text).unwrap_or_else(|| {
            let parts = [
                &b"Invalid color (bad length, \""[..],
                text,
                b"\" - must be 6 or 8)",
            ];
            host.log(Level::Warning, &parts.concat());
            0
        })),
        Kind::Float => Value::Float(numbers::to_float(text)),
        Kind::Bool => Value::Bool(matches!(
            text.first(),
            Some(b'1' | b't' | b'T' | b'y' | b'Y')
        )),
    }
}

/// One number is for both.
fn pair(text: &[u8]) -> [f32; 2] {
    let space = text.iter().position(|byte| *byte == b' ');
    let (x, y) = space.map_or((text, text), |at| text.split_at(at));
    [numbers::to_float(x), numbers::to_float(y)]
}

/// One number is for the four sides, and two are for the horizontal and vertical ones.
fn rect(text: &[u8]) -> [f32; 4] {
    let mut rest = skip_spaces(text::until_zero(text));
    let mut numbers = Vec::with_capacity(4);
    while !rest.is_empty() && numbers.len() < 4 {
        numbers.push(next_number(&mut rest));
        rest = skip_spaces(rest);
    }
    match numbers[..] {
        [all] => [all; 4],
        [x, y] => [x, y, x, y],
        [x, y, z, w] => [x, y, z, w],
        _ => [0.0; 4],
    }
}

fn skip_spaces(text: &[u8]) -> &[u8] {
    let spaces = text.iter().take_while(|byte| **byte == b' ').count();
    &text[spaces..]
}

/// A byte that is in no number gives 0, and stays there: so do the next numbers.
fn next_number(rest: &mut &[u8]) -> f32 {
    let sign = if rest[0] == b'-' { -1 } else { 1 };
    if matches!(rest[0], b'-' | b'+') {
        *rest = &rest[1..];
    }
    let (value, _) = digits(rest);
    let mut number = (sign * value) as f32;
    if let [b'.', decimals @ ..] = *rest {
        *rest = decimals;
        let (decimals, weight) = digits(rest);
        number = sign as f32 * (value as f32 + decimals as f32 / weight as f32);
    }
    match rest.first() {
        None | Some(b' ') => number,
        _ => 0.0,
    }
}

/// The number, and 10 for each of its digits.
fn digits(rest: &mut &[u8]) -> (i64, i64) {
    let (mut value, mut weight) = (0i64, 1i64);
    while let [digit @ b'0'..=b'9', next @ ..] = *rest {
        value = value.wrapping_mul(10).wrapping_add(i64::from(digit - b'0'));
        weight = weight.wrapping_mul(10);
        *rest = next;
    }
    (value, weight)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rects() {
        for (text, expected) in [
            ("", [0.0; 4]),
            ("  0.5 ", [0.5; 4]),
            ("1 -2", [1.0, -2.0, 1.0, -2.0]),
            ("1 2 3", [0.0; 4]),
            ("1 +2.25  3 .5 9", [1.0, 2.25, 3.0, 0.5]),
            ("1 a 3 4", [1.0, 0.0, 0.0, 0.0]),
            ("1x 2", [0.0; 4]),
            ("1.5.5", [0.0, 0.5, 0.0, 0.5]),
        ] {
            assert_eq!(rect(text.as_bytes()), expected, "{text}");
        }
    }

    #[test]
    fn pairs() {
        assert_eq!(pair(b"0.5 2"), [0.5, 2.0]);
        assert_eq!(pair(b"3"), [3.0, 3.0]);
        assert_eq!(pair(b""), [0.0, 0.0]);
    }
}
