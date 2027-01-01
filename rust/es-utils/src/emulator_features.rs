//! The files `es_features*.cfg`: the options that the menus offer for all the games, for each emulator, for its cores,
//! and for their systems.

use crate::numbers::to_integer;
use crate::text;
use crate::xml_tree::{child, children, elements, Tree};
use std::collections::BTreeMap;

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Choice {
    pub name: Vec<u8>,
    pub value: Vec<u8>,
}

/// An option of a menu
#[derive(Clone, Default)]
pub struct Feature {
    pub name: Vec<u8>,
    /// Its name in the settings
    pub value: Vec<u8>,
    pub description: Vec<u8>,
    pub submenu: Vec<u8>,
    pub preset: Vec<u8>,
    pub preset_parameters: Vec<u8>,
    pub group: Vec<u8>,
    /// The option is only there when this setting is
    pub required_setting: Vec<u8>,
    pub order: i32,
    pub choices: Vec<Choice>,
}

/// What an emulator, a core or a system can do
#[derive(Default)]
pub struct Set {
    pub name: Vec<u8>,
    /// See `flag`
    pub flags: u32,
    pub features: Vec<Feature>,
}

#[derive(Default)]
pub struct Core {
    pub set: Set,
    pub systems: Vec<Set>,
}

#[derive(Default)]
pub struct Emulator {
    pub set: Set,
    pub systems: Vec<Set>,
    pub cores: Vec<Core>,
}

#[derive(Default)]
pub struct Features {
    /// The ones that the others refer to
    pub shared: Vec<Feature>,
    pub global: Vec<Feature>,
    pub emulators: BTreeMap<Vec<u8>, Emulator>,
}

const AUTOSAVE: u32 = 256;

/// The number of what ES has its own menu for. The same as `EmulatorFeatures::Features` in C++.
#[must_use]
pub fn flag(name: &[u8]) -> u32 {
    match name {
        b"ratio" => 1,
        b"rewind" => 2,
        b"smooth" => 4,
        b"shaders" => 8,
        b"pixel_perfect" => 16,
        b"decoration" => 32,
        b"latency_reduction" => 64,
        b"game_translation" => 128,
        b"autosave" => AUTOSAVE,
        b"netplay" => 512,
        b"fullboot" => 1024,
        b"emulated_wiimotes" => 2048,
        b"screen_layout" => 4096,
        b"internal_resolution" => 8192,
        b"videomode" => 16384,
        b"colorization" => 32768,
        b"padtokeyboard" | b"joystick2pad" => 65536,
        b"cheevos" => 131_072,
        b"autocontrollers" => 262_144,
        b"videofilters" => 524_288,
        _ => 0,
    }
}

/// The ones that a shared option with the same name does not replace
const ALWAYS: u32 = AUTOSAVE | 512 | 65536 | 131_072;

/// Each name of a list separated by commas
fn names(list: &[u8]) -> Vec<&[u8]> {
    if list.is_empty() {
        return Vec::new();
    }
    list.split(|byte| *byte == b',').map(text::trim).collect()
}

fn is_autosave(features: &[Feature]) -> bool {
    features.iter().any(|feature| feature.value == b"autosave")
}

/// Puts the attribute in `out`, if there is one
fn read(tree: &Tree, node: u32, name: &str, out: &mut Vec<u8>) {
    if let Some(value) = tree.attribute(node, name.as_bytes()) {
        *out = value.to_vec();
    }
}

/// The attribute `value`, or what `name` gives
fn value_of(tree: &Tree, node: u32, name: &[u8]) -> Vec<u8> {
    let from_name = || {
        let with_underscore = |byte: &u8| if *byte == b' ' { b'_' } else { *byte };
        name.iter().map(with_underscore).collect()
    };
    let value = tree.attribute(node, b"value");
    value.map_or_else(from_name, <[u8]>::to_vec)
}

/// What an option can have, and a reference to a shared one can change
fn read_common(tree: &Tree, node: u32, feature: &mut Feature) {
    read(tree, node, "submenu", &mut feature.submenu);
    read(tree, node, "preset", &mut feature.preset);
    read(
        tree,
        node,
        "preset-parameters",
        &mut feature.preset_parameters,
    );
    read(tree, node, "group", &mut feature.group);
    read(tree, node, "requires", &mut feature.required_setting);
    if let Some(order) = tree.attribute(node, b"order") {
        feature.order = to_integer(order);
    }
}

/// None if there is nothing to choose
fn read_feature(tree: &Tree, node: u32) -> Option<Feature> {
    let name = tree.attribute(node, b"name")?;
    let choices = children(tree, Some(node), "choice").into_iter();
    let choices = choices.filter_map(|choice| {
        let name = tree.attribute(choice, b"name")?;
        Some(Choice {
            name: name.to_vec(),
            value: value_of(tree, choice, name),
        })
    });
    let mut feature = Feature {
        name: name.to_vec(),
        value: value_of(tree, node, name),
        choices: choices.collect(),
        ..Feature::default()
    };
    read(tree, node, "description", &mut feature.description);
    read_common(tree, node, &mut feature);
    (!feature.choices.is_empty() || !feature.preset.is_empty()).then_some(feature)
}

