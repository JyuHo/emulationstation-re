//! Reads and changes JSON texts. A document is a list of values that know their children, so that C++ can name a value
//! with a number.

use crate::json_write::Writer;

#[derive(Clone, Debug, PartialEq)]
pub enum Value {
    Null,
    Bool(bool),
    Integer(i64),
    /// Only for what is too large for `Integer`
    Large(u64),
    Float(f64),
    Text(Vec<u8>),
    Array(Vec<usize>),
    Object(Vec<usize>),
}

struct Node {
    /// The key of a value of an object, else empty
    name: Vec<u8>,
    value: Value,
}

pub struct Json {
    /// The first one contains all the others
    nodes: Vec<Node>,
}

/// More levels than any real file has: a made-up one must not use all the memory of a thread.
const MAX_DEPTH: usize = 500;

type Read<T> = Result<T, &'static str>;

struct Parser<'a> {
    text: &'a [u8],
    nodes: Vec<Node>,
}

impl Parser<'_> {
    fn skip_blanks(&mut self) {
        while let [b' ' | b'\n' | b'\r' | b'\t', rest @ ..] = self.text {
            self.text = rest;
        }
    }

    fn take(&mut self, mark: &[u8]) -> bool {
        let rest = self.text.strip_prefix(mark);
        self.text = rest.unwrap_or(self.text);
        rest.is_some()
    }

    /// Reads a value, and gives its place in the list
    fn value(&mut self, name: Vec<u8>, depth: usize) -> Read<usize> {
        let index = self.nodes.len();
        let value = Value::Null;
        self.nodes.push(Node { name, value });
        self.nodes[index].value = match self.text.first() {
            Some(b'{') => Value::Object(self.list(b"}", depth)?),
            Some(b'[') => Value::Array(self.list(b"]", depth)?),
            Some(b'"') => Value::Text(self.string()?),
            Some(b'-' | b'0'..=b'9') => self.number()?,
            _ if self.take(b"true") => Value::Bool(true),
            _ if self.take(b"false") => Value::Bool(false),
            _ if self.take(b"null") => Value::Null,
            _ => return Err("Invalid value."),
        };
        Ok(index)
    }

    /// The values of an array, or of an object, until its end
    fn list(&mut self, end: &[u8], depth: usize) -> Read<Vec<usize>> {
        if depth == MAX_DEPTH {
            return Err("Too many levels.");
        }
        self.text = &self.text[1..];
        self.skip_blanks();
        let mut children = Vec::new();
        if self.take(end) {
            return Ok(children);
        }
        loop {
            let name = if end == b"}" { self.key()? } else { Vec::new() };
            children.push(self.value(name, depth + 1)?);
            self.skip_blanks();
            if self.take(end) {
                return Ok(children);
            }
            if !self.take(b",") {
                return Err(if end == b"}" {
                    "Missing a comma or } after an object member."
                } else {
                    "Missing a comma or ] after an array element."
                });
            }
            self.skip_blanks();
        }
    }

    fn key(&mut self) -> Read<Vec<u8>> {
        if self.text.first() != Some(&b'"') {
            return Err("Missing a name for object member.");
        }
        let name = self.string()?;
        self.skip_blanks();
        if !self.take(b":") {
            return Err("Missing a colon after a name of object member.");
        }
        self.skip_blanks();
        Ok(name)
    }

    fn string(&mut self) -> Read<Vec<u8>> {
        const NO_END: &str = "Missing a closing quotation mark in string.";
        self.text = &self.text[1..];
        let mut out = Vec::new();
        loop {
            let is_plain = |byte: &u8| *byte >= 0x20 && *byte != b'"' && *byte != b'\\';
            let count = self.text.iter().take_while(|byte| is_plain(byte)).count();
            let (plain, rest) = self.text.split_at(count);
            out.extend(plain);
            let (&mark, rest) = rest.split_first().ok_or(NO_END)?;
            self.text = rest;
            match mark {
                b'"' => return Ok(out),
                b'\\' => self.escape(&mut out)?,
                _ => return Err("Invalid encoding in string."),
            }
        }
    }

    /// What follows a `\`
    fn escape(&mut self, out: &mut Vec<u8>) -> Read<()> {
        let (&mark, rest) = self.text.split_first().unwrap_or((&0, &[]));
        self.text = rest;
        out.push(match mark {
            b'"' | b'\\' | b'/' => mark,
            b'b' => 0x08,
            b'f' => 0x0C,
            b'n' => b'\n',
            b'r' => b'\r',
            b't' => b'\t',
            b'u' => {
                // two of them can make one letter. Half of one is replaced: the rest of the text is still useful
                let mut codes = vec![self.hexadecimal()?];
                while self.take(b"\\u") {
                    codes.push(self.hexadecimal()?);
                }
                out.extend(String::from_utf16_lossy(&codes).as_bytes());
                return Ok(());
            }
            _ => return Err("Invalid escape character in string."),
        });
        Ok(())
    }

    /// The four digits of a `\u`
    fn hexadecimal(&mut self) -> Read<u16> {
        const WRONG: &str = "Incorrect hex digit after \\u escape in string.";
        let (digits, rest) = self.text.split_at_checked(4).ok_or(WRONG)?;
        self.text = rest;
        digits.iter().try_fold(0, |code, &digit| {
            let digit = char::from(digit).to_digit(16).ok_or(WRONG)?;
            Ok(code * 16 + u16::try_from(digit).unwrap_or(0))
        })
    }

    fn digits(&mut self) -> usize {
        let count = self
            .text
            .iter()
            .take_while(|byte| byte.is_ascii_digit())
            .count();
        self.text = &self.text[count..];
        count
    }

    fn number(&mut self) -> Read<Value> {
        let start = self.text;
        self.take(b"-");
        // a number that starts with 0 has no other digit before its point
        if !self.take(b"0") && self.digits() == 0 {
            return Err("Invalid value.");
        }
        let mut is_integer = true;
        if self.take(b".") {
            is_integer = false;
            if self.digits() == 0 {
                return Err("Miss fraction part in number.");
            }
        }
        if self.take(b"e") || self.take(b"E") {
            is_integer = false;
            let _ = self.take(b"+") || self.take(b"-");
            if self.digits() == 0 {
                return Err("Miss exponent in number.");
            }
        }

        let number = &start[..start.len() - self.text.len()];
        let number = std::str::from_utf8(number).unwrap_or_default();
        if let (true, Ok(value)) = (is_integer, number.parse()) {
            return Ok(Value::Integer(value));
        }
        if let (true, Ok(value)) = (is_integer, number.parse()) {
            return Ok(Value::Large(value));
        }
        let value = number.parse().unwrap_or(f64::INFINITY);
        if value.is_infinite() {
            return Err("Number too big to be stored in double.");
        }
        Ok(Value::Float(value))
    }
}

