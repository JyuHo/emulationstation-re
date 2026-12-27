//! Reads XML as pugixml does with its default options: comments, declarations and blank texts are left out,
//! and an unknown `&name;` stays as it is.

use crate::encoding::{from_latin1, from_utf16, from_utf32, push_utf8};
use std::borrow::Cow;
use std::fmt;
use std::path::Path;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Error {
    Read,
    Tag,
    Instruction,
    Comment,
    Cdata,
    Doctype,
    StartTag,
    Attribute,
    EndTag,
    Mismatch,
    NoElement,
}

impl fmt::Display for Error {
    fn fmt(&self, out: &mut fmt::Formatter) -> fmt::Result {
        out.write_str(match self {
            Error::Read => "Error reading from file/stream",
            Error::Tag => "Could not determine tag type",
            Error::Instruction => "Error parsing document declaration/processing instruction",
            Error::Comment => "Error parsing comment",
            Error::Cdata => "Error parsing CDATA section",
            Error::Doctype => "Error parsing document type declaration",
            Error::StartTag => "Error parsing start element tag",
            Error::Attribute => "Error parsing element attribute",
            Error::EndTag => "Error parsing end element tag",
            Error::Mismatch => "Start-end tags mismatch",
            Error::NoElement => "No document element found",
        })
    }
}

type Result<T> = std::result::Result<T, Error>;

/// No node: the root is nobody's child.
const NONE: u32 = 0;

#[derive(Default)]
struct Data<'a> {
    /// Empty for the root, texts and comments.
    name: &'a [u8],
    text: Cow<'a, [u8]>,
    is_cdata: bool,
    is_comment: bool,
    /// The attributes of the element, in those of the document.
    attributes: std::ops::Range<u32>,
    parent: u32,
    first_child: u32,
    last_child: u32,
    next: u32,
}

/// A document whose nodes borrow what they can from the text.
pub struct Document<'a> {
    nodes: Vec<Data<'a>>,
    attributes: Vec<(&'a [u8], Cow<'a, [u8]>)>,
}

impl<'a> Document<'a> {
    /// The text is in UTF-8: see `to_utf8`. It ends at its first zero.
    pub fn parse(text: &'a [u8]) -> Result<Self> {
        let (document, error) = Self::parse_start(text, false);
        error.map_or(Ok(document), Err)
    }

    /// As `parse`, but also gives what comes before an error.
    pub fn parse_start(text: &'a [u8], keeps_comments: bool) -> (Self, Option<Error>) {
        let text = crate::text::until_zero(text);
        let mut parser = Parser {
            rest: text.strip_prefix(b"\xEF\xBB\xBF").unwrap_or(text),
            document: Document {
                nodes: Vec::with_capacity(text.len() / 64 + 1), // about what ES reads
                attributes: Vec::with_capacity(text.len() / 32),
            },
            parent: NONE,
            keeps_comments,
        };
        parser.document.nodes.push(Data::default());
        let error = parser.parse().err();
        let document = parser.document;
        let has_element = document.root().children().any(Node::is_element);
        let error = error.or((!has_element).then_some(Error::NoElement));
        (document, error)
    }

    /// The root, then all the nodes: an element is before what it contains.
    pub(crate) fn nodes(&self) -> impl ExactSizeIterator<Item = Node<'_>> {
        (0..self.nodes.len() as u32).map(|index| Node {
            document: self,
            index,
        })
    }

    /// What contains the first element.
    pub fn root(&self) -> Node<'_> {
        Node {
            document: self,
            index: NONE,
        }
    }
}

/// An element, or a text between elements.
#[derive(Clone, Copy)]
pub struct Node<'d> {
    document: &'d Document<'d>,
    index: u32,
}

impl<'d> Node<'d> {
    fn data(self) -> &'d Data<'d> {
        &self.document.nodes[self.index as usize]
    }

    fn at(self, index: u32) -> Option<Self> {
        let document = self.document;
        (index != NONE).then_some(Node { document, index })
    }

    pub fn is_element(self) -> bool {
        !self.data().name.is_empty()
    }

    pub(crate) fn is_cdata(self) -> bool {
        self.data().is_cdata
    }

    pub(crate) fn is_comment(self) -> bool {
        self.data().is_comment
    }

    pub(crate) fn parent_index(self) -> u32 {
        self.data().parent
    }