/// The element that groups the others, that can be left out
fn group(tree: &Tree, node: u32, name: &str) -> u32 {
    child(tree, node, name).unwrap_or(node)
}

/// Each name of each element, with the element
fn named<'t>(tree: &'t Tree, parent: u32, name: &'static str) -> Vec<(&'t [u8], u32)> {
    let nodes = children(tree, Some(parent), name).into_iter();
    let nodes = nodes.filter_map(|node| Some((tree.attribute(node, b"name")?, node)));
    nodes
        .flat_map(|(list, node)| names(list).into_iter().map(move |name| (name, node)))
        .collect()
}

/// Reads what refers to the shared options.
struct Reader<'a> {
    tree: &'a Tree,
    shared: &'a [Feature],
}

impl Reader<'_> {
    fn shared_value(&self, value: &[u8]) -> Option<&Feature> {
        self.shared.iter().find(|feature| feature.value == value)
    }

    /// A shared option, with what this element changes
    fn reference(&self, node: u32) -> Option<Feature> {
        let by_name = self.tree.attribute(node, b"name");
        let by_name = by_name.and_then(|name| self.shared.iter().find(|other| other.name == name));
        let by_value = || self.shared_value(self.tree.attribute(node, b"value")?);
        let mut feature = by_name.or_else(by_value)?.clone();
        read_common(self.tree, node, &mut feature);
        Some(feature)
    }

    fn features(&self, node: u32) -> Vec<Feature> {
        let list = self.tree.attribute(node, b"features");
        let listed = list.map(names).unwrap_or_default().into_iter();
        let listed = listed.filter_map(|name| self.shared_value(name).cloned());
        let own = elements(self.tree, group(self.tree, node, "features"));
        let own = own.filter_map(|node| match self.tree.name(node) {
            b"sharedFeature" => self.reference(node),
            b"feature" => read_feature(self.tree, node),
            _ => None,
        });
        listed.chain(own).collect()
    }

    /// None without a list
    fn flags(&self, node: u32) -> Option<u32> {
        let list = self.tree.attribute(node, b"features")?;
        let flags = names(list).into_iter().map(|name| match flag(name) {
            flag if flag & ALWAYS == 0 && self.shared_value(name).is_some() => 0,
            flag => flag,
        });
        Some(flags.fold(0, |all, flag| all | flag))
    }

    fn set(&self, node: u32, name: &[u8]) -> Set {
        Set {
            name: name.to_vec(),
            flags: self.flags(node).unwrap_or(0),
            features: self.features(node),
        }
    }

    fn core(&self, emulator: &mut Emulator, node: u32, name: &[u8]) {
        let set = with_autosave(self.set(node, name));
        let known = emulator.cores.iter().position(|core| core.set.name == name);
        let index = known.unwrap_or_else(|| {
            emulator.cores.push(Core::default());
            emulator.cores.len() - 1
        });
        let core = &mut emulator.cores[index];
        core.set.add(set);
        for (name, node) in named(self.tree, group(self.tree, node, "systems"), "system") {
            let set = with_autosave(self.set(node, name));
            if set.flags != 0 || !set.features.is_empty() {
                add_to(&mut core.systems, set);
            }
        }
    }

    fn emulator(&self, emulator: &mut Emulator, node: u32, name: &[u8]) {
        let mut set = self.set(node, name);
        if self.flags(node).is_none() {
            set = with_autosave(set); // a list says it itself
        }
        emulator.set.add(set);
        for (name, node) in named(self.tree, group(self.tree, node, "cores"), "core") {
            self.core(emulator, node, name);
        }
        for (name, node) in named(self.tree, group(self.tree, node, "systems"), "system") {
            add_to(&mut emulator.systems, self.set(node, name));
        }
    }
}

impl Set {
    fn add(&mut self, other: Set) {
        self.name = other.name;
        self.flags |= other.flags;
        self.features.extend(other.features);
    }
}

fn with_autosave(mut set: Set) -> Set {
    if is_autosave(&set.features) {
        set.flags |= AUTOSAVE;
    }
    set
}

fn add_to(sets: &mut Vec<Set>, set: Set) {
    match sets.iter_mut().find(|other| other.name == set.name) {
        Some(known) => known.add(set),
        None => sets.push(set),
    }
}

impl Features {
    /// `list` is the element `<features>` of the file.
    pub fn read(tree: &Tree, list: u32) -> Self {
        let options = |name, shared: &[Feature]| {
            let node = child(tree, list, name);
            node.map_or(Vec::new(), |node| Reader { tree, shared }.features(node))
        };
        let shared = options("sharedFeatures", &[]);
        let mut global = options("globalFeatures", &shared);
        global.sort_by_key(|feature| feature.order);

        let mut emulators = BTreeMap::<Vec<u8>, Emulator>::new();
        let reader = Reader {
            tree,
            shared: &shared,
        };
        for (name, node) in named(tree, list, "emulator") {
            reader.emulator(emulators.entry(name.to_vec()).or_default(), node, name);
        }
        Features {
            shared,
            global,
            emulators,
        }
    }
}

