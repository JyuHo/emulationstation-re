//! The expressions of the themes, such as `{game:rating} > 0.5 ? "good" : "bad"`.
//!
//! An expression is evaluated in three steps, and the first two only change its text: the calls are
//! replaced by their results, then the conditions by the part they choose; what is left is computed.
//! The variables and the functions belong to the [`Host`].

mod calls;
mod compute;
mod condition;
pub mod methods;

use crate::text::{find, replace, until_zero};
use std::borrow::Cow;

/// A number, a text, both when one was made from the other, or nothing.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Value {
    pub number: Option<f64>,
    pub text: Option<Vec<u8>>,
}

impl From<f64> for Value {
    fn from(number: f64) -> Self {
        Value {
            number: Some(number),
            text: None,
        }
    }
}

impl From<&[u8]> for Value {
    fn from(text: &[u8]) -> Self {
        Value {
            number: None,
            text: Some(text.to_vec()),
        }
    }
}

impl Value {
    pub(crate) fn to_number(&self) -> f64 {
        let text = self.text.as_deref().unwrap_or_default();
        self.number
            .unwrap_or_else(|| crate::numbers::leading_double(text).0)
    }

    fn to_text(&self) -> Vec<u8> {
        let number = self.number.unwrap_or_default();
        self.text
            .clone()
            .unwrap_or_else(|| write_number(number).into_bytes())
    }
}

/// Like `%f` of C, or without decimals if there are none.
fn write_number(number: f64) -> String {
    const LIMIT: f64 = 9_223_372_036_854_775_808.0; // of an i64: a color is larger than an i32
    if number.fract() == 0.0 && (-LIMIT..LIMIT).contains(&number) {
        format!("{}", number as i64)
    } else {
        fixed(number)
    }
}

/// Like `%f` of C.
pub(crate) fn fixed(number: f64) -> String {
    match number.is_nan() {
        true if number.is_sign_negative() => "-nan".into(),
        true => "nan".into(),
        false => format!("{number:.6}"),
    }
}

/// `std::to_string` of a float in C++: six decimals as `%f`, with nan and inf as C writes them.
pub(crate) fn fixed_float(value: f32) -> Vec<u8> {
    fixed(f64::from(value)).into_bytes()
}

/// Why an expression has no value, for the log.
pub type Error = Vec<u8>;

/// What an expression finds around it.
pub trait Host {
    /// Without variables, a name is an error: even `true`.
    fn has_variables(&self) -> bool;
    fn variable(&self, name: &[u8]) -> Option<Value>;
    /// The arguments are written as in an expression: a text is in quotes, and so must be the one in the
    /// result. `None` if there is no such function.
    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>>;
}

/// `as_color`: the expression may give a color, so `#FF0000` or `red` have a value.
pub fn evaluate(text: &[u8], as_color: bool, host: &dyn Host) -> Result<Value, Error> {
    let text = choose(call(until_zero(text), host)?, host);
    match &text[..] {
        b"" => Ok(Value::default()),
        b"0" | b"!1" => Ok(0.0.into()),
        b"1" | b"!0" => Ok(1.0.into()),
        b"\"\"" => Ok(b""[..].into()),
        _ => compute::compute(until_zero(&text), as_color, host),
    }
}

fn replaced(text: &[u8], what: &[u8], with: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(text.len());
    replace(text, what, until_zero(with), |piece| out.extend(piece));
    out
}

fn quoted(text: &[u8]) -> Vec<u8> {
    match text {
        [b'"', .., b'"'] => text.to_vec(),
        _ => [b"\"", text, b"\""].concat(),
    }
}

/// Replaces the calls of functions by what they give.
fn call(text: &[u8], host: &dyn Host) -> Result<Vec<u8>, Error> {
    let mut result = text.to_vec();
    for call in calls::find_calls(text) {
        let mut arguments = Vec::with_capacity(call.arguments.len());
        for argument in call.arguments {
            arguments.push(match evaluate(argument, false, host)? {
                Value {
                    number: Some(number),
                    text: None,
                } => write_number(number).into_bytes().into(),
                Value {
                    number: None,
                    text: Some(text),
                } => quoted(&text).into(),
                _ => argument.into(),
            });
        }
        let Some(value) = host.call(&call.name, &arguments) else {
            return Err([b"Unknown method name", &call.name[..], b"()"].concat());
        };
        result = replaced(&result, call.whole, &value);
    }
    Ok(result)
}