    pub fn name(self) -> &'d [u8] {
        self.data().name
    }

    pub fn children(self) -> impl Iterator<Item = Node<'d>> {
        std::iter::successors(self.at(self.data().first_child), |node| {
            node.at(node.data().next)
        })
    }

    /// The elements with this name.
    pub fn elements<'n: 'd>(self, name: &'n [u8]) -> impl Iterator<Item = Node<'d>> {
        self.children().filter(move |node| node.name() == name)
    }

    pub fn element(self, name: &[u8]) -> Option<Node<'d>> {
        self.children().find(|node| node.name() == name)
    }

    /// The first text in an element, or the text itself.
    pub fn text(self) -> &'d [u8] {
        let first = || self.children().find(|node| !node.is_element());
        if self.index != NONE && !self.is_element() {
            return &self.data().text;
        }
        first().map_or(b"", |node| &node.data().text)
    }

    pub fn attributes(self) -> impl Iterator<Item = (&'d [u8], &'d [u8])> {
        let range = &self.data().attributes;
        let attributes = &self.document.attributes[range.start as usize..range.end as usize];
        attributes.iter().map(|(name, value)| (*name, &**value))
    }

    pub fn attribute(self, name: &[u8]) -> Option<&'d [u8]> {
        self.attributes()
            .find(|(other, _)| *other == name)
            .map(|(_, value)| value)
    }
}

fn is_space(byte: u8) -> bool {
    matches!(byte, b' ' | b'\t' | b'\r' | b'\n')
}

fn starts_name(byte: u8) -> bool {
    byte.is_ascii_alphabetic() || matches!(byte, b'_' | b':') || byte >= 0x80
}

fn is_in_name(byte: u8) -> bool {
    starts_name(byte) || byte.is_ascii_digit() || matches!(byte, b'-' | b'.')
}

struct Parser<'a> {
    rest: &'a [u8],
    document: Document<'a>,
    /// The element that is open.
    parent: u32,
    keeps_comments: bool,
}

impl<'a> Parser<'a> {
    fn peek(&self) -> Option<u8> {
        self.rest.first().copied()
    }

    fn skip(&mut self, start: &[u8]) -> bool {
        let rest = self.rest.strip_prefix(start);
        self.rest = rest.unwrap_or(self.rest);
        rest.is_some()
    }

