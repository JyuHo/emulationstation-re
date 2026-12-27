//! The elements of a view, and their properties.

use super::names::{self, Properties};
use super::node::Node;
use super::value::{self, Kind, Value};
use super::{is_binding, Element, Level, Reader, View};
use crate::text::{replace, starts_with};
use crate::{case, path};

/// The attributes that are not properties.
const RESERVED: &[&[u8]] = &[
    b"extra",
    b"name",
    b"ifSubset",
    b"lang",
    b"region",
    b"verticalScreen",
    b"tinyScreen",
    b"ifHelpPrompts",
    b"ifCheevos",
    b"if",
];

/// Where an element can take the properties of another one.
#[derive(Clone, Copy)]
pub struct Scope<'a> {
    /// Without the element that is read...
    view: &'a View,
    name: &'a [u8],
    /// ... which is here for the elements it contains.
    current: Option<&'a Element>,
}

impl<'a> Scope<'a> {
    pub fn new(view: &'a View, name: &'a [u8]) -> Self {
        Scope {
            view,
            name,
            current: None,
        }
    }

    fn find(self, name: &[u8]) -> Option<&'a Element> {
        match name == self.name {
            true => self.current,
            false => self.view.elements.get(name).map(|element| &**element),
        }
    }
}

/// What to do with something found in an element.
enum Found {
    Property(Kind),
    /// An older name of a property.
    Renamed(&'static [u8], Kind),
    Storyboard,
    /// What each item of a list looks like.
    Model,
    Shader,
    Child(Properties),
}

impl Reader<'_> {
    pub(super) fn element(
        &mut self,
        node: Node,
        properties: Properties,
        element: &mut Element,
        scope: Scope,
    ) {
        if element.kind.is_empty() || node.name() != b"control" {
            element.kind = node.name().to_vec();
        }
        self.set_extra(node, element);
        if let Some(name) = node.get("importProperties") {
            if let Some(other) = scope.find(&case::lower(name)) {
                import(other, properties, element);
            }
        }

        for (name, value) in node.attributes() {
            if !RESERVED.contains(&name) {
                let kind = names::kind(properties, name);
                if let Some(kind) = kind.or_else(|| names::inherited(node.name(), name)) {
                    self.set(node, element, name, value, kind);
                }
            }
        }

        for child in node.elements() {
            if !self.suits(child) {
                continue;
            }
            let name = child.name();
            match find(node, child, element, properties) {
                Some(Found::Property(kind)) => self.set(node, element, name, child.text(), kind),
                Some(Found::Renamed(name, kind)) => {
                    self.set(node, element, name, child.text(), kind);
                }
                Some(Found::Storyboard) => self.set_storyboard(child, properties, element),
                Some(Found::Model) => {
                    let properties = names::properties(b"control").unwrap_or_default();
                    self.add_child(child, name, 99, properties, element, scope);
                }
                Some(Found::Shader) => self.add_shader(node, child, element, scope),
                Some(Found::Child(properties)) => {
                    let (before, middle) =
                        (b"Processing child element \"", b"\" found in element ");
                    let parts = [before, name, middle, node.name()];
                    self.host.log(Level::Debug, &parts.concat());
                    let name = child.get("name").unwrap_or(name);
                    self.add_child(child, name, 1, properties, element, scope);
                }
                None => self.warn(&[b"Unknown property : ", node.name(), b".", name]),
            }
        }
        element.properties.shrink();
    }

    fn set_extra(&self, node: Node, element: &mut Element) {
        if let Some(extra) = node.get("extra") {
            match &case::lower(extra)[..] {
                b"true" => element.extra = 1,
                b"static" => element.extra = 2,
                _ => {}
            }
            if element.extra != 0 && self.theme.is_for_one_game {
                element.extra = 3;
            }
        } else if element.extra == 0 && names::is_extra(&element.kind) {
            element.extra = 1;
        }
    }

    fn add_child(
        &mut self,
        node: Node,
        name: &[u8],
        extra: i32,
        properties: Properties,
        element: &mut Element,
        scope: Scope,
    ) {
        let mut child = Element {
            extra,
            ..Element::default()
        };
        let current = Some(scope.current.unwrap_or(element));
        let scope = Scope { current, ..scope };
        self.element(node, properties, &mut child, scope);
        element.children.push((name.to_vec(), child));
    }

    /// The text of a shader is its file. Without it, it has properties.
    fn add_shader(&mut self, parent: Node, node: Node, element: &mut Element, scope: Scope) {
        let file = node.text();
        if file.is_empty() {
            let properties = names::properties(b"shader").unwrap_or_default();
            return self.add_child(node, node.name(), 1, properties, element, scope);
        }
        let mut shader = Element {
            kind: node.name().to_vec(),
            extra: 1,
            ..Element::default()
        };
        self.set(parent, &mut shader, b"path", file, Kind::Path);
        element.children.push((node.name().to_vec(), shader));
    }

    /// An empty storyboard removes the one that is there.
    fn set_storyboard(&self, node: Node, properties: Properties, element: &mut Element) {
        if node.elements().next().is_none() && node.text().is_empty() {
            element.storyboards.remove(node.attribute("event"));
            return;
        }
        let storyboard = self.storyboard(node, properties);
        if storyboard.animations.is_empty() {
            element.storyboards.remove(&storyboard.event);
            self.warn(&[b"Storyboard \"storyboard\" has no <animation> items !"]);
        } else {
            let event = storyboard.event.clone();
            element.storyboards.insert(event, storyboard);
        }
    }