impl Json {
    /// An empty object
    pub fn new() -> Self {
        let value = Value::Object(Vec::new());
        let name = Vec::new();
        Json {
            nodes: vec![Node { name, value }],
        }
    }

    /// The error is a sentence for the log.
    pub fn parse(text: &[u8]) -> Result<Self, &'static str> {
        let text = text.strip_prefix(b"\xEF\xBB\xBF").unwrap_or(text);
        let nodes = Vec::new();
        let mut parser = Parser { text, nodes };
        parser.skip_blanks();
        if parser.text.is_empty() {
            return Err("The document is empty.");
        }
        parser.value(Vec::new(), 0)?;
        parser.skip_blanks();
        if !parser.text.is_empty() {
            return Err("The document root must not be followed by other values.");
        }
        Ok(Json {
            nodes: parser.nodes,
        })
    }

    pub fn value(&self, node: usize) -> &Value {
        &self.nodes[node].value
    }

    pub fn name(&self, node: usize) -> &[u8] {
        &self.nodes[node].name
    }

    /// What an array or an object contains
    pub fn children(&self, node: usize) -> &[usize] {
        match self.value(node) {
            Value::Array(children) | Value::Object(children) => children,
            _ => &[],
        }
    }

    /// The first value of an object with this key
    pub fn find(&self, node: usize, name: &[u8]) -> Option<usize> {
        let is_object = matches!(self.value(node), Value::Object(_));
        let mut children = self.children(node).iter().copied();
        children.find(|&child| is_object && self.name(child) == name)
    }

    pub fn set(&mut self, node: usize, value: Value) {
        self.nodes[node].value = value;
    }

    /// The value of an object with this key, added with `null` when it is missing. What is not an object becomes one.
    pub fn get_or_add(&mut self, node: usize, name: &[u8]) -> usize {
        if let Some(found) = self.find(node, name) {
            return found;
        }
        if !matches!(self.value(node), Value::Object(_)) {
            self.set(node, Value::Object(Vec::new()));
        }
        self.add(node, name)
    }

    /// Adds `null` to an array. What is not an array becomes one.
    pub fn push(&mut self, node: usize) -> usize {
        if !matches!(self.value(node), Value::Array(_)) {
            self.set(node, Value::Array(Vec::new()));
        }
        self.add(node, b"")
    }

    fn add(&mut self, node: usize, name: &[u8]) -> usize {
        let index = self.nodes.len();
        self.nodes.push(Node {
            name: name.to_vec(),
            value: Value::Null,
        });
        if let Value::Array(children) | Value::Object(children) = &mut self.nodes[node].value {
            children.push(index);
        }
        index
    }

    fn write(&self, node: usize, writer: &mut Writer) {
        match self.value(node) {
            Value::Null => writer.plain("null"),
            Value::Bool(value) => writer.plain(value),
            Value::Integer(value) => writer.plain(value),
            Value::Large(value) => writer.plain(value),
            Value::Float(value) => writer.float(*value),
            Value::Text(text) => writer.text(text),
            Value::Array(children) => {
                writer.open(b'[');
                children.iter().for_each(|&child| self.write(child, writer));
                writer.close(b']');
            }
            Value::Object(children) => {
                writer.open(b'{');
                for &child in children {
                    writer.key(self.name(child));
                    self.write(child, writer);
                }
                writer.close(b'}');
            }
        }
    }

    /// A value and what it contains, on one line or with this number of spaces for each level
    pub fn to_text(&self, node: usize, indent: Option<usize>) -> Vec<u8> {
        let mut writer = Writer::new(indent);
        self.write(node, &mut writer);
        writer.as_text().to_vec()
    }
}

