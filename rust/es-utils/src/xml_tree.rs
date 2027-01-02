//! An XML document that can be changed, then written as pugixml does.

use crate::xml::{self, to_utf8, Document, Error};
use std::borrow::Cow;
use std::path::Path;

/// The document itself, that contains the first element. As a result, it is no node: it is nobody's child.
pub const ROOT: u32 = 0;

/// A part of `Tree::text`.
#[derive(Clone, Copy, Default)]
struct Span {
    start: u32,
    length: u32,
}

#[derive(Clone, Copy, Default, PartialEq, Eq)]
enum Kind {
    #[default]
    Element,
    Text,
    Cdata,
    Comment,
}

#[derive(Default)]
struct Item {
    kind: Kind,
    /// The name of an element, or the text.
    value: Span,
    attributes: Vec<(Span, Span)>,
    parent: u32,
    first_child: u32,
    last_child: u32,
    previous: u32,
    next: u32,
}

/// The nodes are numbers. One that is removed must not be used any more.
pub struct Tree {
    /// All the names and values: what was read, then what was added.
    text: Vec<u8>,
    items: Vec<Item>,
}

impl Default for Tree {
    fn default() -> Self {
        Tree {
            text: Vec::new(),
            items: vec![Item::default()],
        }
    }
}

impl Tree {
    /// Reads a file, in UTF-8 or not.
    pub fn read(path: &Path, keeps_comments: bool) -> (Self, Option<Error>) {
        let Ok(data) = std::fs::read(path) else {
            return (Tree::default(), Some(Error::Read));
        };
        let text = match to_utf8(&data) {
            Cow::Owned(text) => text,
            Cow::Borrowed(_) => data,
        };
        Self::parse(text, keeps_comments)
    }

    /// Reads a document in UTF-8. If it is damaged, the tree has what comes before the error.
    pub fn parse(text: Vec<u8>, keeps_comments: bool) -> (Self, Option<Error>) {
        if u32::try_from(text.len()).is_err() {
            return (Tree::default(), Some(Error::Read));
        }
        let (document, error) = Document::parse_start(&text, keeps_comments);
        let mut added = Vec::new();
        let items = {
            let range = text.as_ptr_range();
            let mut span = |part: &[u8]| {
                // what is not in the text was changed when it was read, as `&amp;`
                let start = if range.contains(&part.as_ptr()) {
                    part.as_ptr() as usize - range.start as usize
                } else {
                    added.extend_from_slice(part);
                    text.len() + added.len() - part.len()
                };
                Span {
                    start: start as u32,
                    length: part.len() as u32,
                }
            };
            let mut items: Vec<Item> = Vec::with_capacity(document.nodes().len());
            for node in document.nodes() {
                let kind = match (node.is_element(), node.is_cdata()) {
                    (true, _) => Kind::Element,
                    (_, true) => Kind::Cdata,
                    _ if node.is_comment() => Kind::Comment,
                    _ => Kind::Text,
                };
                let value = if kind == Kind::Element {
                    node.name()
                } else {
                    node.text()
                };
                let item = Item {
                    kind,
                    value: span(value),
                    attributes: node
                        .attributes()
                        .map(|(name, value)| (span(name), span(value)))
                        .collect(),
                    ..Item::default()
                };
                let index = items.len() as u32;
                items.push(item);
                if index != ROOT {
                    link_last(&mut items, node.parent_index(), index);
                }
            }
            items
        };
        let mut text = text;
        text.append(&mut added);
        (Tree { text, items }, error)
    }

    fn get(&self, span: Span) -> &[u8] {
        &self.text[span.start as usize..][..span.length as usize]
    }

    fn add_text(&mut self, text: &[u8]) -> Span {
        let text = crate::text::until_zero(text);
        let start = u32::try_from(self.text.len()).expect("XML document over 4 GiB");
        self.text.extend_from_slice(text);
        Span {
            start,
            length: text.len() as u32,
        }
    }

    fn item(&self, node: u32) -> &Item {
        &self.items[node as usize]
    }

    /// The first element from `node`, in its brothers, or `ROOT`.
    fn element_from(&self, mut node: u32) -> u32 {
        while node != ROOT && self.item(node).kind != Kind::Element {
            node = self.item(node).next;
        }
        node
    }

    /// The first element in another, or `ROOT`.
    pub fn first_child(&self, parent: u32) -> u32 {
        self.element_from(self.item(parent).first_child)
    }

    /// The next element, or `ROOT`.
    pub fn next(&self, node: u32) -> u32 {
        self.element_from(self.item(node).next)
    }

    /// The element that contains it, or ROOT
    pub fn parent(&self, node: u32) -> u32 {
        self.item(node).parent
    }

