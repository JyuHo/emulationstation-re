//! The parts of a theme that are only for some languages, regions, screens, choices...

use super::node::Node;
use super::{words, Choice, Level, Names, Reader};
use crate::case;
use crate::expression::evaluate;
use crate::text::{split, split_any, trim};

/// `true` or `false` in a theme must be what is true. Any other text suits everybody.
fn agrees(node: Node, attribute: &str, is_true: bool) -> bool {
    match node.attribute(attribute) {
        b"true" => is_true,
        b"false" => !is_true,
        _ => true,
    }
}

impl Reader<'_> {
    pub(super) fn suits(&mut self, node: Node) -> bool {
        let device = self.host.device();
        let has_cheevos = self.theme.variable(b"system.cheevos") == b"true";
        self.suits_region(node)
            && self.suits_language(node)
            && self.suits_condition(node)
            && agrees(node, "tinyScreen", device.is_small)
            && agrees(node, "verticalScreen", device.is_vertical)
            && agrees(node, "ifHelpPrompts", device.shows_help)
            && agrees(node, "ifCheevos", has_cheevos)
            && self.suits_architecture(node)
            && self.suits_choices(node.attribute("ifSubset"))
    }

    /// Every region of the theme becomes a choice in the menus.
    fn suits_region(&mut self, node: Node) -> bool {
        let regions = case::lower(node.attribute("region"));
        if matches!(&regions[..], b"" | b"default") {
            return true;
        }
        let mut choices = self.theme.choices.iter();
        if !choices.any(|choice| choice.subset == b"region" && choice.name == regions) {
            self.theme.choices.push(Choice {
                subset: b"region".to_vec(),
                name: regions.clone(),
                display_name: regions.clone(),
                subset_display_name: b"region".to_vec(),
                applies_to: Vec::new(),
            });
        }
        words(&regions).contains(&&self.theme.chosen.region[..])
    }

    /// `fr`, or `fr_ca` with its region.
    fn suits_language(&self, node: Node) -> bool {
        let languages = case::lower(node.attribute("lang"));
        let chosen = &self.theme.chosen;
        matches!(&languages[..], b"" | b"default")
            || words(&languages)
                .iter()
                .any(|language| chosen.language == *language || chosen.locale == *language)
    }

    fn suits_condition(&self, node: Node) -> bool {
        let condition = node.attribute("if");
        if condition.is_empty() {
            return true;
        }
        match evaluate(condition, false, &Names(self)) {
            Ok(value) => value.to_number() as f32 != 0.0,
            Err(error) => {
                let middle = &b"\" expression is invalid : "[..];
                let parts = [&b"if \""[..], condition, middle, &error];
                self.host.log(Level::Error, &parts.concat());
                false
            }
        }
    }

    fn suits_architecture(&self, node: Node) -> bool {
        let architecture = self.host.device().architecture;
        if architecture.is_empty() {
            return true;
        }
        let has = |list: &[u8]| {
            let mut found = false;
            split_any(trim(&case::lower(list)), b",|", true, |name| {
                found |= name == architecture;
            });
            found
        };
        node.get("ifArch").is_none_or(has) && !node.get("ifNotArch").is_some_and(has)
    }

    /// `colorset:dark|night, iconset:flat`
    fn suits_choices(&self, conditions: &[u8]) -> bool {
        let list = |text: &[u8], separator| {
            let mut parts = Vec::new();
            split(text, separator, true, |part| parts.push(part.to_vec()));
            parts
        };
        for condition in list(conditions, b',') {
            let parts = list(trim(&condition), b':');
            let [subset, accepted] = &parts[..] else {
                continue;
            };
            let chosen = self.choice(trim(subset));
            if chosen.is_empty() {
                return true;
            }
            if !list(trim(accepted), b'|').contains(&chosen) {
                return false;
            }
        }
        true
    }

    /// The choice in a subset: of the user for this system, for all of them, or the one of the theme.
    fn choice(&self, subset: &[u8]) -> Vec<u8> {
        let mut chosen = self.setting_of_system(subset);
        if chosen.is_empty() {
            let known = self.setting_of_theme(subset);
            let setting = || self.host.setting(&[b"subset.", subset].concat());
            chosen = match subset {
                b"menu" => setting(),
                _ => known.unwrap_or_else(setting),
            };
        }
        if chosen.is_empty() {
            let choices = &self.theme.default_choices;
            chosen = choices.get(subset).cloned().unwrap_or_default();
        }
        chosen
    }
}
