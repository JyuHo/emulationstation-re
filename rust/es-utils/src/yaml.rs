//! YAML files as RPCS3 writes them: nested `Key: value` maps, indented by two spaces. Keys keep their order. A value
//! that ES does not change (a sequence, a text of several lines) is kept as written. Comments are dropped.

use crate::text::trim_line;

enum Value {
    /// As written after `key: `, with the lines below when it is a sequence or a long text
    Scalar(Vec<u8>, Vec<Vec<u8>>),
    Map(Vec<Node>),
}

struct Node {
    key: Vec<u8>,
    value: Value,
}

#[derive(Default)]
pub struct Yaml {
    root: Vec<Node>,
}

struct Line<'a> {
    indent: usize,
    text: &'a [u8],
}

fn find<'a>(nodes: &'a [Node], key: &[u8]) -> Option<&'a Node> {
    nodes.iter().find(|node| node.key == key)
}

/// The place of a key, added at the end with an empty value when it is missing
fn get_or_add<'a>(nodes: &'a mut Vec<Node>, key: &[u8]) -> &'a mut Value {
    let found = nodes.iter().position(|node| node.key == key);
    let index = found.unwrap_or_else(|| {
        nodes.push(Node {
            key: key.to_vec(),
            value: Value::Scalar(Vec::new(), Vec::new()),
        });
        nodes.len() - 1
    });
    &mut nodes[index].value
}

/// What contains the keys of a map. Another value becomes an empty map.
fn as_map(value: &mut Value) -> &mut Vec<Node> {
    if !matches!(value, Value::Map(_)) {
        *value = Value::Map(Vec::new());
    }
    match value {
        Value::Map(nodes) => nodes,
        Value::Scalar(..) => unreachable!("just replaced by a map"),
    }
}

/// The text of a value: without its quotes, and with its escapes replaced
fn unquote(raw: &[u8]) -> Vec<u8> {
    let raw = trim_line(raw);
    let mut out = Vec::with_capacity(raw.len());
    match raw {
        [b'"', inside @ .., b'"'] => {
            let mut bytes = inside.iter();
            while let Some(&byte) = bytes.next() {
                // a \ that ends the text is kept
                let escaped = if byte == b'\\' { bytes.next() } else { None };
                out.push(match escaped {
                    Some(b'n') => b'\n',
                    Some(b't') => b'\t',
                    Some(&other) => other,
                    None => byte,
                });
            }
        }
        [b'\'', inside @ .., b'\''] => {
            let mut bytes = inside.iter().peekable();
            while let Some(&byte) = bytes.next() {
                out.push(byte);
                if byte == b'\'' {
                    bytes.next_if_eq(&&b'\'');
                }
            }
        }
        _ => out.extend(raw),
    }
    out
}

/// Where the closing quote of a text is
fn closing_quote(text: &[u8], quote: u8) -> Option<usize> {
    let mut i = 1;
    while i < text.len() {
        if quote == b'"' && text[i] == b'\\' {
            i += 1;
        } else if text[i] == quote {
            if quote != b'\'' || text.get(i + 1) != Some(&b'\'') {
                return Some(i);
            }
            i += 1;
        }
        i += 1;
    }
    None
}

/// Cuts `key: value`. A quoted key can have a colon; another one ends at the first colon before a space.
fn split_entry(text: &[u8]) -> Option<(Vec<u8>, &[u8])> {
    let end = match text.first() {
        Some(&quote @ (b'"' | b'\'')) => closing_quote(text, quote)? + 1,
        _ => (0..text.len())
            .find(|&i| text[i] == b':' && matches!(text.get(i + 1), None | Some(b' ')))?,
    };
    if end == 0 || text.get(end) != Some(&b':') {
        return None;
    }
    Some((unquote(&text[..end]), trim_line(&text[end + 1..])))
}

fn is_item(text: &[u8]) -> bool {
    text == b"-" || text.starts_with(b"- ")
}