    fn take_while(&mut self, accept: impl Fn(u8) -> bool) -> &'a [u8] {
        let end = self.rest.iter().position(|byte| !accept(*byte));
        let (taken, rest) = self.rest.split_at(end.unwrap_or(self.rest.len()));
        self.rest = rest;
        taken
    }

    /// Takes what is before `end`, and skips `end`.
    fn take_until(&mut self, end: &[u8], error: Error) -> Result<&'a [u8]> {
        let mut windows = self.rest.windows(end.len());
        let index = windows.position(|part| part == end).ok_or(error)?;
        let taken = &self.rest[..index];
        self.rest = &self.rest[index + end.len()..];
        Ok(taken)
    }

    /// Adds a node to the open element.
    fn add(&mut self, node: Data<'a>) -> u32 {
        let nodes = &mut self.document.nodes;
        let index = nodes.len() as u32;
        let parent = self.parent;
        nodes.push(Data { parent, ..node });
        let previous = std::mem::replace(&mut nodes[parent as usize].last_child, index);
        if previous == NONE {
            nodes[parent as usize].first_child = index;
        } else {
            nodes[previous as usize].next = index;
        }
        index
    }

    fn add_text(&mut self, text: Cow<'a, [u8]>, is_cdata: bool) {
        self.add(Data {
            text,
            is_cdata,
            ..Data::default()
        });
    }

    fn parse(&mut self) -> Result<()> {
        while !self.rest.is_empty() {
            let text = self.take_while(|byte| byte != b'<');
            let is_blank = text.iter().all(|byte| is_space(*byte));
            if self.parent != NONE && !is_blank {
                self.add_text(unescape(text, false), false);
            }
            if self.skip(b"<") {
                self.tag()?;
            }
        }
        if self.parent != NONE {
            return Err(Error::Mismatch);
        }
        Ok(())
    }

    fn tag(&mut self) -> Result<()> {
        if self.peek().is_some_and(starts_name) {
            self.start_tag()
        } else if self.skip(b"/") {
            self.end_tag()
        } else if self.skip(b"?") {
            if !self.peek().is_some_and(starts_name) {
                return Err(Error::Instruction);
            }
            self.take_until(b"?>", Error::Instruction).map(|_| ())
        } else if self.skip(b"!--") {
            let text = self.take_until(b"-->", Error::Comment)?;
            if self.keeps_comments {
                self.add(Data {
                    text: with_line_ends(text),
                    is_comment: true,
                    ..Data::default()
                });
            }
            Ok(())
        } else if self.skip(b"![CDATA[") {
            let text = self.take_until(b"]]>", Error::Cdata)?;
            self.add_text(with_line_ends(text), true);
            Ok(())
        } else if self.skip(b"!DOCTYPE") {
            self.doctype()
        } else {
            Err(match self.rest {
                [b'!', b'-', ..] => Error::Comment,
                [b'!', b'[', ..] => Error::Cdata,
                _ => Error::Tag,
            })
        }
    }

    fn start_tag(&mut self) -> Result<()> {
        let name = self.take_while(is_in_name);
        let first = self.document.attributes.len() as u32;
        if self.peek().is_some_and(is_space) {
            self.attributes()?;
        }
        let is_empty = self.skip(b"/");
        if !self.skip(b">") {
            return Err(Error::StartTag);
        }
        let attributes = first..self.document.attributes.len() as u32;
        let index = self.add(Data {
            name,
            attributes,
            ..Data::default()
        });
        if !is_empty {
            self.parent = index;
        }
        Ok(())
    }

    fn attributes(&mut self) -> Result<()> {
        loop {
            self.take_while(is_space);
            if !self.peek().is_some_and(starts_name) {
                return Ok(());
            }
            let name = self.take_while(is_in_name);
            self.take_while(is_space);
            if !self.skip(b"=") {
                return Err(Error::Attribute);
            }
            self.take_while(is_space);
            let quote = self.peek().filter(|byte| matches!(byte, b'"' | b'\''));
            let quote = quote.ok_or(Error::Attribute)?;
            self.rest = &self.rest[1..];
            let value = self.take_while(|byte| byte != quote);
            if !self.skip(&[quote]) {
                return Err(Error::Attribute);
            }
            self.document.attributes.push((name, unescape(value, true)));
            if self.peek().is_some_and(starts_name) {
                return Err(Error::Attribute);
            }
        }
    }

    fn end_tag(&mut self) -> Result<()> {
        let name = self.take_while(is_in_name);
        let open = &self.document.nodes[self.parent as usize];
        if self.parent == NONE || open.name != name {
            return Err(Error::Mismatch);
        }
        self.parent = open.parent;
        self.take_while(is_space);
        if !self.skip(b">") {
            return Err(Error::EndTag);
        }
        Ok(())
    }

    /// Skips the rest of `<!DOCTYPE ... >`, that contains texts, comments and other groups.
    fn doctype(&mut self) -> Result<()> {
        if self.parent != NONE {
            return Err(Error::Doctype);
        }
        let mut depth = 0;
        loop {
            self.take_while(|byte| !matches!(byte, b'<' | b'"' | b'\'' | b'>'));
            if self.skip(b">") {
                if depth == 0 {
                    return Ok(());
                }
                depth -= 1;
            } else if self.skip(b"\"") {
                self.take_until(b"\"", Error::Doctype)?;
            } else if self.skip(b"'") {
                self.take_until(b"'", Error::Doctype)?;
            } else if self.skip(b"<?") {
                self.take_until(b"?>", Error::Doctype)?;
            } else if self.skip(b"<!--") {
                self.take_until(b"-->", Error::Doctype)?;
            } else if self.skip(b"<![") {
                self.ignored_section()?;
            } else if !self.rest.starts_with(b"<!-") && self.skip(b"<!") {
                depth += 1;
            } else {
                return Err(Error::Doctype);
            }
        }
    }

    /// Skips the rest of `<![ ... ]]>`, that contains others.
    fn ignored_section(&mut self) -> Result<()> {
        let mut depth = 1;
        while depth > 0 {
            if self.skip(b"<![") {
                depth += 1;
            } else if self.skip(b"]]>") {
                depth -= 1;
            } else {
                self.rest = self.rest.get(1..).ok_or(Error::Doctype)?;
            }
        }
        Ok(())
    }
}

/// `\r\n` and `\r` are `\n`.
fn with_line_ends(text: &[u8]) -> Cow<'_, [u8]> {
    if !text.contains(&b'\r') {
        return Cow::Borrowed(text);
    }
    let mut out = Vec::with_capacity(text.len());
    let mut rest = text;
    while let Some((byte, after)) = rest.split_first() {
        out.push(if *byte == b'\r' { b'\n' } else { *byte });
        let is_pair = rest.starts_with(b"\r\n");
        rest = if is_pair { &after[1..] } else { after };
    }
    Cow::Owned(out)
}