    /// Whether what comes first in it is an element, and not a text
    pub fn starts_with_element(&self, node: u32) -> bool {
        let first = self.item(node).first_child;
        first != ROOT && self.item(first).kind == Kind::Element
    }

    /// The first element with this name in another, or `ROOT`.
    pub fn child(&self, parent: u32, name: &[u8]) -> u32 {
        let mut node = self.first_child(parent);
        while node != ROOT && self.name(node) != name {
            node = self.next(node);
        }
        node
    }

    pub fn name(&self, node: u32) -> &[u8] {
        self.get(self.item(node).value)
    }

    fn text_node(&self, node: u32) -> u32 {
        let mut child = self.item(node).first_child;
        while child != ROOT && !matches!(self.item(child).kind, Kind::Text | Kind::Cdata) {
            child = self.item(child).next;
        }
        child
    }

    /// The first text in an element.
    pub fn text(&self, node: u32) -> &[u8] {
        match self.text_node(node) {
            ROOT => b"",
            text => self.name(text),
        }
    }

    pub fn set_text(&mut self, node: u32, text: &[u8]) {
        let value = self.add_text(text);
        match self.text_node(node) {
            ROOT => {
                self.items.push(Item {
                    kind: Kind::Text,
                    value,
                    ..Item::default()
                });
                let index = (self.items.len() - 1) as u32;
                link_last(&mut self.items, node, index);
            }
            text => self.items[text as usize].value = value,
        }
    }

    pub fn attributes(&self, node: u32) -> impl ExactSizeIterator<Item = (&[u8], &[u8])> {
        let attributes = self.item(node).attributes.iter();
        attributes.map(|(name, value)| (self.get(*name), self.get(*value)))
    }

    pub fn attribute(&self, node: u32, name: &[u8]) -> Option<&[u8]> {
        self.attributes(node)
            .find(|(other, _)| *other == name)
            .map(|(_, value)| value)
    }

    pub fn add_attribute(&mut self, node: u32, name: &[u8], value: &[u8]) {
        let attribute = (self.add_text(name), self.add_text(value));
        self.items[node as usize].attributes.push(attribute);
    }

    /// Changes the first attribute with this name, or adds it.
    pub fn set_attribute(&mut self, node: u32, name: &[u8], value: &[u8]) {
        let index = self.attributes(node).position(|(other, _)| other == name);
        match index {
            Some(index) => {
                let value = self.add_text(value);
                self.items[node as usize].attributes[index].1 = value;
            }
            None => self.add_attribute(node, name, value),
        }
    }

    fn new_node(&mut self, kind: Kind, value: &[u8]) -> u32 {
        let value = self.add_text(value);
        self.items.push(Item {
            kind,
            value,
            ..Item::default()
        });
        (self.items.len() - 1) as u32
    }

    /// Adds an element at the end of another.
    pub fn append(&mut self, parent: u32, name: &[u8]) -> u32 {
        let node = self.new_node(Kind::Element, name);
        link_last(&mut self.items, parent, node);
        node
    }

    /// Adds an element at the start of another.
    pub fn prepend(&mut self, parent: u32, name: &[u8]) -> u32 {
        let node = self.new_node(Kind::Element, name);
        self.link_first(parent, node);
        node
    }

    /// Adds a comment at the start of an element.
    pub fn prepend_comment(&mut self, parent: u32, text: &[u8]) {
        let node = self.new_node(Kind::Comment, text);
        self.link_first(parent, node);
    }

    fn link_first(&mut self, parent: u32, node: u32) {
        let next = self.item(parent).first_child;
        if next == ROOT {
            return link_last(&mut self.items, parent, node);
        }
        let item = &mut self.items[node as usize];
        (item.parent, item.next) = (parent, next);
        self.items[next as usize].previous = node;
        self.items[parent as usize].first_child = node;
    }

    /// Adds a copy of an element of another document, with all it contains, at the end of `parent`.
    pub fn append_copy(&mut self, parent: u32, other: &Tree, node: u32) -> u32 {
        let copy = self.add_copy(parent, other, node);
        let (mut from, mut to) = (node, copy);
        loop {
            // down, or else to the next one, or else up until there is a next one
            let mut next = other.item(from).first_child;
            let mut parent = to;
            while next == ROOT {
                if from == node {
                    return copy;
                }
                next = other.item(from).next;
                parent = self.item(to).parent;
                if next == ROOT {
                    (from, to) = (other.item(from).parent, parent);
                }
            }
            to = self.add_copy(parent, other, next);
            from = next;
        }
    }

