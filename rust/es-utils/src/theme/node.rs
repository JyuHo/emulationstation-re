//! An element of a file of a theme.

use crate::xml_tree::{self, Tree};

#[derive(Clone, Copy)]
pub struct Node<'a> {
    pub tree: &'a Tree,
    pub id: u32,
}

impl<'a> Node<'a> {
    fn with(self, id: u32) -> Self {
        Node { id, ..self }
    }

    pub fn name(self) -> &'a [u8] {
        self.tree.name(self.id)
    }

    pub fn text(self) -> &'a [u8] {
        self.tree.text(self.id)
    }

    pub fn get(self, name: &str) -> Option<&'a [u8]> {
        self.tree.attribute(self.id, name.as_bytes())
    }

    /// Empty if there is no such attribute.
    pub fn attribute(self, name: &str) -> &'a [u8] {
        self.get(name).unwrap_or_default()
    }

    pub fn attributes(self) -> impl Iterator<Item = (&'a [u8], &'a [u8])> {
        self.tree.attributes(self.id)
    }

    pub fn parent(self) -> Self {
        self.with(self.tree.parent(self.id))
    }

    pub fn child(self, name: &str) -> Option<Self> {
        xml_tree::child(self.tree, self.id, name).map(|id| self.with(id))
    }

    pub fn elements(self) -> impl Iterator<Item = Self> {
        xml_tree::elements(self.tree, self.id).map(move |id| self.with(id))
    }

    pub fn children(self, name: &'static str) -> impl Iterator<Item = Self> {
        self.elements()
            .filter(move |node| node.name() == name.as_bytes())
    }
}