/// Replaces the conditions `a ? b : c` by `b` or `c`.
fn choose(mut text: Vec<u8>, host: &dyn Host) -> Vec<u8> {
    // with a `:` too many, a part can come back for ever, or longer each time
    let longest = 4 * text.len() + 1000;
    for _ in 0..1000 {
        if !text.contains(&b'?') {
            break;
        }
        let condition = condition::parse(&text);
        let mut chosen = &condition;
        while let Some(parts) = &chosen.parts {
            let is_true = match chosen.test {
                b"1" => true,
                b"0" => false,
                test => evaluate(test, false, host).is_ok_and(|value| {
                    value.text.is_none() && value.number.is_some_and(|number| number != 0.0)
                }),
            };
            chosen = if is_true { &parts.0 } else { &parts.1 };
        }

        let result = replaced(&text, condition.whole, chosen.test);
        if result == text || result.len() > longest {
            break; // the `?` is in a text, or the condition is not right
        }
        text = result;
    }
    text
}

/// Follows a text byte after byte to know what is in quotes, simple or double.
#[derive(Default)]
struct Quotes {
    double: bool,
    single: bool,
}

impl Quotes {
    fn inside(&self) -> bool {
        self.double || self.single
    }

    /// True if the byte opens or closes the quotes.
    fn toggle(&mut self, byte: u8) -> bool {
        match byte {
            b'"' if !self.single => self.double = !self.double,
            b'\'' if !self.double => self.single = !self.single,
            _ => return false,
        }
        true
    }

    /// True if the byte is neither a quote nor in quotes.
    fn is_code(&mut self, byte: u8) -> bool {
        !self.toggle(byte) && !self.inside()
    }
}

fn is_space(byte: u8) -> bool {
    matches!(byte, b' ' | b'\t'..=b'\r')
}

/// Names have no digits.
fn is_name(byte: u8) -> bool {
    byte.is_ascii_alphabetic() || byte == b'_'
}

