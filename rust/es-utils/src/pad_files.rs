//! The files `es_input.cfg`, that say what the buttons of the pads are for: the one of the user, the ones of ES and of
//! Batocera, and the one that gives the pads of the players to the launcher.

use crate::inputs::{Input, Kind};
use crate::numbers::integer;
use crate::pad_config::{kind_name, kind_number, Config, Search};
use crate::replace::{self, replace};
use crate::text::shell_quote;
use crate::xml::{to_utf8, Document, Error, Node};
use crate::xml_tree::{children, Tree, ROOT};
use std::ffi::OsString;
use std::io;
use std::path::Path;

/// A pad, and what its inputs are for.
#[derive(Clone, Debug)]
pub struct Pad<'a> {
    /// `joystick`, or `keyboard`...
    pub kind: &'a [u8],
    pub guid: &'a [u8],
    pub name: &'a [u8],
    pub inputs: Vec<(&'a [u8], Input)>,
}

/// The configuration that was found for a pad. It can be the one of another pad.
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Found {
    pub guid: Vec<u8>,
    pub name: Vec<u8>,
    /// The names are in lower case
    pub inputs: Vec<(Vec<u8>, Input)>,
    /// What is wrong in it
    pub warnings: Vec<String>,
}

/// The configuration of a pad in the content of a file.
pub fn read(text: &[u8], guid: &[u8], name: &[u8], search: Search) -> Result<Option<Found>, Error> {
    let text = to_utf8(text);
    let document = Document::parse(&text)?;
    let exact = config(&document, guid, name, Search::Exact);
    let Some(node) = exact.or_else(|| config(&document, guid, name, search)) else {
        return Ok(None);
    };
    let mut found = Found::new(node);
    for input in node.elements(b"input") {
        found.add(input);
    }
    Ok(Some(found))
}

/// The one of Batocera for a pad. `convert` changes the numbers of its inputs, or refuses them.
pub fn read_batocera(
    text: &[u8],
    guid: &[u8],
    name: &[u8],
    mut convert: impl FnMut(Input) -> Option<Input>,
) -> Result<Option<Found>, Error> {
    let text = to_utf8(text);
    let document = Document::parse(&text)?;
    let Some(node) = config(&document, guid, name, Search::Batocera) else {
        return Ok(None);
    };
    let mut found = Found::new(node);
    for input in node.elements(b"input") {
        if kind(input) > Kind::Hat as usize {
            continue; // Batocera also has keys
        }
        if let Some(value) = convert(self::input(input)) {
            found
                .inputs
                .push((attribute(input, b"name").to_ascii_lowercase(), value));
        }
    }
    Ok(Some(found).filter(|found| !found.inputs.is_empty()))
}

fn attribute<'d>(node: Node<'d>, name: &[u8]) -> &'d [u8] {
    node.attribute(name).unwrap_or_default()
}

fn kind(input: Node) -> usize {
    kind_number(attribute(input, b"type"))
}

fn input(node: Node) -> Input {
    let number = |name| integer(attribute(node, name), i32::MIN.into(), i32::MAX.into()) as i32;
    Input {
        kind: kind(node) as i32,
        id: number(b"id"),
        value: number(b"value"),
    }
}

fn config<'d>(
    document: &'d Document,
    guid: &[u8],
    name: &[u8],
    search: Search,
) -> Option<Node<'d>> {
    let list = document.root().element(b"inputList")?;
    let nodes: Vec<Node> = list.elements(b"inputConfig").collect();
    let config = |node: &Node<'d>| Config {
        kind: attribute(*node, b"type"),
        guid: attribute(*node, b"deviceGUID"),
        name: attribute(*node, b"deviceName"),
    };
    let configs: Vec<Config> = nodes.iter().map(config).collect();
    search.find(&configs, guid, name).map(|place| nodes[place])
}

impl Found {
    fn new(node: Node) -> Self {
        Found {
            guid: attribute(node, b"deviceGUID").to_vec(),
            name: attribute(node, b"deviceName").to_vec(),
            ..Self::default()
        }
    }