/// Adds the elements of a group to the same group of the main file. One with the same value replaces the old one.
fn merge_group(
    (tree, list): (&mut Tree, u32),
    (other, other_list): (&Tree, u32),
    group: &str,
    names: &[&'static str],
) {
    let Some(from) = child(other, other_list, group) else {
        return;
    };
    let Some(to) = child(tree, list, group) else {
        tree.append_copy(list, other, from);
        return;
    };
    for name in names {
        for element in children(other, Some(from), name) {
            let value = other.attribute(element, b"value").unwrap_or_default();
            if value.is_empty() {
                continue;
            }
            let mut old = children(tree, Some(to), name).into_iter();
            let old = old.find(|old| tree.attribute(*old, b"value") == Some(value));
            if let Some(old) = old {
                tree.remove(old);
            }
            tree.append_copy(to, other, element);
        }
    }
}

/// Adds what is in an additional file. Both lists are elements `<features>`.
pub fn merge(tree: &mut Tree, list: u32, other: &Tree, other_list: u32) {
    let from = (other, other_list);
    merge_group((tree, list), from, "sharedFeatures", &["feature"]);
    let names = ["sharedFeature", "feature"];
    merge_group((tree, list), from, "globalFeatures", &names);
    for emulator in children(other, Some(other_list), "emulator") {
        tree.append_copy(list, other, emulator);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::xml_tree::ROOT;

    fn tree(text: &str) -> (Tree, u32) {
        let (tree, error) = Tree::parse(text.into(), false);
        assert!(error.is_none());
        let list = child(&tree, ROOT, "features").unwrap();
        (tree, list)
    }

    const MAIN: &str = r#"<features>
  <sharedFeatures>
    <feature name="RATIO" value="ratio"><choice name="4/3"/><choice name="Full screen"/></feature>
    <feature name="SAVE" value="autosave" order="3"><choice name="On" value="1"/></feature>
    <feature name="Nothing to choose"/>
  </sharedFeatures>
  <globalFeatures>
    <sharedFeature value="autosave" submenu="A"/>
    <feature name="Vertical sync"><choice name="On" value="1"/></feature>
  </globalFeatures>
  <emulator name="b, a" features="ratio, netplay,rewind">
    <cores><core name="x,y"><sharedFeature name="SAVE"/><system name="gb,nes" features="cheevos"/><system name="none"/></core></cores>
    <systems><system name="gb"/></systems>
  </emulator>
  <emulator name="a" features="joystick2pad"><core name="x" features="smooth"/></emulator>
</features>"#;

    #[test]
    fn reads() {
        let (tree, list) = tree(MAIN);
        let features = Features::read(&tree, list);
        assert_eq!(features.shared.len(), 2);
        assert_eq!(features.shared[0].choices[1].value, b"Full_screen");
        let global: Vec<_> = features
            .global
            .iter()
            .map(|x| (&x.value[..], x.order))
            .collect();
        assert_eq!(global, [(&b"Vertical_sync"[..], 0), (b"autosave", 3)]);
        assert_eq!(features.global[1].submenu, b"A");

        assert_eq!(features.emulators.len(), 2);
        let emulator = &features.emulators[&b"a"[..]];
        assert_eq!(emulator.set.flags, 512 | 2 | 65536);
        assert_eq!(emulator.set.features.len(), 1);
        assert_eq!(emulator.systems.len(), 1);
        assert_eq!(emulator.cores.len(), 2);
        assert_eq!(emulator.cores[0].set.flags, AUTOSAVE | 4);
        let systems = &emulator.cores[0].systems;
        assert_eq!(
            systems.iter().map(|x| &x.name[..]).collect::<Vec<_>>(),
            [b"gb", &b"nes"[..]]
        );
        assert_eq!(systems[1].flags, 131_072);
    }

    #[test]
    fn merges() {
        let (mut main, list) = tree(MAIN);
        let (other, other_list) = tree(
            r#"<features>
  <sharedFeatures><feature name="MINE" value="ratio" preset="p"/><feature name="no value" preset="p"/></sharedFeatures>
  <emulator name="c" features="ratio"/>
</features>"#,
        );
        merge(&mut main, list, &other, other_list);
        let features = Features::read(&main, list);
        let shared: Vec<_> = features.shared.iter().map(|x| &x.name[..]).collect();
        assert_eq!(shared, [b"SAVE", &b"MINE"[..]]);
        assert_eq!(features.emulators[&b"c"[..]].set.features[0].name, b"MINE");

        let (mut empty, list) = tree("<features/>");
        merge(
            &mut empty,
            list,
            &main,
            child(&main, ROOT, "features").unwrap(),
        );
        assert_eq!(Features::read(&empty, list).global.len(), 2);
    }
}