/// The lines that count, without the blank ones, the comments and the marks of a document
fn significant_lines(text: &[u8]) -> Vec<Line<'_>> {
    let text = text.strip_prefix(b"\xEF\xBB\xBF").unwrap_or(text);
    let lines = text.split(|&byte| byte == b'\n').filter_map(|line| {
        let line = line.strip_suffix(b"\r").unwrap_or(line);
        let indent = line.iter().position(|&byte| byte != b' ')?;
        let text = &line[indent..];
        let is_ignored = text[0] == b'#' || text == b"---" || text == b"...";
        (!is_ignored).then(|| Line {
            indent,
            text: trim_line(text),
        })
    });
    lines.collect()
}

/// Reads the entries of a map, until a line that belongs to what contains it. A line that is not an entry is left out:
/// the rest of a file changed by hand must not be lost.
fn parse_map(lines: &mut &[Line], indent: usize) -> Vec<Node> {
    let mut nodes = Vec::new();
    while let Some((line, rest)) = lines
        .split_first()
        .filter(|(line, _)| line.indent >= indent)
    {
        *lines = rest;
        let entry = split_entry(line.text).filter(|_| line.indent == indent);
        let Some((key, scalar)) = entry else {
            continue;
        };

        let is_block = matches!(scalar.first(), None | Some(b'|' | b'>'));
        let value = match lines.first().filter(|_| is_block) {
            Some(next) if scalar.is_empty() && next.indent > indent && !is_item(next.text) => {
                Value::Map(parse_map(lines, next.indent))
            }
            Some(next) => {
                let is_sequence = is_item(next.text);
                let is_kept = |line: &Line| {
                    line.indent > indent
                        || (line.indent == indent && is_sequence && is_item(line.text))
                };
                let count = lines.iter().take_while(|line| is_kept(line)).count();
                let (kept, rest) = lines.split_at(count);
                *lines = rest;
                let kept = kept
                    .iter()
                    .map(|line| [&vec![b' '; line.indent - indent], line.text].concat());
                Value::Scalar(scalar.to_vec(), kept.collect())
            }
            None => Value::Scalar(scalar.to_vec(), Vec::new()),
        };
        // the last of two values wins, at the place of the first
        *get_or_add(&mut nodes, &key) = value;
    }
    nodes
}

/// A text as a value: with quotes when YAML would read it as something else, such as `Null` or `true`
pub fn quote(value: &[u8]) -> Vec<u8> {
    const WORDS: [&[u8]; 8] = [
        b"null", b"~", b"true", b"false", b"yes", b"no", b"on", b"off",
    ];
    let is_special = match (value.first(), value.last()) {
        (Some(first), Some(last)) => {
            b"!&*-?{}[],#|>@`\"'%: ".contains(first) || b" :".contains(last)
        }
        _ => true,
    };
    let is_cut = value.windows(2).any(|pair| pair == b": " || pair == b" #");
    let has_escape = value.iter().any(|byte| b"\n\t".contains(byte));
    let is_word = WORDS.iter().any(|word| value.eq_ignore_ascii_case(word));
    if !(is_special || is_cut || has_escape || is_word) {
        return value.to_vec();
    }

    let mut out = vec![b'"'];
    for &byte in value {
        match byte {
            b'\n' => out.extend(b"\\n"),
            b'\t' => out.extend(b"\\t"),
            b'"' | b'\\' => out.extend([b'\\', byte]),
            _ => out.push(byte),
        }
    }
    out.push(b'"');
    out
}

fn write(nodes: &[Node], indent: usize, out: &mut Vec<u8>) {
    let pad = vec![b' '; indent];
    for Node { key, value } in nodes {
        out.extend([&pad[..], &quote(key), b":"].concat());
        match value {
            Value::Map(children) if children.is_empty() => out.extend(b" {}\n"),
            Value::Map(children) => {
                out.push(b'\n');
                write(children, indent + 2, out);
            }
            Value::Scalar(scalar, kept) => {
                if !scalar.is_empty() {
                    out.push(b' ');
                    out.extend(scalar);
                }
                out.push(b'\n');
                for line in kept {
                    out.extend([&pad[..], line, b"\n"].concat());
                }
            }
        }
    }
}

impl Yaml {
    pub fn parse(text: &[u8]) -> Self {
        let lines = significant_lines(text);
        let indent = lines.first().map_or(0, |line| line.indent);
        Yaml {
            root: parse_map(&mut &lines[..], indent),
        }
    }