    fn add(&mut self, node: Node) {
        let name = attribute(node, b"name");
        let shown = String::from_utf8_lossy;
        if kind(node) == kind_number(b"") {
            let warning = format!(
                "the input {} has an unknown type, {}",
                shown(name),
                shown(attribute(node, b"type"))
            );
            self.warnings.push(warning);
            return;
        }
        let input = input(node);
        if input.value == 0 {
            self.warnings
                .push(format!("the input {} has no value", shown(name)));
        }
        self.inputs.push((name.to_ascii_lowercase(), input));
    }
}

/// Adds a pad to a list.
fn append(tree: &mut Tree, list: u32, pad: &Pad) {
    let node = tree.append(list, b"inputConfig");
    tree.add_attribute(node, b"type", pad.kind);
    tree.add_attribute(node, b"deviceName", pad.name);
    tree.add_attribute(node, b"deviceGUID", pad.guid);
    for (name, input) in &pad.inputs {
        let node = tree.append(node, b"input");
        tree.add_attribute(node, b"name", name);
        tree.add_attribute(node, b"type", kind_name(input.kind).as_bytes());
        tree.add_attribute(node, b"id", input.id.to_string().as_bytes());
        tree.add_attribute(node, b"value", input.value.to_string().as_bytes());
    }
}

/// The content of a file with these pads only.
pub fn list(pads: &[Pad]) -> Vec<u8> {
    let mut tree = Tree::default();
    let list = tree.append(ROOT, b"inputList");
    for pad in pads {
        append(&mut tree, list, pad);
    }
    tree.to_xml(b"\t")
}

/// The content of a file where a pad replaces the one with the same name and GUID. With an error if the file is damaged:
/// what comes after it is lost.
pub fn with_pad(text: &[u8], pad: &Pad) -> (Vec<u8>, Option<Error>) {
    let (mut tree, error) = Tree::parse(to_utf8(text).into_owned(), false);
    let list = match tree.child(ROOT, b"inputList") {
        ROOT => tree.append(ROOT, b"inputList"),
        list => list,
    };
    let is_pad = |node: &u32| {
        let attribute = |name: &str| tree.attribute(*node, name.as_bytes()).unwrap_or_default();
        (attribute("deviceGUID"), attribute("deviceName")) == (pad.guid, pad.name)
    };
    let old = children(&tree, Some(list), "inputConfig")
        .into_iter()
        .find(is_pad);
    if let Some(old) = old {
        tree.remove(old);
    }
    append(&mut tree, list, pad);
    (tree.to_xml(b"\t"), error)
}

/// The copy that is made of a damaged file.
pub fn damaged(file: &Path) -> OsString {
    [file.as_os_str(), ".damaged".as_ref()]
        .into_iter()
        .collect()
}

/// Puts a pad in a file. Gives what was wrong in it: a copy of the damaged file is made before.
pub fn save(file: &Path, pad: &Pad) -> io::Result<Option<Error>> {
    let old = match std::fs::read(file) {
        Err(error) if error.kind() == io::ErrorKind::NotFound => {
            replace(file, &list(std::slice::from_ref(pad)), replace::Kind::Usual)?;
            return Ok(None);
        }
        old => old?,
    };
    let (text, error) = with_pad(&old, pad);
    if error.is_some() {
        std::fs::write(damaged(file), &old)?;
    }
    replace(file, &text, replace::Kind::Usual)?;
    Ok(error)
}

/// How many buttons, hats and axes a pad has, and its place among the pads.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Device {
    pub index: i32,
    pub buttons: i32,
    pub hats: i32,
    pub axes: i32,
}