fn contains(text: &[u8], what: &[u8]) -> bool {
    find(text, what, 0).is_some()
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Game;

    impl Host for Game {
        fn has_variables(&self) -> bool {
            true
        }

        fn variable(&self, name: &[u8]) -> Option<Value> {
            match name {
                b"game:gametime" => Some(10.0.into()),
                b"game.duration" => Some(5.0.into()),
                b"name" => Some(b"Zelda"[..].into()),
                b"none" => Some(Value::default()),
                _ => None,
            }
        }

        fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
            match (name, arguments) {
                (b"upper", [text]) => Some(text.to_ascii_uppercase()),
                (b"lower", [text]) => Some(text.to_ascii_lowercase()),
                (b"tostring", [value]) => Some(quoted(value)),
                (b"tointeger", [value]) => Some(value.trim_ascii().replace_quotes()),
                (b"empty", [text]) => Some(vec![b'0' + u8::from(&text[..] == b"\"\"")]),
                (b"count", all) => Some(all.len().to_string().into_bytes()),
                _ => None,
            }
        }
    }

    trait ReplaceQuotes {
        fn replace_quotes(&self) -> Vec<u8>;
    }

    impl ReplaceQuotes for [u8] {
        fn replace_quotes(&self) -> Vec<u8> {
            self.iter().copied().filter(|byte| *byte != b'"').collect()
        }
    }

    fn result(text: &str) -> String {
        match evaluate(text.as_bytes(), false, &Game) {
            Ok(Value { text: Some(t), .. }) => format!("'{}'", String::from_utf8_lossy(&t)),
            Ok(Value {
                number: Some(n), ..
            }) => write_number(n),
            Ok(_) => "nothing".into(),
            Err(error) => format!("error: {}", String::from_utf8_lossy(&error)),
        }
    }

    #[test]
    fn numbers_as_texts() {
        let texts = [4294967295.0, -1.0, 1e13, 2.5, -0.0].map(write_number);
        assert_eq!(
            texts,
            ["4294967295", "-1", "10000000000000", "2.500000", "0"]
        );
        assert_eq!(write_number(1e19), "10000000000000000000.000000");
        assert_eq!(write_number(f64::INFINITY), "inf");
    }

    #[test]
    fn arithmetic() {
        for (text, expected) in [
            ("1 + 2 * 3", "7"),
            ("(1 + 2) * 3", "9"),
            ("2 ^ 3 / 4", "2"),
            ("7 / 2", "3.500000"),
            ("1 / 0", "0"),
            ("-3 + 5", "2"),
            ("!0 + 1", "2"),
            ("1 << 4 | 3", "19"),
            ("1 < 2 && 2 >= 2", "1"),
            ("1 and 0 or 1", "1"),
            ("0x10 + 1e2", "116"),
            ("3000000000 + \"\"", "3000000000"),
            ("\"a\" + 3000000000", "'a3000000000'"),
            ("\"5\" * 2", "10"),
            ("\"a\" + 1", "'a1'"),
            ("1 + \"a\"", "1"),
            ("\"10\" == 10", "1"),
            ("'it''s'", "error: Invalid evaluation."),
            ("", "nothing"),
            ("\"\"", "''"),
        ] {
            let expected = if text.starts_with("3000000000") {
                "3000000000"
            } else {
                expected
            };
            assert_eq!(result(text), expected, "{text}");
        }
    }

    #[test]
    fn variables_and_calls() {
        for (text, expected) in [
            ("{game:gametime} * 2", "20"),
            ("${game:gametime} > 5", "1"),
            ("name + \"!\"", "'Zelda!'"),
            ("true && false", "0"),
            ("name.upper()", "'ZELDA'"),
            ("tostring(game.duration).upper().lower().tointeger()", "5"),
            ("upper(lower(name + \"X\"))", "'ZELDAX'"),
            ("count()", "0"),
            ("count(1, \"a,b\", 3)", "3"),
            ("unknown", "error: Unable to find the variable 'unknown'."),
            ("what(1)", "error: Unknown method namewhat()"),
            ("none", "error: Invalid token '0'."),
        ] {
            assert_eq!(result(text), expected, "{text}");
        }
    }

    #[test]
    fn conditions() {
        for (text, expected) in [
            ("1 ? 2 : 3", "2"),
            ("{game:gametime} == 0 ? \"never\" : name", "'Zelda'"),
            ("(5 + (6 < 10 ? 3 + 2 == 5 ? 1 : 0 : 10)).tostring()", "'6'"),
            (
                "({game:gametime} > 5 ? 1 : 2) + ({game:gametime} > 50 ? 10 : 20)",
                "21",
            ),
            ("!empty(\"Alien\") ? upper(\"test\") : \"\"", "'TEST'"),
            ("oops ? 1 : 2", "2"),
            ("\"Who?\"", "'Who?'"),
        ] {
            assert_eq!(result(text), expected, "{text}");
        }
    }

    #[test]
    fn conditions_that_never_end() {
        let text = br#"{a} ? {b} ? "" : " != {c} / {d} ? red : {e}.f : {g} || ({h} ? {i} : ")"#;
        for text in [&text[..], b"0 ? 1 : 0 ? 1 : 2 : 0 ? 3 : 4 : 5"] {
            let _ = evaluate(text, false, &Game); // it ends
        }
    }

    #[test]
    fn colors() {
        let color = |text: &str| evaluate(text.as_bytes(), true, &Game).map(|v| v.to_number());
        assert_eq!(
            color("1 ? red : blue"),
            Ok(f64::from(0xff00_00ff_u32 as i32))
        );
        assert_eq!(color("12345678"), Ok(f64::from(0x1234_5678)));
        assert!(color("#12").is_err());
    }
}