/// Replaces the escaped letters. In an attribute, the ends of lines and the tabs are spaces.
fn unescape(text: &[u8], is_attribute: bool) -> Cow<'_, [u8]> {
    let is_special = |byte: &u8| match byte {
        b'&' | b'\r' => true,
        b'\n' | b'\t' => is_attribute,
        _ => false,
    };
    if !text.iter().any(is_special) {
        return Cow::Borrowed(text);
    }
    let mut out = Vec::with_capacity(text.len());
    let mut rest = text;
    while let Some(index) = rest.iter().position(is_special) {
        out.extend_from_slice(&rest[..index]);
        rest = &rest[index..];
        let length = match rest[0] {
            b'&' => unescape_one(rest, &mut out),
            byte => {
                let line_end = if byte == b'\t' { b'\t' } else { b'\n' };
                out.push(if is_attribute { b' ' } else { line_end });
                1 + usize::from(rest.starts_with(b"\r\n"))
            }
        };
        rest = &rest[length..];
    }
    out.extend_from_slice(rest);
    // C++ sees a text until its first zero
    let end = out.iter().position(|byte| *byte == 0);
    out.truncate(end.unwrap_or(out.len()));
    Cow::Owned(out)
}

/// Adds the letter that `text` starts with, as `&amp;` or `&#38;`, and gives the length of what it read.
fn unescape_one(text: &[u8], out: &mut Vec<u8>) -> usize {
    const NAMES: [(&[u8], u8); 5] = [
        (b"&amp;", b'&'),
        (b"&apos;", b'\''),
        (b"&gt;", b'>'),
        (b"&lt;", b'<'),
        (b"&quot;", b'"'),
    ];
    for (name, letter) in NAMES {
        if text.starts_with(name) {
            out.push(letter);
            return name.len();
        }
    }
    if let Some((letter, length)) = number(text) {
        push_utf8(out, letter);
        return length;
    }
    out.push(b'&');
    1
}

/// The number in `&#38;` or `&#x26;`, and the length of all of it.
fn number(text: &[u8]) -> Option<(u32, usize)> {
    let (start, radix) = if text.starts_with(b"&#x") {
        (3, 16)
    } else {
        (2, 10)
    };
    if !text.starts_with(b"&#") {
        return None;
    }
    let length = text[start..].iter().position(|byte| *byte == b';')?;
    if length == 0 {
        return None;
    }
    let digits = &text[start..start + length];
    let value = digits.iter().try_fold(0u32, |value, byte| {
        let digit = char::from(*byte).to_digit(radix)?;
        Some(value.wrapping_mul(radix).wrapping_add(digit))
    })?;
    Some((value, start + length + 1))
}

/// Writes the value of an attribute, between `"`, as pugixml does.
pub fn escape(text: &[u8], out: &mut Vec<u8>) {
    for byte in text {
        match byte {
            b'&' => out.extend(b"&amp;"),
            b'<' => out.extend(b"&lt;"),
            b'"' => out.extend(b"&quot;"),
            0..32 => out.extend(format!("&#{byte:02};").bytes()),
            _ => out.push(*byte),
        }
    }
}

/// Writes a text between elements, as pugixml does.
pub fn escape_text(text: &[u8], out: &mut Vec<u8>) {
    for byte in text {
        match byte {
            b'&' => out.extend(b"&amp;"),
            b'<' => out.extend(b"&lt;"),
            b'>' => out.extend(b"&gt;"),
            b'\t' | b'\r' | b'\n' => out.push(*byte),
            0..32 => out.extend(format!("&#{byte:02};").bytes()),
            _ => out.push(*byte),
        }
    }
}

/// The content of a file in UTF-8. It can be in UTF-16, in UTF-32, or in Latin-1 if it says so.
pub fn to_utf8(data: &[u8]) -> Cow<'_, [u8]> {
    match data {
        [0, 0, 0xFE, 0xFF, ..] | [0, 0, 0, b'<', ..] => {
            Cow::Owned(from_utf32(data, u32::from_be_bytes))
        }
        [0xFF, 0xFE, 0, 0, ..] | [b'<', 0, 0, 0, ..] => {
            Cow::Owned(from_utf32(data, u32::from_le_bytes))
        }
        [0xFE, 0xFF, _, _, ..] | [0, b'<', _, _, ..] => {
            Cow::Owned(from_utf16(data, u16::from_be_bytes))
        }
        [0xFF, 0xFE, _, _, ..] | [b'<', 0, _, _, ..] => {
            Cow::Owned(from_utf16(data, u16::from_le_bytes))
        }
        _ if is_latin1(data) => Cow::Owned(from_latin1(data)),
        _ => Cow::Borrowed(data),
    }
}

