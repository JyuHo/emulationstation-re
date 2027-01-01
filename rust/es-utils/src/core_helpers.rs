//! The small pure helpers of es-core: texts, vectors, identifiers, loose JSON values, XML booleans and
//! the date of a ZIP entry.

use crate::json::Value;
use crate::numbers;

/// Eight uppercase hexadecimal digits, as `%08X`.
pub fn hex_string(color: u32) -> String {
    format!("{color:08X}")
}

/// Joins the texts with the separator between them, but never before the first one that is not empty.
pub fn join(items: &[&[u8]], separator: &[u8]) -> Vec<u8> {
    let mut data = Vec::new();
    for item in items {
        if !data.is_empty() {
            data.extend_from_slice(separator);
        }
        data.extend_from_slice(item);
    }
    data
}

/// The texts in byte order, as `std::sort` of `std::string` does.
pub fn sort_texts<'a>(items: &[&'a [u8]]) -> Vec<&'a [u8]> {
    let mut sorted = items.to_vec();
    sorted.sort_unstable();
    sorted
}

/// The texts in byte order, separated by commas. An empty text does not add a comma.
pub fn vector_to_comma_string(items: &[&[u8]]) -> Vec<u8> {
    let mut out = Vec::new();
    for item in sort_texts(items) {
        if !out.is_empty() {
            out.push(b',');
        }
        out.extend_from_slice(item);
    }
    out
}

/// The parts of a text between its commas, empty ones included.
pub fn comma_string_to_vector(text: &[u8]) -> Vec<Vec<u8>> {
    let mut parts = Vec::new();
    crate::text::split(text, b',', false, |part| parts.push(part.to_vec()));
    parts
}

/// `(float)(int)(value + 0.5f)`. Values outside the range of an `int`, and NaN, are undefined in C++ and
/// become the result of the saturating cast of Rust.
fn round_component(value: f32) -> f32 {
    (value + 0.5) as i32 as f32
}

pub fn vector2_round(vector: [f32; 2]) -> [f32; 2] {
    vector.map(round_component)
}

pub fn vector2_lerp(start: [f32; 2], end: [f32; 2], fraction: f32) -> [f32; 2] {
    [
        crate::math::lerp(start[0], end[0], fraction),
        crate::math::lerp(start[1], end[1], fraction),
    ]
}

/// `Vector2f::parseString`: two numbers separated by a space, or the same number for both.
pub fn vector2_parse(input: &[u8]) -> [f32; 2] {
    match input.iter().position(|byte| *byte == b' ') {
        Some(divider) => [
            numbers::to_float(&input[..divider]),
            // the old substring starts at the divider, so it keeps the space
            numbers::to_float(&input[divider..]),
        ],
        None => {
            let value = numbers::to_float(input);
            [value, value]
        }
    }
}

/// `std::to_string` of a float: six decimals, with the lower case `inf` and `nan` of C.
fn decimal6(value: f32) -> String {
    if value.is_nan() {
        return if value.is_sign_negative() {
            "-nan".to_string()
        } else {
            "nan".to_string()
        };
    }
    if value.is_infinite() {
        return if value < 0.0 {
            "-inf".to_string()
        } else {
            "inf".to_string()
        };
    }
    format!("{value:.6}")
}

pub fn vector2_to_string(vector: [f32; 2]) -> String {
    format!("{} {}", decimal6(vector[0]), decimal6(vector[1]))
}

pub fn vector3_round(vector: [f32; 3]) -> [f32; 3] {
    vector.map(round_component)
}

pub fn vector3_lerp(start: [f32; 3], end: [f32; 3], fraction: f32) -> [f32; 3] {
    [
        crate::math::lerp(start[0], end[0], fraction),
        crate::math::lerp(start[1], end[1], fraction),
        crate::math::lerp(start[2], end[2], fraction),
    ]
}

pub fn vector4_round(vector: [f32; 4]) -> [f32; 4] {
    vector.map(round_component)
}

pub fn vector4_lerp(start: [f32; 4], end: [f32; 4], fraction: f32) -> [f32; 4] {
    [
        crate::math::lerp(start[0], end[0], fraction),
        crate::math::lerp(start[1], end[1], fraction),
        crate::math::lerp(start[2], end[2], fraction),
        crate::math::lerp(start[3], end[3], fraction),
    ]
}

/// `Vector4f::operator*=(const Vector2f&)`: x and z take the x of the other, y and w its y.
pub fn vector4_scale_vector2(vector: [f32; 4], other: [f32; 2]) -> [f32; 4] {
    [
        vector[0] * other[0],
        vector[1] * other[1],
        vector[2] * other[0],
        vector[3] * other[1],
    ]
}

