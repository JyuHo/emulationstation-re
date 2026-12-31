//! The fields of the answers of a `RomM` server: a missing field, or one of another type, gives the default.

use crate::json::Json;
use crate::json_view::View;
use crate::text::until_zero;

fn field<'a>(json: Option<&'a Json>, node: usize, key: &[u8]) -> Option<View<'a>> {
    let key = std::str::from_utf8(key).ok()?;
    Some(View::at(json?, node).get(key))
}

fn shown(view: View) -> &[u8] {
    until_zero(view.text())
}

/// The text of a field, up to its first zero.
pub fn str(json: Option<&Json>, node: usize, key: &[u8]) -> Vec<u8> {
    field(json, node, key)
        .map(|value| shown(value).to_vec())
        .unwrap_or_default()
}

/// A whole number of a field, without its decimals; the default when a `long long` cannot hold it.
pub fn integer(json: Option<&Json>, node: usize, key: &[u8], default: i64) -> i64 {
    let Some(value) = field(json, node, key) else {
        return default;
    };
    if let Some(integer) = value.integer::<i64>() {
        return integer;
    }
    let Some(number) = value.number() else {
        return default;
    };
    const LIMIT: f64 = 9_223_372_036_854_775_808.0;
    if (-LIMIT..LIMIT).contains(&number) {
        number as i64
    } else {
        default
    }
}

/// The same for an `int`.
pub fn small_integer(json: Option<&Json>, node: usize, key: &[u8], default: i32) -> i32 {
    let value = integer(json, node, key, i64::from(default));
    i32::try_from(value).unwrap_or(default)
}

/// The number of a field.
pub fn number(json: Option<&Json>, node: usize, key: &[u8], default: f64) -> f64 {
    field(json, node, key)
        .and_then(View::number)
        .unwrap_or(default)
}

/// The truth of a boolean field.
pub fn boolean(json: Option<&Json>, node: usize, key: &[u8], default: bool) -> bool {
    let Some(value) = field(json, node, key) else {
        return default;
    };
    if value.is_true() {
        true
    } else if value.is_false() {
        false
    } else {
        default
    }
}

/// The texts of an array, joined with `separator`.
pub fn join(json: Option<&Json>, node: usize, key: &[u8], separator: &[u8]) -> Vec<u8> {
    let Some(list) = field(json, node, key) else {
        return Vec::new();
    };
    if !list.is_array() {
        return Vec::new();
    }
    let mut out = Vec::new();
    for item in list.items() {
        if !item.is_text() {
            continue;
        }
        if !out.is_empty() {
            out.extend_from_slice(separator);
        }
        out.extend_from_slice(shown(item));
    }
    out
}

/// The first text of an array, empty when it starts with something else or is missing.
pub fn first(json: Option<&Json>, node: usize, key: &[u8]) -> Vec<u8> {
    let Some(list) = field(json, node, key) else {
        return Vec::new();
    };
    if !list.is_array() {
        return Vec::new();
    }
    list.items()
        .next()
        .map(|item| shown(item).to_vec())
        .unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_fields() {
        let json = Json::parse(
            br#"{"id":7,"big":9223372036854775807,"huge":9223372036854775808,"half":-1.9,
                "text":"a\u0000b","flag":true,"no":false,"list":["a","b",3,"c"],"nums":[1,2]}"#,
        )
        .unwrap();
        let j = Some(&json);
        assert_eq!(str(j, 0, b"text"), b"a");
        assert_eq!(str(j, 0, b"missing"), b"");
        assert_eq!(str(j, 0, b"nums"), b"");

        assert_eq!(integer(j, 0, b"id", 5), 7);
        assert_eq!(integer(j, 0, b"big", 5), i64::MAX);
        assert_eq!(integer(j, 0, b"huge", 5), 5);
        assert_eq!(integer(j, 0, b"half", 5), -1);
        assert_eq!(integer(j, 0, b"text", 5), 5);
        assert_eq!(small_integer(j, 0, b"id", 5), 7);
        assert_eq!(small_integer(j, 0, b"big", 5), 5);

        assert_eq!(number(j, 0, b"half", 9.5), -1.9);
        assert_eq!(number(j, 0, b"text", 9.5), 9.5);
        assert!(boolean(j, 0, b"flag", false));
        assert!(!boolean(j, 0, b"no", true));
        assert!(boolean(j, 0, b"text", true));
        assert_eq!(join(j, 0, b"list", b","), b"a,b,c");
        assert_eq!(join(j, 0, b"nums", b","), b"");
        assert_eq!(join(j, 0, b"missing", b","), b"");
        assert_eq!(first(j, 0, b"list"), b"a");
        assert_eq!(first(j, 0, b"nums"), b"");
    }

    #[test]
    fn missing_values() {
        let json = Json::parse(b"{\"a\":{\"b\":1}}").unwrap();
        assert_eq!(str(Some(&json), 0, b"x"), b"");
        assert_eq!(integer(Some(&json), 0, b"x", 3), 3);
        assert_eq!(str(None, 0, b"x"), b"");
        assert!(!boolean(None, 0, b"x", false));
        assert!(boolean(None, 0, b"x", true));
    }
}
