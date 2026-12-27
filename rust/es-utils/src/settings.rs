//! The file of the settings of ES: `<config>`, with an element for each value. The passwords of the scrapers are in it.

use crate::replace::{replace, Kind};
use crate::xml::{self, Node};
use crate::{config, numbers, text};
use std::io;
use std::path::Path;

#[derive(Clone, Debug, PartialEq)]
pub enum Value {
    Bool(bool),
    Int(i32),
    Float(f32),
    Text(Vec<u8>),
}

/// The elements, in the order in which ES reads them.
const KINDS: [&[u8]; 4] = [b"bool", b"int", b"float", b"string"];

impl Value {
    fn new(kind: &[u8], text: &[u8]) -> Self {
        match kind {
            b"bool" => Value::Bool(matches!(
                text.first(),
                Some(b'1' | b't' | b'T' | b'y' | b'Y')
            )),
            b"int" => Value::Int(numbers::integer(text, i32::MIN.into(), i32::MAX.into()) as i32),
            b"float" => Value::Float(numbers::leading_double(text).0 as f32),
            _ => Value::Text(text.into()),
        }
    }

    fn kind(&self) -> &'static [u8] {
        KINDS[match self {
            Value::Bool(_) => 0,
            Value::Int(_) => 1,
            Value::Float(_) => 2,
            Value::Text(_) => 3,
        }]
    }
}

/// The names and the values of a file, that nobody else can read any more.
pub fn read(path: &Path) -> Result<Vec<(Vec<u8>, Value)>, String> {
    let data = config::read(path).map_err(|error| error.to_string())?;
    let data = xml::to_utf8(&data);
    let document = xml::Document::parse(&data).map_err(|error| error.to_string())?;
    let root = document.root();
    let root = root.element(b"config").unwrap_or(root);

    let attribute = |node: Node, name: &[u8]| node.attribute(name).unwrap_or_default().to_vec();
    let of_kind = |kind| {
        root.elements(kind).map(move |node| {
            (
                attribute(node, b"name"),
                Value::new(kind, &attribute(node, b"value")),
            )
        })
    };
    Ok(KINDS.into_iter().flat_map(of_kind).collect())
}

fn to_xml(values: &[(&[u8], Value)]) -> Vec<u8> {
    let mut out = b"<?xml version=\"1.0\"?>\n".to_vec();
    if values.is_empty() {
        out.extend(b"<config />\n");
        return out;
    }
    out.extend(b"<config>\n");
    for (name, value) in values {
        let text = match value {
            Value::Bool(value) => value.to_string().into(),
            Value::Int(value) => value.to_string().into(),
            Value::Float(value) => numbers::general(f64::from(*value), 9).into(),
            Value::Text(value) => value.clone(),
        };
        out.extend([b"\t<", value.kind(), b" name=\""].concat());
        xml::escape(text::until_zero(name), &mut out);
        out.extend(b"\" value=\"");
        xml::escape(text::until_zero(&text), &mut out);
        out.extend(b"\" />\n");
    }
    out.extend(b"</config>\n");
    out
}

/// Replaces the file. The old one stays whole until the new one is complete.
pub fn save(path: &Path, values: &[(&[u8], Value)]) -> io::Result<()> {
    replace(path, &to_xml(values), Kind::Private)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn files() {
        let path = std::env::temp_dir().join(format!("es-settings-{}.cfg", std::process::id()));
        let values: [(&[u8], Value); 4] = [
            (b"a", Value::Bool(true)),
            (b"b", Value::Int(-3)),
            (b"c", Value::Float(2.5)),
            (b"d", Value::Text("<é> & \"x\"\n".into())),
        ];
        save(&path, &values).unwrap();
        let text = std::fs::read_to_string(&path).unwrap();
        assert!(text.contains("\t<float name=\"c\" value=\"2.5\" />\n"));
        assert!(text.contains("value=\"&lt;é> &amp; &quot;x&quot;&#10;\" />\n</config>\n"));
        let read_values = read(&path).unwrap();
        assert!(read_values
            .iter()
            .map(|(name, value)| (&**name, value.clone()))
            .eq(values));

        save(&path, &[]).unwrap();
        assert!(read(&path).unwrap().is_empty());
        std::fs::write(
            &path,
            "<int name='x' value='4'/><bool name='y' value='yes'/>",
        )
        .unwrap();
        let read_values = read(&path).unwrap();
        assert_eq!(read_values[0], (b"y".to_vec(), Value::Bool(true)));
        assert_eq!(read_values[1], (b"x".to_vec(), Value::Int(4)));
        std::fs::write(&path, "<config>").unwrap();
        assert!(read(&path).is_err());
        std::fs::remove_file(&path).unwrap();
    }
}