/// The arguments that describe the pad of a player (from 1) to the launcher.
pub fn arguments(player: i32, guid: &[u8], name: &[u8], device: Device) -> Vec<u8> {
    let Device {
        index,
        buttons,
        hats,
        axes,
    } = device;
    let mut out = format!("-p{player}index {index} -p{player}guid ").into_bytes();
    out.extend(guid);
    out.extend(format!(" -p{player}name ").as_bytes());
    // The name comes from the pad: none of its characters may reach the shell
    shell_quote(name, |part| out.extend(part));
    let numbers = [("buttons", buttons), ("hats", hats), ("axes", axes)];
    for (what, number) in numbers {
        out.extend(format!(" -p{player}nb{what} {number}").as_bytes());
    }
    out.push(b' ');
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    const GUID: &[u8] = b"0300abcd5e0400008e02000010010000";

    fn pad(name: &'static [u8], id: i32) -> Pad<'static> {
        let input = |kind, id, value| Input {
            kind: kind as i32,
            id,
            value,
        };
        let inputs = vec![
            (&b"a"[..], input(Kind::Button, id, 1)),
            (b"up", input(Kind::Hat, 0, 1)),
        ];
        Pad {
            kind: b"joystick",
            guid: GUID,
            name,
            inputs,
        }
    }

    #[test]
    fn reading() {
        let text = list(&[pad(b"One", 1), pad(b"T\"o", 2)]);
        let exact = |name| read(&text, GUID, name, Search::Exact).unwrap();
        let found = exact(b"T\"o").unwrap();
        let input = Input {
            kind: 1,
            id: 2,
            value: 1,
        };
        assert_eq!(
            (found.inputs.len(), &found.inputs[0]),
            (2, &(b"a".to_vec(), input))
        );
        assert!(found.warnings.is_empty() && exact(b"Three").is_none());
        let found = read(&text, GUID, b"Three", Search::Approximate)
            .unwrap()
            .unwrap();
        assert_eq!(found.name, b"One");
        assert!(read(b"<inputList>", GUID, b"One", Search::Exact).is_err());

        let text = br#"<inputList><inputConfig><input name="A" type="error" id="1" value="1"/>
            <input name="B" type="key" id="0x10"/></inputConfig></inputList>"#;
        let found = read(text, b"", b"", Search::Exact).unwrap().unwrap();
        assert_eq!(
            found.inputs,
            [(
                b"b".to_vec(),
                Input {
                    kind: 3,
                    id: 16,
                    value: 0
                }
            )]
        );
        assert_eq!(found.warnings.len(), 2);
    }

    #[test]
    fn batocera() {
        let text = list(&[pad(b"One", 1)]);
        let other = b"030000005e0400008e02000010010000";
        let next = |input: Input| {
            (input.kind == 1).then_some(Input {
                id: input.id + 1,
                ..input
            })
        };
        let found = read_batocera(&text, other, b"Two", next).unwrap().unwrap();
        assert_eq!(
            found.inputs,
            [(
                b"a".to_vec(),
                Input {
                    kind: 1,
                    id: 2,
                    value: 1
                }
            )]
        );
        assert_eq!(read_batocera(&text, other, b"Two", |_| None), Ok(None));
    }

    #[test]
    fn writing() {
        let file = std::env::temp_dir().join(format!("es-pad-files-{}", std::process::id()));
        assert_eq!(save(&file, &pad(b"One", 1)).unwrap(), None);
        assert_eq!(save(&file, &pad(b"Two", 2)).unwrap(), None);
        assert_eq!(save(&file, &pad(b"One", 3)).unwrap(), None);
        let text = std::fs::read(&file).unwrap();
        assert_eq!(text, list(&[pad(b"Two", 2), pad(b"One", 3)]));

        std::fs::write(&file, &text[..text.len() - 20]).unwrap();
        assert!(save(&file, &pad(b"Two", 4)).unwrap().is_some());
        let copy = std::fs::read(damaged(&file)).unwrap();
        assert_eq!(copy, text[..text.len() - 20]);
        std::fs::remove_file(damaged(&file)).unwrap();
        std::fs::remove_file(file).unwrap();
    }

    #[test]
    fn for_the_launcher() {
        let device = Device {
            index: 3,
            buttons: 11,
            hats: 1,
            axes: 6,
        };
        let text = String::from_utf8(arguments(2, b"03", b"d'or $(x)", device)).unwrap();
        let name = r"'d'\''or $(x)'";
        assert_eq!(
            text,
            format!(
                "-p2index 3 -p2guid 03 -p2name {name} -p2nbbuttons 11 -p2nbhats 1 -p2nbaxes 6 "
            )
        );
    }
}
