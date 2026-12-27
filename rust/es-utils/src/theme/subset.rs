//! The subsets: parts of a theme among which the user chooses, such as its colors.

use super::node::Node;
use super::{Choice, Reader};
use crate::text::split_any;

/// What a `<subset>` gives to its includes. In the older themes, each include has it.
pub struct Subset<'a> {
    name: &'a [u8],
    display_name: Vec<u8>,
    applies_to: &'a [u8],
}

impl Reader<'_> {
    pub(super) fn subset(&mut self, node: Node) {
        if !self.suits(node) {
            return;
        }
        let subset = Subset {
            name: node.attribute("name"),
            display_name: self.fill(node.attribute("displayName")),
            applies_to: node.attribute("appliesTo"),
        };
        for include in node.children("include") {
            self.include(include, Some(&subset));
        }
    }

    /// The first include that suits this screen, language... is the default choice of a subset.
    pub(super) fn default_choices(&mut self, root: Node) {
        for node in root.children("subset") {
            let name = node.attribute("name");
            if name.is_empty() {
                continue;
            }
            if !self.suits(node) {
                let choices = &mut self.theme.default_choices;
                choices
                    .entry(name.to_vec())
                    .or_insert_with(|| b"undefined".to_vec());
                continue;
            }
            let choice = node
                .children("include")
                .find(|include| self.suits(*include) && !include.attribute("name").is_empty());
            if let Some(choice) = choice {
                let choice = choice.attribute("name").to_vec();
                self.theme.default_choices.insert(name.to_vec(), choice);
            }
        }
    }

    /// Adds the choice to the menus. True if the user made it, or if there is no choice.
    pub(super) fn is_chosen(&mut self, node: Node, subset: Option<&Subset>) -> bool {
        let Some(name) = subset.map(|subset| subset.name).or(node.get("subset")) else {
            return true;
        };
        let name = self.fill(name);
        let choice = self.fill(node.attribute("name"));
        if !name.is_empty() {
            self.add_choice(node, subset, &name, &choice);
        }

        let variable = [b"subset.", &name[..]].concat();
        let for_system = match &name[..] {
            b"menu" | b"systemview" => Vec::new(),
            _ => self.setting_of_system(&name),
        };
        let is_chosen = if for_system.is_empty() {
            let chosen = self.setting_of_theme(&name);
            let chosen = chosen.unwrap_or_else(|| self.host.setting(&variable));
            let is_first = || {
                let mut choices = self.theme.choices.iter();
                let first = choices.find(|choice| choice.subset == name);
                first.is_some_and(|first| first.name == node.attribute("name"))
            };
            choice == chosen || (chosen.is_empty() && is_first())
        } else {
            choice == for_system
        };
        if is_chosen {
            self.theme.set_text(&variable, &choice);
        }
        is_chosen
    }

    fn add_choice(&mut self, node: Node, subset: Option<&Subset>, name: &[u8], choice: &[u8]) {
        let mut choices = self.theme.choices.iter();
        if choices.any(|known| known.subset == name && known.name == choice) {
            return;
        }

        let or = |text: Vec<u8>, other: &[u8]| match text.is_empty() {
            true => other.to_vec(),
            false => text,
        };
        let given = |text: &[u8], attribute| match text {
            b"" => self.fill(node.attribute(attribute)),
            text => self.fill(text),
        };
        let variable = self.theme.variable(&[b"subset.", name].concat());
        let subset_display_name = given(
            subset.map_or(b"", |subset| &subset.display_name),
            "subSetDisplayName",
        );
        let mut applies_to = Vec::new();
        let views = given(subset.map_or(b"", |subset| subset.applies_to), "appliesTo");
        split_any(&views, b", ", true, |view| applies_to.push(view.to_vec()));

        let choice = Choice {
            subset: name.to_vec(),
            name: choice.to_vec(),
            display_name: or(self.fill(node.attribute("displayName")), choice),
            subset_display_name: or(subset_display_name, variable),
            applies_to,
        };
        self.theme.choices.push(choice);
    }

    /// The choice of the user for this system only.
    pub(super) fn setting_of_system(&self, subset: &[u8]) -> Vec<u8> {
        let name = [b"subset.", &self.theme.system[..], b".", subset].concat();
        self.host.setting(&name)
    }

    /// The choice of the user, for the subsets that all the themes can have.
    pub(super) fn setting_of_theme(&self, subset: &[u8]) -> Option<Vec<u8>> {
        let chosen = &self.theme.chosen;
        Some(match subset {
            b"colorset" => chosen.colors.clone(),
            b"iconset" => chosen.icons.clone(),
            b"menu" => chosen.menu.clone(),
            b"systemview" => chosen.system_view.clone(),
            b"gamelistview" => chosen.gamelist_view.clone(),
            _ => return None,
        })
    }
}
