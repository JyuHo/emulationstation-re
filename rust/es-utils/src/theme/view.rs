//! The views: the list of the systems, the lists of games, the menus...

use super::element::Scope;
use super::node::Node;
use super::{names, words, Reader};
use crate::numbers::to_float;
use crate::text::{split, trim};
use std::sync::Arc;

impl Reader<'_> {
    /// The views that all the themes can have. The ones made from them change too.
    pub(super) fn named_views(&mut self, node: Node) {
        let Some(list) = node.get("name") else {
            return self.warn(&[b"View missing \"name\" attribute!"]);
        };
        for name in words(list) {
            if !names::is_view(name) {
                continue;
            }
            let index = self.theme.view(name);
            self.view(node, index);
            for index in 0..self.theme.views.len() {
                let view = &self.theme.views[index].1;
                if view.is_custom && view.base == name {
                    self.view(node, index);
                }
            }
        }
    }

    /// The views of the theme itself. A list of names changes the views that are there.
    pub(super) fn custom_view(&mut self, node: Node) {
        let Some(name) = node.get("name") else {
            return;
        };
        if !self.suits(node) {
            return;
        }
        let base = node.attribute("inherits");
        let display_name = node.get("displayName").map(|name| self.fill(name));

        if name.contains(&b',') && base.is_empty() {
            let mut names = Vec::new();
            split(name, b',', false, |name| names.push(trim(name).to_vec()));
            for name in names {
                let Some(index) = self.theme.view_index(&name) else {
                    continue;
                };
                if let Some(name) = &display_name {
                    self.theme.views[index].1.display_name.clone_from(name);
                }
                self.view(node, index);
            }
            return;
        }

        let index = self.theme.view(name);
        let view = &mut self.theme.views[index].1;
        view.is_custom = true;
        if let Some(name) = display_name {
            view.display_name = name;
        } else if view.display_name.is_empty() {
            view.display_name = name.to_vec();
        }
        if !base.is_empty() {
            self.inherit(index, base);
        }
        self.view(node, index);
    }

    /// Copies the elements of another view, and of the ones it is made from.
    fn inherit(&mut self, index: usize, base: &[u8]) {
        let Some(base_index) = self.theme.view_index(base) else {
            return;
        };
        let view = &mut self.theme.views[index].1;
        if view.bases.iter().any(|known| known == base) {
            return; // it would never end
        }
        view.base = base.to_vec();
        view.bases.push(base.to_vec());

        let base_of_base = self.theme.views[base_index].1.base.clone();
        if !base_of_base.is_empty() {
            self.inherit(index, &base_of_base);
        }
        let elements = self.theme.views[base_index].1.elements.clone();
        let view = &mut self.theme.views[index].1;
        for (name, element) in elements {
            if !view.order.contains(&name) {
                view.order.push(name.clone());
            }
            view.elements.insert(name, element);
        }
    }

    /// The name of an element can be a list, `logo, background`: each one gets the same properties.
    fn view(&mut self, node: Node, index: usize) {
        if !self.suits(node) {
            return;
        }
        let mut view = std::mem::take(&mut self.theme.views[index].1);
        if let Some(transition) = node.get("extraTransition") {
            view.transition = transition.to_vec();
        }
        if let Some(speed) = node.get("extraTransitionSpeed") {
            view.transition_speed = to_float(speed);
        }
        if let Some(direction) = node.get("extraTransitionDirection") {
            view.transition_direction = direction.to_vec();
        }

        for node in node.elements() {
            let Some(list) = node.get("name") else {
                let after = b"\" missing \"name\" attribute!";
                self.warn(&[b"Element of type \"", node.name(), after]);
                continue;
            };
            let Some(properties) = names::properties(node.name()) else {
                self.warn(&[b"Unknown element of type \"", node.name(), b"\"!"]);
                continue;
            };
            if !self.suits(node) {
                continue;
            }
            for name in words(list) {
                let element = view.elements.remove(name);
                let mut element = element.map(Arc::unwrap_or_clone).unwrap_or_default();
                let scope = Scope::new(&view, name);
                self.element(node, properties, &mut element, scope);
                view.elements.insert(name.to_vec(), element.into());
                if !view.order.iter().any(|known| known == name) {
                    view.order.push(name.to_vec());
                }
            }
        }
        self.theme.views[index].1 = view;
    }
}