/// Reads a file, and gives its element `name` to `read`.
pub fn read_file(
    path: &Path,
    name: &str,
    read: impl FnOnce(Node),
) -> std::result::Result<(), String> {
    let data = std::fs::read(path).map_err(|_| Error::Read.to_string())?;
    let text = to_utf8(&data);
    let document = Document::parse(&text).map_err(|error| error.to_string())?;
    let root = document.root().element(name.as_bytes());
    read(root.ok_or_else(|| format!("<{name}> root is missing !"))?);
    Ok(())
}

/// Whether the declaration, `<?xml version="1.0" encoding="latin1"?>`, says so.
fn is_latin1(data: &[u8]) -> bool {
    let find = || {
        let declaration = data.strip_prefix(b"<?xml")?;
        let (_, declaration) = declaration
            .split_first()
            .filter(|(byte, _)| is_space(**byte))?;
        let end = declaration.iter().position(|byte| *byte == b'?')?;
        let declaration = &declaration[..end];
        let start = declaration.windows(2).position(|part| part == b"en")?;
        let value = declaration[start..]
            .strip_prefix(b"encoding")?
            .trim_ascii_start();
        let value = value.strip_prefix(b"=")?.trim_ascii_start();
        let (quote, value) = value.split_first()?;
        let end = value.iter().position(|byte| byte == quote)?;
        matches!(quote, b'"' | b'\'').then_some(&value[..end])
    };
    find().is_some_and(|name| {
        name.eq_ignore_ascii_case(b"iso-8859-1") || name.eq_ignore_ascii_case(b"latin1")
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tree() {
        let text = b"\xEF\xBB\xBF<?xml version='1.0'?><!-- x --><!DOCTYPE a [<!ENTITY b \">\">]>\r\n<a x='1' y = \"&lt;&#233;&no;\r\n2\">\n <b/>one\r\ntwo<b z='3'>in</b ><![CDATA[<c>]]></a>";
        let document = Document::parse(text).unwrap();
        let a = document.root().element(b"a").unwrap();
        assert_eq!(a.attribute(b"x"), Some(&b"1"[..]));
        assert_eq!(a.attribute(b"y"), Some("<é&no; 2".as_bytes()));
        assert_eq!(a.attribute(b"z"), None);
        assert_eq!(a.text(), b"one\ntwo");
        assert_eq!(a.children().count(), 4);
        assert_eq!(a.children().last().unwrap().text(), b"<c>");
        let texts: Vec<_> = a.elements(b"b").map(Node::text).collect();
        assert_eq!(texts, [&b""[..], b"in"]);
    }

    #[test]
    fn errors() {
        for (text, error) in [
            ("", Error::NoElement),
            ("text", Error::NoElement),
            ("<!-- a -->", Error::NoElement),
            ("<a/><", Error::Tag),
            ("<a>", Error::Mismatch),
            ("<a></b>", Error::Mismatch),
            ("</a>", Error::Mismatch),
            ("<a></a", Error::EndTag),
            ("<a", Error::StartTag),
            ("<a / >", Error::StartTag),
            ("<a b>", Error::Attribute),
            ("<a b='1'c='2'/>", Error::Attribute),
            ("<a b='1/>", Error::Attribute),
            ("<!-- a", Error::Comment),
            ("<![CDATA[a", Error::Cdata),
            ("<?1?>", Error::Instruction),
            ("<a><!DOCTYPE a></a>", Error::Doctype),
            ("<!DOCTYPE a <b>", Error::Doctype),
        ] {
            assert_eq!(
                Document::parse(text.as_bytes()).err(),
                Some(error),
                "{text}"
            );
        }
    }

    #[test]
    fn encodings() {
        let text = "\u{FEFF}<é>😀</é>";
        let units: Vec<u16> = text.encode_utf16().collect();
        let little: Vec<u8> = units.iter().flat_map(|unit| unit.to_le_bytes()).collect();
        let big: Vec<u8> = units.iter().flat_map(|unit| unit.to_be_bytes()).collect();
        let long: Vec<u8> = text
            .chars()
            .flat_map(|c| u32::from(c).to_le_bytes())
            .collect();
        for data in [little, big, long] {
            assert_eq!(*to_utf8(&data), *text.as_bytes());
        }
        let latin = b"<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><a>\xE9</a>";
        assert!(to_utf8(latin).ends_with("<a>é</a>".as_bytes()));
        assert_eq!(*to_utf8(b"<a>\xE9</a>"), *b"<a>\xE9</a>");
    }
}