/// The words of a version 4 UUID, with lowercase hexadecimal digits.
pub fn format_uuid(mut bytes: [u8; 16]) -> [u8; 36] {
    bytes[6] = (bytes[6] & 0x0F) | 0x40;
    bytes[8] = (bytes[8] & 0x3F) | 0x80;
    const HEX: &[u8; 16] = b"0123456789abcdef";
    let mut out = [0u8; 36];
    let mut place = 0;
    for (index, byte) in bytes.iter().enumerate() {
        if matches!(index, 4 | 6 | 8 | 10) {
            out[place] = b'-';
            place += 1;
        }
        out[place] = HEX[usize::from(byte >> 4)];
        out[place + 1] = HEX[usize::from(byte & 0x0F)];
        place += 2;
    }
    out
}

/// A version 4 UUID with random bytes. If the system cannot give random bytes, zeros are used.
pub fn generate_uuid() -> [u8; 36] {
    let mut bytes = [0u8; 16];
    let _ = crate::os::random(&mut bytes);
    format_uuid(bytes)
}

/// `JsonLoose.h`: 0 for anything that is not a whole number that an `int` can hold.
pub fn small_integer(value: Option<&Value>) -> i32 {
    match value {
        Some(Value::Integer(number)) => i32::try_from(*number).unwrap_or(0),
        _ => 0,
    }
}

/// `JsonLoose.h`: a text that says a number, or a whole number that an `int` can hold.
pub fn loose_integer(value: Option<&Value>) -> i32 {
    match value {
        Some(Value::Text(text)) => numbers::to_integer(text),
        _ => small_integer(value),
    }
}

/// `JsonLoose.h`: a whole number written as a text, or the text itself.
pub fn loose_text(value: Option<&Value>) -> Vec<u8> {
    match value {
        Some(Value::Integer(number)) => number.to_string().into_bytes(),
        Some(Value::Text(text)) => text.clone(),
        _ => Vec::new(),
    }
}

/// `XmlNode::booleanAttribute`: whether the first byte is 1, t, T, y or Y.
pub fn xml_boolean(value: &[u8]) -> bool {
    value
        .first()
        .is_some_and(|byte| matches!(byte, b'1' | b't' | b'T' | b'y' | b'Y'))
}

/// The date and the time of a ZIP entry, as the `tm` fields of C.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct DosTimeFields {
    pub year: i32,
    pub month: i32,
    pub day: i32,
    pub hour: i32,
    pub minute: i32,
    pub second: i32,
}