    /// Copies a node alone.
    fn add_copy(&mut self, parent: u32, other: &Tree, node: u32) -> u32 {
        let item = other.item(node);
        let value = self.add_text(other.get(item.value));
        let attributes = other
            .attributes(node)
            .map(|(name, value)| (self.add_text(name), self.add_text(value)))
            .collect();
        self.items.push(Item {
            kind: item.kind,
            value,
            attributes,
            ..Item::default()
        });
        let index = (self.items.len() - 1) as u32;
        link_last(&mut self.items, parent, index);
        index
    }

    pub fn remove(&mut self, node: u32) {
        let Item {
            parent,
            previous,
            next,
            ..
        } = *self.item(node);
        if node == ROOT {
            return;
        }
        match previous {
            ROOT => self.items[parent as usize].first_child = next,
            _ => self.items[previous as usize].next = next,
        }
        match next {
            ROOT => self.items[parent as usize].last_child = previous,
            _ => self.items[next as usize].previous = previous,
        }
    }

    /// `indentation` is what each level adds at the start of a line.
    pub fn to_xml(&self, indentation: &[u8]) -> Vec<u8> {
        let mut out = Vec::with_capacity(self.text.len() + self.text.len() / 4 + 64);
        out.extend(b"<?xml version=\"1.0\"?>\n");
        let new_line = |out: &mut Vec<u8>, depth: usize| {
            out.push(b'\n');
            (0..depth).for_each(|_| out.extend(indentation));
        };

        let mut depth = 0;
        let mut after_element = false; // there is no new line around a text
        let mut node = self.item(ROOT).first_child;
        while node != ROOT {
            let item = self.item(node);
            let value = self.get(item.value);
            if item.kind == Kind::Element {
                if after_element {
                    new_line(&mut out, depth);
                }
                after_element = true;
                out.push(b'<');
                out.extend(value);
                for (name, value) in self.attributes(node) {
                    out.extend([b" ", name, b"=\""].concat());
                    xml::escape(value, &mut out);
                    out.push(b'"');
                }
                if !self.is_empty(item) {
                    out.push(b'>');
                    node = item.first_child;
                    depth += 1;
                    continue;
                }
                out.extend(b" />");
            } else if item.kind == Kind::Comment {
                if after_element {
                    new_line(&mut out, depth);
                }
                after_element = true;
                write_comment(value, &mut out);
            } else {
                after_element = false;
                if item.kind == Kind::Text {
                    xml::escape_text(value, &mut out);
                } else {
                    write_cdata(value, &mut out);
                }
            }
            while node != ROOT && self.item(node).next == ROOT {
                node = self.item(node).parent;
                if node != ROOT {
                    depth -= 1;
                    if after_element {
                        new_line(&mut out, depth);
                    }
                    after_element = true;
                    out.extend([b"</", self.name(node), b">"].concat());
                }
            }
            node = self.item(node).next;
        }
        if after_element {
            out.push(b'\n');
        }
        out
    }

    fn is_empty(&self, item: &Item) -> bool {
        let child = self.item(item.first_child);
        item.first_child == ROOT
            || child.next == ROOT && child.kind == Kind::Text && child.value.length == 0
    }
}

/// Puts a node that is alone at the end of `parent`.
fn link_last(items: &mut [Item], parent: u32, node: u32) {
    let previous = std::mem::replace(&mut items[parent as usize].last_child, node);
    match previous {
        ROOT => items[parent as usize].first_child = node,
        _ => items[previous as usize].next = node,
    }
    let item = &mut items[node as usize];
    (item.parent, item.previous) = (parent, previous);
}

/// `]]>` ends a section, so it is cut in two.
fn write_cdata(text: &[u8], out: &mut Vec<u8>) {
    let mut rest = text;
    loop {
        let end = rest.windows(3).position(|part| part == b"]]>");
        let (part, after) = rest.split_at(end.map_or(rest.len(), |end| end + 2));
        out.extend([b"<![CDATA[", part, b"]]>"].concat());
        rest = after;
        if rest.is_empty() {
            return;
        }
    }
}

/// `--` cannot be in a comment, nor `-` at its end: a space is added.
fn write_comment(text: &[u8], out: &mut Vec<u8>) {
    out.extend(b"<!--");
    for (index, byte) in text.iter().enumerate() {
        out.push(*byte);
        if *byte == b'-' && matches!(text.get(index + 1), None | Some(b'-')) {
            out.push(b' ');
        }
    }
    out.extend(b"-->");
}

/// The first element with this name
pub(crate) fn child(tree: &Tree, node: u32, name: &str) -> Option<u32> {
    let child = tree.child(node, name.as_bytes());
    (child != ROOT).then_some(child)
}

