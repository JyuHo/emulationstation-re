//! The rules of the custom shaders of the themes: which child of an element the shader type picks
//! and the parameters that it gives it.
//!
//! The shaders and their elements stay in C++, which does the traversal and assigns the result;
//! these functions only decide.

use crate::text;

/// The `PropertyType` of a text property (`ThemeElement::Property::PropertyType::String`).
const STRING_PROPERTY: u8 = 0;

/// The properties of a child that are not parameters of the shader.
const RESERVED: [&[u8]; 4] = [b"pos", b"path", b"size", b"zIndex"];

/// A property of a child of the element.
#[derive(Clone, Copy, Debug)]
pub struct Property<'a> {
    pub name: &'a [u8],
    /// `ThemeElement::Property::PropertyType`: only `String` is a parameter.
    pub kind: u8,
    /// The string of the property, read as `get<std::string>` does.
    pub text: &'a [u8],
}

/// A child of the element.
#[derive(Clone, Copy, Debug)]
pub struct Child<'a> {
    pub kind: &'a [u8],
    pub properties: &'a [Property<'a>],
}

/// A custom shader: the path of the child that gives it, and its parameters in map order.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Shader {
    pub path: Vec<u8>,
    pub parameters: Vec<(Vec<u8>, Vec<u8>)>,
}