    fn set(&self, node: Node, element: &mut Element, name: &[u8], value: &[u8], kind: Kind) {
        let mut text = self.fill(value);
        if text.contains(&b'$') {
            text = self.fill_system(&self.theme.system, &text);
        }
        let properties = &mut element.properties;
        match kind {
            Kind::Path => self.set_path(node, element, name, value, &text),
            Kind::Rect | Kind::Pair => {
                properties.insert(name, value::read(kind, &text, self.host));
            }
            _ if is_binding(&text) => {
                properties.insert(&binding(name), text[..].into());
                if kind == Kind::Bool {
                    properties.insert(name, Value::Bool(true));
                }
            }
            _ => {
                properties.remove(&binding(name));
                properties.insert(name, value::read(kind, &text, self.host));
            }
        }
    }

    fn set_path(&self, node: Node, element: &mut Element, name: &[u8], value: &[u8], text: &[u8]) {
        if text.is_empty() {
            return;
        }
        let mut file = self.resolve(text);
        if starts_with(&file, b"{random") {
            match random_problem(node, element, &file) {
                Some(b"") => self.warn(&[b"unknow random element ", &file]),
                Some(problem) => self.warn(&[problem]),
                None => element.properties.insert(name, file[..].into()),
            }
            return;
        }

        if file.starts_with(b"/") {
            let old = b"/recalbox/share_init/system/.emulationstation/themes";
            let mut path = Vec::with_capacity(file.len());
            let themes = self.host.device().themes;
            replace(&file, old, themes, |piece| path.extend(piece));
            file = path;
        }

        let properties = &mut element.properties;
        if file == b"none" {
            properties.remove(name);
            return;
        }
        if is_binding(&file) {
            properties.insert(&binding(name), file[..].into());
            properties.insert(name, file[..].into());
            return;
        }
        properties.remove(&binding(name));
        if let Some(file) = self.existing(&file, text) {
            properties.insert(name, file[..].into());
            return;
        }
        let before = b"Warning : could not find file \"";
        let parts = [before, value, b"\" (which resolved to \"", &file, b"\") "];
        self.host.log(Level::Debug, &parts.concat());
    }

    /// The path can also be from the first file of the theme.
    fn existing(&self, file: &[u8], text: &[u8]) -> Option<Vec<u8>> {
        if self.host.has_file(file) {
            return Some(file.to_vec());
        }
        let [first, _, ..] = &self.theme.paths[..] else {
            return None;
        };
        if !matches!(text[0], b'.' | b'~') {
            return None;
        }
        let other = self.host.resolve(text, path::parent(first));
        (other != file && self.host.has_file(&other)).then_some(other)
    }
}

fn binding(name: &[u8]) -> Vec<u8> {
    [name, b"_binding"].concat()
}

/// Only the properties that the element can have.
fn import(other: &Element, properties: Properties, element: &mut Element) {
    for (name, value) in other.properties.iter() {
        if names::kind(properties, name).is_some() {
            element.properties.insert(name, value.clone());
        }
    }
    let storyboards = other.storyboards.iter();
    let storyboards = storyboards.map(|(event, storyboard)| (event.clone(), storyboard.clone()));
    element.storyboards.extend(storyboards);
}

/// What an element contains: one of its properties, or something else.
fn find(node: Node, child: Node, element: &Element, properties: Properties) -> Option<Found> {
    let (parent, name) = (node.name(), child.name());
    let kind = names::kind(properties, name).or_else(|| {
        // a control changes an element of another kind
        let is_other = parent == b"control" && element.kind != b"control";
        let properties = is_other.then(|| names::properties(&element.kind))??;
        names::kind(properties, name)
    });
    // a text can contain another one
    let is_child =
        element.kind == b"text" && name == b"text" && child.tree.starts_with_element(child.id);
    if let Some(kind) = kind.filter(|_| !is_child) {
        return Some(Found::Property(kind));
    }

    let is_menu_shader =
        || parent == b"menuBackground" && matches!(name, b"menuShader" | b"fadeShader");
    Some(match (&element.kind[..], name) {
        (_, b"storyboard") => Found::Storyboard,
        (b"menuIcons", _) => Found::Property(Kind::Path), // a theme can add some
        (_, b"animate") if parent == b"imagegrid" => {
            Found::Renamed(b"animateSelection", Kind::Bool)
        }
        // they go to the shader, whatever they are
        (b"shader" | b"screenshader" | b"menuShader" | b"fadeShader", b"path") => {
            Found::Property(Kind::Path)
        }
        (b"shader" | b"screenshader" | b"menuShader" | b"fadeShader", _) => {
            Found::Property(Kind::Text)
        }
        (_, b"itemTemplate") if names::has_items(parent) => Found::Model,
        (_, b"groupTemplate") if parent == b"imagegrid" => Found::Model,
        (_, b"shader") => Found::Shader,
        _ if is_menu_shader() => Found::Shader,
        _ => match names::inherited(parent, name) {
            Some(kind) => Found::Property(kind),
            None => Found::Child(names::properties(name)?),
        },
    })
}

/// Why an element cannot show the pictures of random games. An empty text is for an unknown kind of picture.
fn random_problem(node: Node, element: &Element, path: &[u8]) -> Option<&'static [u8]> {
    let view = node.parent();
    match &element.kind[..] {
        _ if element.extra == 0 => Some(b"random is only supported in extras"),
        b"image" | b"video" if view.name() != b"view" || view.attribute("name") != b"system" => {
            Some(b"random is only supported in systemview")
        }
        b"video" if path != b"{random}" => Some(b"video element only supports {random} element"),
        b"image" | b"video" => match path {
            b"{random}"
            | b"{random:thumbnail}"
            | b"{random:marquee}"
            | b"{random:image}"
            | b"{random:fanart}"
            | b"{random:titleshot}" => None,
            _ => Some(b""),
        },
        _ => Some(b"random is only supported in video or image elements"),
    }
}