/// The elements in this one
pub(crate) fn elements(tree: &Tree, node: u32) -> impl Iterator<Item = u32> + '_ {
    let known = |node: u32| (node != ROOT).then_some(node);
    std::iter::successors(known(tree.first_child(node)), move |last| {
        known(tree.next(*last))
    })
}

/// The ones with this name
pub(crate) fn children(tree: &Tree, node: Option<u32>, name: &'static str) -> Vec<u32> {
    let node = node.into_iter();
    node.flat_map(|node| elements(tree, node))
        .filter(|child| tree.name(*child) == name.as_bytes())
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn changes() {
        let (mut tree, error) = Tree::parse(
            b"<!-- x --><list a='1'><game><path>a &amp; b</path></game> <game/>t<b><![CDATA[<]]></b></list>".to_vec(),
            false,
        );
        assert_eq!(error, None);
        let list = tree.child(ROOT, b"list");
        let game = tree.first_child(list);
        let path = tree.child(game, b"path");
        assert_eq!(tree.text(path), b"a & b");
        assert_eq!(tree.attribute(list, b"a"), Some(&b"1"[..]));
        assert_eq!(tree.attribute(list, b"b"), None);
        tree.set_text(path, b"c>d\n");
        tree.add_attribute(game, b"id", b"\"4\"");
        let first = tree.prepend(game, b"first");
        tree.set_text(first, b"");
        let second = tree.next(game);
        assert_eq!(tree.name(tree.next(second)), b"b");
        tree.remove(second);
        let last = tree.append(list, b"last");
        tree.prepend(last, b"only");
        assert_eq!(
            String::from_utf8(tree.to_xml(b"\t")).unwrap(),
            "<?xml version=\"1.0\"?>\n<list a=\"1\">\n\t<game id=\"&quot;4&quot;\">\n\t\t<first />\n\t\t<path>c&gt;d\n</path>\n\t</game>t<b><![CDATA[<]]></b>\n\t<last>\n\t\t<only />\n\t</last>\n</list>\n"
        );
        tree.remove(list);
        assert_eq!(tree.to_xml(b"\t"), b"<?xml version=\"1.0\"?>\n");
    }

    #[test]
    fn comments() {
        let text = "<!--a\r\nb--><a><!-- c -->d<b x='1' x='2'/></a>";
        let (mut tree, error) = Tree::parse(text.into(), true);
        assert_eq!(error, None);
        let a = tree.first_child(ROOT);
        assert_eq!(tree.text(a), b"d");
        let b = tree.first_child(a);
        tree.set_attribute(b, b"x", b"3");
        tree.set_attribute(b, b"y", b"4");
        tree.prepend_comment(b, b"--e-");
        assert_eq!(
            String::from_utf8(tree.to_xml(b"  ")).unwrap(),
            "<?xml version=\"1.0\"?>\n<!--a\nb-->\n<a>\n  <!-- c -->d<b x=\"3\" x=\"2\" y=\"4\">\n    <!--- -e- -->\n  </b>\n</a>\n"
        );
    }

    #[test]
    fn copies() {
        let text = "<a x=\"1\">\n\t<b>\n\t\t<c>t&amp;</c>\n\t\t<d />\n\t</b>\n\t<e>\n\t\t<f y=\"2\"><![CDATA[g]]></f>\n\t</e>\n\t<h />\n</a>\n";
        let (other, _) = Tree::parse(text.into(), false);
        let mut tree = Tree::default();
        let copy = tree.append_copy(ROOT, &other, other.first_child(ROOT));
        assert_eq!(tree.to_xml(b"\t"), other.to_xml(b"\t"));
        assert!(tree.to_xml(b"\t").ends_with(text.as_bytes()));
        // one that has brothers: they are not copied
        let last = other.child(other.first_child(ROOT), b"e");
        tree.append_copy(copy, &other, last);
        tree.append_copy(copy, &other, other.next(last));
        assert_eq!(tree.name(tree.next(tree.child(copy, b"h"))), b"e");
        let count = std::iter::successors(Some(tree.first_child(copy)), |node| {
            Some(tree.next(*node)).filter(|next| *next != ROOT)
        });
        assert_eq!(count.count(), 5);
    }

    #[test]
    fn damaged() {
        let (tree, error) = Tree::parse(
            b"<list><game><path>a</path></game><game><pa".to_vec(),
            false,
        );
        assert_eq!(error, Some(Error::StartTag));
        let list = tree.child(ROOT, b"list");
        let game = tree.first_child(list);
        assert_eq!(tree.text(tree.first_child(game)), b"a");
        assert_eq!(tree.first_child(tree.next(game)), ROOT);
    }
}