/// The fields of `struct tm` that the date and the time of DOS define.
pub fn dos_time_fields(date: u16, time: u16) -> DosTimeFields {
    DosTimeFields {
        year: i32::from((date >> 9) & 127) + 80,
        month: i32::from((date >> 5) & 15) - 1,
        day: i32::from(date & 31),
        hour: i32::from((time >> 11) & 31),
        minute: i32::from((time >> 5) & 63),
        second: (i32::from(time) << 1) & 62,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn bytes(text: &str) -> &[u8] {
        text.as_bytes()
    }

    #[test]
    fn texts() {
        assert_eq!(hex_string(0x000000FF), "000000FF");
        assert_eq!(hex_string(0xDEADBEEF), "DEADBEEF");
        assert_eq!(hex_string(0xABC), "00000ABC");
        assert_eq!(join(&[], bytes(",")), b"");
        assert_eq!(join(&[bytes("a")], bytes(", ")), b"a");
        assert_eq!(join(&[bytes(""), bytes("a")], bytes(",")), b"a");
        assert_eq!(
            join(&[bytes("a"), bytes(""), bytes("b")], bytes(", ")),
            b"a, , b"
        );
        assert_eq!(
            vector_to_comma_string(&[bytes("b"), bytes("a"), bytes("")]),
            b"a,b"
        );
        assert_eq!(
            vector_to_comma_string(&[bytes(""), bytes("b"), bytes("a"), bytes("a")]),
            b"a,a,b"
        );
        assert_eq!(vector_to_comma_string(&[]), b"");
        assert_eq!(
            comma_string_to_vector(b"a,,b,"),
            vec![b"a".to_vec(), b"".to_vec(), b"b".to_vec(), b"".to_vec()]
        );
        assert_eq!(comma_string_to_vector(b""), Vec::<Vec<u8>>::new());
        assert_eq!(
            sort_texts(&[bytes("b"), bytes("a")]),
            vec![bytes("a"), bytes("b")]
        );
    }

    #[test]
    fn vectors() {
        assert_eq!(vector2_round([1.5, -1.5]), [2.0, -1.0]);
        // 0.49999997 + 0.5 rounds to 1 in float, so the truncation gives 1 as in C++
        assert_eq!(vector2_round([0.49999997, 0.4]), [1.0, 0.0]);
        assert_eq!(vector2_lerp([0.0, 0.0], [10.0, 20.0], 0.25), [2.5, 5.0]);
        assert_eq!(vector2_parse(b"1 2"), [1.0, 2.0]);
        assert_eq!(vector2_parse(b" 1"), [0.0, 1.0]);
        assert_eq!(vector2_parse(b"1 2 3"), [1.0, 2.0]);
        assert_eq!(vector2_parse(b"1.5"), [1.5, 1.5]);
        assert_eq!(vector2_parse(b"x y"), [0.0, 0.0]);
        assert_eq!(vector2_to_string([1.5, -2.0]), "1.500000 -2.000000");
        assert_eq!(vector2_to_string([f32::NAN, f32::INFINITY]), "nan inf");
        assert_eq!(vector3_round([1.5, -1.5, 0.5]), [2.0, -1.0, 1.0]);
        assert_eq!(
            vector3_lerp([0.0, 1.0, 2.0], [2.0, 3.0, 4.0], 0.5),
            [1.0, 2.0, 3.0]
        );
        assert_eq!(vector4_round([1.5, -1.5, 0.4, -0.4]), [2.0, -1.0, 0.0, 0.0]);
        assert_eq!(
            vector4_lerp([0.0, 0.0, 0.0, 0.0], [2.0, 4.0, 6.0, 8.0], 0.5),
            [1.0, 2.0, 3.0, 4.0]
        );
        assert_eq!(
            vector4_scale_vector2([1.0, 2.0, 3.0, 4.0], [5.0, 6.0]),
            [5.0, 12.0, 15.0, 24.0]
        );
    }

    #[test]
    fn identifiers() {
        let uuid = format_uuid([0xFF; 16]);
        assert_eq!(uuid, *b"ffffffff-ffff-4fff-bfff-ffffffffffff");
        let zero = format_uuid([0; 16]);
        assert_eq!(zero, *b"00000000-0000-4000-8000-000000000000");
        let generated = generate_uuid();
        assert_eq!(generated[8], b'-');
        assert_eq!(generated[13], b'-');
        assert_eq!(generated[18], b'-');
        assert_eq!(generated[23], b'-');
        assert_eq!(generated[14], b'4');
        assert!(matches!(generated[19], b'8' | b'9' | b'a' | b'b'));
        assert!(generate_uuid() != generated);
    }

    #[test]
    fn loose_json() {
        assert_eq!(small_integer(None), 0);
        assert_eq!(small_integer(Some(&Value::Integer(42))), 42);
        assert_eq!(
            small_integer(Some(&Value::Integer(i64::from(i32::MAX) + 1))),
            0
        );
        assert_eq!(small_integer(Some(&Value::Float(1.0))), 0);
        assert_eq!(small_integer(Some(&Value::Text(b"1".to_vec()))), 0);
        assert_eq!(loose_integer(Some(&Value::Text(b" 12".to_vec()))), 12);
        assert_eq!(loose_integer(Some(&Value::Text(b"12x".to_vec()))), 0);
        assert_eq!(loose_integer(Some(&Value::Integer(7))), 7);
        assert_eq!(loose_integer(Some(&Value::Large(u64::MAX))), 0);
        assert_eq!(loose_text(Some(&Value::Integer(-12))), b"-12");
        assert_eq!(loose_text(Some(&Value::Text(b"ab".to_vec()))), b"ab");
        assert_eq!(loose_text(Some(&Value::Float(1.0))), b"");
        assert_eq!(loose_text(None), b"");
    }

    #[test]
    fn xml_booleans_and_dos_time() {
        for (text, wanted) in [
            (&b""[..], false),
            (b"1", true),
            (b"t", true),
            (b"T", true),
            (b"y", true),
            (b"Y", true),
            (b"true", true),
            (b"0", false),
            (b"false", false),
            (b" 1", false),
            (b"\0t", false),
        ] {
            assert_eq!(xml_boolean(text), wanted, "{text:?}");
        }
        assert_eq!(
            dos_time_fields(0, 0),
            DosTimeFields {
                year: 80,
                month: -1,
                day: 0,
                hour: 0,
                minute: 0,
                second: 0
            }
        );
        // 2024-02-29 23:59:58: ((2024 - 1980) << 9) | (2 << 5) | 29, (23 << 11) | (59 << 5) | 29
        let date = ((2024 - 1980) << 9) | (2 << 5) | 29;
        let time = (23 << 11) | (59 << 5) | 29;
        assert_eq!(
            dos_time_fields(date, time),
            DosTimeFields {
                year: 124,
                month: 1,
                day: 29,
                hour: 23,
                minute: 59,
                second: 58
            }
        );
        assert_eq!(dos_time_fields(u16::MAX, u16::MAX).second, 62);
    }
}