    /// The keys that a path leads to: the names of the maps one in the other. An empty path is the whole file.
    fn map(&self, path: &[&[u8]]) -> Option<&[Node]> {
        path.iter().try_fold(&self.root[..], |nodes, key| {
            match &find(nodes, key)?.value {
                Value::Map(children) => Some(&children[..]),
                Value::Scalar(..) => None,
            }
        })
    }

    /// The text at a path: none for a map, a missing key or a value kept as written
    pub fn get(&self, path: &[&[u8]]) -> Option<Vec<u8>> {
        let (key, parents) = path.split_last()?;
        match &find(self.map(parents)?, key)?.value {
            Value::Scalar(scalar, kept) if kept.is_empty() => Some(unquote(scalar)),
            _ => None,
        }
    }

    /// The keys of the map at a path
    pub fn keys(&self, path: &[&[u8]]) -> impl Iterator<Item = &[u8]> {
        let nodes = self.map(path).unwrap_or_default();
        nodes.iter().map(|node| &node.key[..])
    }

    /// The place of a path, with the maps on the way: a text that is there becomes a map
    fn place(&mut self, path: &[&[u8]]) -> Option<&mut Value> {
        let (key, parents) = path.split_last()?;
        let nodes = parents
            .iter()
            .fold(&mut self.root, |nodes, key| as_map(get_or_add(nodes, key)));
        Some(get_or_add(nodes, key))
    }

    /// Sets a value as written: a number, or a list such as `[]`
    pub fn set_raw(&mut self, path: &[&[u8]], raw: &[u8]) {
        if let Some(value) = self.place(path) {
            *value = Value::Scalar(raw.to_vec(), Vec::new());
        }
    }

    /// Makes an empty map, unless there is one
    pub fn add_map(&mut self, path: &[&[u8]]) {
        if let Some(value) = self.place(path) {
            as_map(value);
        }
    }

    pub fn remove(&mut self, path: &[&[u8]]) {
        let Some((key, parents)) = path.split_last() else {
            return;
        };
        let nodes = parents.iter().try_fold(&mut self.root, |nodes, key| {
            match &mut nodes.iter_mut().find(|node| node.key == *key)?.value {
                Value::Map(children) => Some(children),
                Value::Scalar(..) => None,
            }
        });
        if let Some(nodes) = nodes {
            nodes.retain(|node| node.key != *key);
        }
    }

    pub fn to_text(&self) -> Vec<u8> {
        let mut out = Vec::new();
        write(&self.root, 0, &mut out);
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keeps_what_it_does_not_change() {
        let text = b"Core:\n  PPU: LLVM\n  \"a: b\": 'it''s'\n  List:\n    - 1\n    - 2\nEmpty: {}\nVideo:\n  Vulkan:\n    Adapter: \"\"\n";
        let mut yaml = Yaml::parse(text);
        assert_eq!(yaml.get(&[b"Core", b"a: b"]), Some(b"it's".to_vec()));
        assert_eq!(yaml.get(&[b"Core", b"List"]), None);
        assert_eq!(yaml.keys(&[b"Core"]).count(), 3);
        assert_eq!(yaml.to_text(), text);
        yaml.set_raw(&[b"Core", b"PPU", b"x"], b"1");
        yaml.add_map(&[b"New"]);
        yaml.remove(&[b"Video", b"Vulkan", b"Adapter"]);
        yaml.remove(&[b"Core", b"List"]);
        let text = b"Core:\n  PPU:\n    x: 1\n  \"a: b\": 'it''s'\nEmpty: {}\nVideo:\n  Vulkan: {}\nNew: {}\n";
        assert_eq!(yaml.to_text(), text);
    }

    #[test]
    fn quotes_what_yaml_would_change() {
        for text in ["", "Null", "TRUE", "- a", "a: b", "a:", "a\nb"] {
            assert_eq!(quote(text.as_bytes())[0], b'"', "{text}");
            assert_eq!(unquote(&quote(text.as_bytes())), text.as_bytes());
        }
        assert_eq!(quote(b"Vulkan 1:2"), b"Vulkan 1:2");
    }
}
