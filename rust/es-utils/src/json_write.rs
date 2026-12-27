//! Writes JSON texts, piece by piece.

use std::io::Write;

/// Adds the commas, the line ends and the spaces between what it is given.
#[derive(Default)]
pub struct Writer {
    out: Vec<u8>,
    /// How many values each open list has
    open: Vec<usize>,
    /// How many spaces a level adds. None for a text on one line.
    indent: Option<usize>,
    is_after_key: bool,
}

/// A text between quotes. Bytes out of ASCII are kept.
fn write_text(text: &[u8], out: &mut Vec<u8>) {
    out.push(b'"');
    for &byte in text {
        let short = match byte {
            b'"' | b'\\' => byte,
            0x08 => b'b',
            0x0C => b'f',
            b'\n' => b'n',
            b'\r' => b'r',
            b'\t' => b't',
            0..=0x1F => {
                out.extend(format!("\\u{byte:04X}").as_bytes());
                continue;
            }
            _ => {
                out.push(byte);
                continue;
            }
        };
        out.extend([b'\\', short]);
    }
    out.push(b'"');
}

/// A decimal number, that always has a point or an exponent
fn write_float(value: f64, out: &mut Vec<u8>) {
    let is_plain = value == 0.0 || (1e-6..1e21).contains(&value.abs());
    let mut text = if is_plain {
        value.to_string()
    } else {
        format!("{value:e}")
    };
    if is_plain && !text.contains('.') {
        text.push_str(".0");
    }
    out.extend(text.as_bytes());
}

impl Writer {
    pub fn new(indent: Option<usize>) -> Self {
        Writer {
            indent,
            ..Writer::default()
        }
    }

    fn new_line(&mut self) {
        if let Some(indent) = self.indent {
            self.out.push(b'\n');
            self.out
                .resize(self.out.len() + indent * self.open.len(), b' ');
        }
    }

    /// What separates a value, or a key, from the one before
    fn separate(&mut self) {
        if std::mem::take(&mut self.is_after_key) {
            return;
        }
        let Some(count) = self.open.last_mut() else {
            return;
        };
        *count += 1;
        if *count > 1 {
            self.out.push(b',');
        }
        self.new_line();
    }

    /// Opens an object with `{`, or an array with `[`
    pub fn open(&mut self, mark: u8) {
        self.separate();
        self.out.push(mark);
        self.open.push(0);
    }

    pub fn close(&mut self, mark: u8) {
        if self.open.pop().is_some_and(|count| count > 0) {
            self.new_line();
        }
        self.out.push(mark);
    }

    pub fn key(&mut self, name: &[u8]) {
        self.separate();
        write_text(name, &mut self.out);
        let mark: &[u8] = if self.indent.is_some() { b": " } else { b":" };
        self.out.extend(mark);
        self.is_after_key = true;
    }

    pub fn text(&mut self, text: &[u8]) {
        self.separate();
        write_text(text, &mut self.out);
    }

    /// `true`, `false`, `null` or a whole number
    pub fn plain(&mut self, value: impl std::fmt::Display) {
        self.separate();
        let _ = write!(self.out, "{value}"); // a Vec takes everything
    }

    pub fn float(&mut self, value: f64) {
        self.separate();
        write_float(value, &mut self.out);
    }

    pub fn as_text(&self) -> &[u8] {
        &self.out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn write(indent: Option<usize>) -> String {
        let mut writer = Writer::new(indent);
        writer.open(b'{');
        writer.key(b"a");
        writer.open(b'[');
        writer.plain(1);
        writer.float(2.0);
        writer.close(b']');
        writer.key(b"\"b\x01\n");
        writer.open(b'{');
        writer.close(b'}');
        writer.close(b'}');
        String::from_utf8(writer.as_text().to_vec()).unwrap()
    }

    #[test]
    fn two_forms() {
        assert_eq!(write(None), r#"{"a":[1,2.0],"\"b\u0001\n":{}}"#);
        let expected = "{\n  \"a\": [\n    1,\n    2.0\n  ],\n  \"\\\"b\\u0001\\n\": {}\n}";
        assert_eq!(write(Some(2)), expected);
    }

    #[test]
    fn floats() {
        let text = |value| {
            let mut out = Vec::new();
            write_float(value, &mut out);
            String::from_utf8(out).unwrap()
        };
        let values = [0.0, -0.0, 1.5, 1e20, 1e21, 1.25e-7, 0.001];
        let expected = [
            "0.0",
            "-0.0",
            "1.5",
            "100000000000000000000.0",
            "1e21",
            "1.25e-7",
            "0.001",
        ];
        assert_eq!(values.map(text), expected);
    }
}