/// Parses the custom shader of `shader_type` from the children of an element. The last child with a
/// non-empty path gives the path; the parameters of every such child are kept, in their order.
pub fn parse(children: &[Child<'_>], shader_type: &[u8]) -> Shader {
    let mut path = Vec::new();
    let mut parameters = std::collections::BTreeMap::new();

    for child in children {
        if child.kind != shader_type {
            continue;
        }
        let Some(found) = child
            .properties
            .iter()
            .find(|property| property.name == b"path")
        else {
            continue;
        };
        if found.text.is_empty() {
            continue;
        }

        path = found.text.to_vec();
        for property in child.properties {
            if RESERVED.iter().any(|reserved| *reserved == property.name) {
                continue;
            }
            if property.kind != STRING_PROPERTY {
                continue;
            }

            parameters.insert(property.name.to_vec(), property.text.to_vec());
            if property.name != b"enabled_binding"
                && property
                    .name
                    .windows(b"_binding".len())
                    .any(|part| part == b"_binding")
            {
                let mut stripped = Vec::with_capacity(property.name.len());
                text::replace(property.name, b"_binding", b"", |piece| {
                    stripped.extend_from_slice(piece);
                });
                parameters.insert(stripped, Vec::new());
            }
        }
    }

    Shader {
        path,
        parameters: parameters.into_iter().collect(),
    }
}

/// The value of a parameter when a theme sets the shader again: when the path did not change, an
/// empty value keeps the previous one. None when the value has to stay as it is.
pub fn merge_parameter<'a>(
    same_path: bool,
    current: &[u8],
    previous: Option<&'a [u8]>,
) -> Option<&'a [u8]> {
    if same_path && current.is_empty() {
        previous
    } else {
        None
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn property<'a>(name: &'a [u8], kind: u8, text: &'a [u8]) -> Property<'a> {
        Property { name, kind, text }
    }

    type Parsed = (Vec<u8>, Vec<(Vec<u8>, Vec<u8>)>);

    fn shader(children: &[Child<'_>], kind: &[u8]) -> Parsed {
        let parsed = parse(children, kind);
        (parsed.path, parsed.parameters)
    }

    #[test]
    fn a_shader_keeps_the_last_path_and_every_parameter() {
        let first = [
            property(b"path", STRING_PROPERTY, b"first.glsl"),
            property(b"strength", STRING_PROPERTY, b"0.5"),
            property(b"count", 1, b"12"),
        ];
        let second = [
            property(b"path", STRING_PROPERTY, b"second.glsl"),
            property(b"strength", STRING_PROPERTY, b"0.8"),
            property(b"color", STRING_PROPERTY, b"red"),
        ];
        let children = [
            Child {
                kind: b"shader",
                properties: &first,
            },
            Child {
                kind: b"shader",
                properties: &second,
            },
        ];

        assert_eq!(
            shader(&children, b"shader"),
            (
                b"second.glsl".to_vec(),
                vec![
                    (b"color".to_vec(), b"red".to_vec()),
                    (b"strength".to_vec(), b"0.8".to_vec()),
                ]
            )
        );
        assert_eq!(shader(&children, b"other").0, Vec::<u8>::new());
    }

    #[test]
    fn empty_paths_and_other_types_are_ignored() {
        let empty = [property(b"path", STRING_PROPERTY, b"")];
        let missing = [property(b"kind", STRING_PROPERTY, b"shader")];
        let good = [
            property(b"path", 1, b""),
            property(b"enabled", STRING_PROPERTY, b"true"),
        ];
        let empty_path = [
            property(b"path", STRING_PROPERTY, b""),
            property(b"enabled", STRING_PROPERTY, b"false"),
        ];
        let valid = [property(b"path", STRING_PROPERTY, b"ok.glsl")];
        let children = [
            Child {
                kind: b"shader",
                properties: &empty,
            },
            Child {
                kind: b"shader",
                properties: &missing,
            },
            Child {
                kind: b"shader",
                properties: &good,
            },
            Child {
                kind: b"shader",
                properties: &empty_path,
            },
            Child {
                kind: b"other",
                properties: &valid,
            },
        ];
        assert_eq!(shader(&children, b"shader"), (Vec::new(), Vec::new()));
    }

    #[test]
    fn reserved_names_and_non_strings_are_skipped() {
        let properties = [
            property(b"path", STRING_PROPERTY, b"shader.glsl"),
            property(b"pos", STRING_PROPERTY, b"0 0"),
            property(b"size", STRING_PROPERTY, b"1 1"),
            property(b"zIndex", STRING_PROPERTY, b"2"),
            property(b"enabled", STRING_PROPERTY, b"true"),
            property(b"enabled", 3, b""),
            property(b"amount", 2, b"1.5"),
            property(b"title", STRING_PROPERTY, b"a\0b"),
        ];
        let children = [Child {
            kind: b"shader",
            properties: &properties,
        }];
        assert_eq!(
            shader(&children, b"shader"),
            (
                b"shader.glsl".to_vec(),
                vec![
                    (b"enabled".to_vec(), b"true".to_vec()),
                    (b"title".to_vec(), b"a\0b".to_vec()),
                ]
            )
        );
    }

    #[test]
    fn bindings_add_an_empty_parameter() {
        let properties = [
            property(b"path", STRING_PROPERTY, b"s.glsl"),
            property(b"enabled_binding", STRING_PROPERTY, b"true"),
            property(b"color_binding", STRING_PROPERTY, b"param"),
            property(b"with_binding_twice", STRING_PROPERTY, b"x"),
            property(b"with_binding_twice_binding", STRING_PROPERTY, b"y"),
            property(b"gone_binding", STRING_PROPERTY, b"value"),
        ];
        let children = [Child {
            kind: b"shader",
            properties: &properties,
        }];
        assert_eq!(
            shader(&children, b"shader"),
            (
                b"s.glsl".to_vec(),
                vec![
                    (b"color".to_vec(), Vec::new()),
                    (b"color_binding".to_vec(), b"param".to_vec()),
                    (b"enabled_binding".to_vec(), b"true".to_vec()),
                    (b"gone".to_vec(), Vec::new()),
                    (b"gone_binding".to_vec(), b"value".to_vec()),
                    (b"with_binding_twice".to_vec(), b"x".to_vec()),
                    (b"with_binding_twice_binding".to_vec(), b"y".to_vec()),
                    (b"with_twice".to_vec(), Vec::new()),
                ]
            )
        );
    }

    #[test]
    fn bindings_collide_in_property_order() {
        let binding_first = [
            property(b"path", STRING_PROPERTY, b"s.glsl"),
            property(b"color_binding", STRING_PROPERTY, b"set"),
            property(b"color", STRING_PROPERTY, b"last"),
        ];
        let value_first = [
            property(b"path", STRING_PROPERTY, b"s.glsl"),
            property(b"color", STRING_PROPERTY, b"last"),
            property(b"color_binding", STRING_PROPERTY, b"set"),
        ];
        let first = shader(
            &[Child {
                kind: b"shader",
                properties: &binding_first,
            }],
            b"shader",
        );
        let second = shader(
            &[Child {
                kind: b"shader",
                properties: &value_first,
            }],
            b"shader",
        );
        assert_eq!(
            first.1.iter().find(|(name, _)| name == b"color").unwrap().1,
            b"last"
        );
        assert_eq!(
            second
                .1
                .iter()
                .find(|(name, _)| name == b"color")
                .unwrap()
                .1,
            b""
        );
    }

    #[test]
    fn odd_bytes_are_kept() {
        let properties = [
            property(b"path", STRING_PROPERTY, b"a\0b\xff"),
            property(b"na\0me", STRING_PROPERTY, b"va\0l\xfe"),
            property(b"_binding", STRING_PROPERTY, b"x"),
        ];
        let children = [Child {
            kind: b"ty\0pe\x80",
            properties: &properties,
        }];
        assert_eq!(
            shader(&children, b"ty\0pe\x80"),
            (
                b"a\0b\xff".to_vec(),
                vec![
                    (Vec::new(), Vec::new()),
                    (b"_binding".to_vec(), b"x".to_vec()),
                    (b"na\0me".to_vec(), b"va\0l\xfe".to_vec()),
                ]
            )
        );
    }
}