impl Default for Json {
    fn default() -> Self {
        Self::new()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_and_writes() {
        let text = br#"{"a":[1,-2,1.5,18446744073709551615,true,null],"b":{"c":"\u00e9\uD83D\uDE00\/"},"a":0}"#;
        let json = Json::parse(text).unwrap();
        let a = json.find(0, b"a").unwrap();
        assert_eq!(json.children(a).len(), 6);
        assert_eq!(json.value(json.children(a)[3]), &Value::Large(u64::MAX));
        let c = json.find(json.find(0, b"b").unwrap(), b"c").unwrap();
        assert_eq!(json.value(c), &Value::Text("é😀/".into()));
        let expected = r#"{"a":[1,-2,1.5,18446744073709551615,true,null],"b":{"c":"é😀/"},"a":0}"#;
        assert_eq!(json.to_text(0, None), expected.as_bytes());
    }

    #[test]
    fn refuses_what_is_wrong() {
        let deep = "[".repeat(100_000);
        let wrong = [
            "",
            "{",
            "[1,]",
            "{\"a\"}",
            "{a:1}",
            "01",
            "1.",
            "1e",
            "-",
            "1e999",
            "tru",
            "[1] 2",
            "\"\\x\"",
            "\"a",
            "\"\\u12G4\"",
            "\"\n\"",
            &deep,
        ];
        for text in wrong {
            assert!(Json::parse(text.as_bytes()).is_err(), "{:.20}", text);
        }
    }

    #[test]
    fn keeps_a_text_with_half_a_letter() {
        let json = Json::parse(br#""a\uD800b\uDC00\u0041""#).unwrap();
        assert_eq!(json.value(0), &Value::Text("a\u{FFFD}b\u{FFFD}A".into()));
    }

    #[test]
    fn changes() {
        let mut json = Json::parse(b"{\"a\":1}").unwrap();
        let a = json.get_or_add(0, b"a");
        let b = json.get_or_add(a, b"b");
        let item = json.push(b);
        json.set(item, Value::Text(b"x".to_vec()));
        assert_eq!(json.to_text(0, None), br#"{"a":{"b":["x"]}}"#);
    }
}
