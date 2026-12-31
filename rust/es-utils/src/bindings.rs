//! What the components of a theme show of the games and the systems, such as `{game:name} + " !"`.
//!
//! `{type:property}` is replaced by the value of a property, that belongs to an object: the game, its system,
//! ES, the settings... A property can be another object: `{game:system:name}`.

use crate::expression::{self, evaluate, fixed};
use crate::text::{extract, find, replace, split, trim};
use crate::{case, numbers};
use std::borrow::Cow;

#[derive(Clone, Debug, PartialEq)]
pub enum Property<Object> {
    None,
    Text(Vec<u8>),
    Path(Vec<u8>),
    Integer(i32),
    Number(f64),
    Bool(bool),
    Object(Object),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Word {
    Yes,
    No,
    Unknown,
    None,
}

pub trait Objects {
    type Object: Copy;
    /// What is before `:`.
    fn kind(&self, object: Self::Object) -> Vec<u8>;
    /// The system of a game, for example. Its properties can be shown too.
    fn parent(&self, object: Self::Object) -> Option<Self::Object>;
    fn property(&self, object: Self::Object, name: &[u8]) -> Property<Self::Object>;
    /// In the language of the user.
    fn word(&self, word: Word) -> Vec<u8>;
    /// As in [`expression::Host`].
    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>>;
}

/// An expression with its values.
struct Filled {
    /// As it is shown.
    text: Vec<u8>,
    /// As it is computed: the texts are in quotes.
    code: Vec<u8>,
}

/// The functions of ES, without variables: they are replaced before.
struct Functions<'a, O>(&'a O);

impl<O: Objects> expression::Host for Functions<'_, O> {
    fn has_variables(&self) -> bool {
        false
    }

    fn variable(&self, _: &[u8]) -> Option<expression::Value> {
        None
    }

    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
        self.0.call(name, arguments)
    }
}

/// What a property of a component receives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Text,
    /// Also the colors.
    Integer,
    Number,
    Bool,
}

#[derive(Clone, Debug, PartialEq)]
pub enum Value {
    Text(Vec<u8>),
    Integer(i32),
    Number(f64),
    Bool(bool),
}

pub struct Binder<'a, O: Objects> {
    pub objects: &'a O,
    /// The game or the system that is shown. Without it, there is nothing to compute.
    pub shown: Option<O::Object>,
    /// These ones are always there.
    pub common: [O::Object; 2],
    /// Shows a word when there is no value.
    pub fills_blanks: bool,
}

impl<O: Objects> Binder<'_, O> {
    /// The value for a property of a component, and why it could not be computed: it is then made from the
    /// text.
    pub fn value(
        &self,
        property: &[u8],
        kind: Kind,
        text: &[u8],
    ) -> (Value, Option<expression::Error>) {
        let is_alone = matches!(text, [b'{', .., b'}'])
            && text.iter().filter(|byte| **byte == b'{').count() == 1;
        let is_color = find(&case::lower(property), b"color", 0).is_some();
        let Filled { text, code } = self.fill(text);

        let is_done = match kind {
            Kind::Integer => matches!(&text[..], b"0" | b"1"),
            Kind::Bool => matches!(&code[..], b"0" | b"1"),
            Kind::Text | Kind::Number => false,
        };
        let mut error = None;
        let mut result = expression::Value::default();
        if self.shown.is_some() && !is_alone && !is_done {
            match evaluate(&code, is_color, &Functions(self.objects)) {
                Ok(value) => result = value,
                Err(why) => {
                    let parts = [b"Evaluation exception ", &why[..], b" : ", &code];
                    error = Some(parts.concat());
                }
            }
        }

        let number = only_number(&result);
        let value = match kind {
            Kind::Text => {
                let result = match number {
                    Some(number) => (number as i64).to_string().into_bytes(),
                    None => only_text(result).unwrap_or(text),
                };
                Value::Text(trim(&result).to_vec())
            }
            // a color uses the 32 bits, and has no sign
            Kind::Integer => Value::Integer(
                number.map_or_else(|| numbers::to_integer(&text), |number| number as i64 as i32),
            ),
            Kind::Number => Value::Number(number.unwrap_or_else(|| numbers::to_double(&text))),
            Kind::Bool => Value::Bool(match &code[..] {
                b"1" => true,
                _ => number.is_some_and(|number| number != 0.0),
            }),
        };
        (value, error)
    }

    /// Whether an animation is played.
    pub fn is_enabled(&self, text: &[u8]) -> bool {
        let code = self.fill(text).code;
        self.shown.is_some()
            && evaluate(&code, false, &Functions(self.objects))
                .is_ok_and(|value| only_number(&value).is_some_and(|number| number != 0.0))
    }

    /// The text that an expression gives.
    pub fn text(&self, text: &[u8]) -> Result<Vec<u8>, expression::Error> {
        let code = self.fill(text).code;
        let value = evaluate(&code, false, &Functions(self.objects))?;
        Ok(match only_number(&value) {
            Some(number) => fixed(number).into(),
            None => only_text(value).unwrap_or_default(),
        })
    }

    fn fill(&self, text: &[u8]) -> Filled {
        let mut filled = Filled {
            text: text.to_vec(),
            code: text.to_vec(),
        };
        if self.shown.is_some() {
            // names of the older themes
            let text = replaced(text, b"{binding:", b"{system:");
            let text = replaced(&text, b"{collection:", b"{game:collection:");
            filled.code.clone_from(&text);
            filled.text = text;
        } else {
            for name in names(text, b"{") {
                if name.contains(&b':') {
                    let name = [b"{", &name[..], b"}"].concat();
                    filled.text = replaced(&filled.text, &name, b"");
                }
            }
        }

        let next = |object: &O::Object| self.objects.parent(*object);
        for object in std::iter::successors(self.shown, next).chain(self.common) {
            self.fill_with(object, &mut filled);
        }
        filled
    }

    fn fill_with(&self, object: O::Object, filled: &mut Filled) {
        let start = [b"{", &self.objects.kind(object)[..], b":"].concat();
        for name in names(&filled.text, &start) {
            let property = self.find(object, &name);
            let is_path = matches!(property, Property::Path(_));
            let (mut text, code) = self.write(property);
            if self.fills_blanks && !is_path {
                match &text[..] {
                    b"" => text = self.objects.word(Word::Unknown),
                    b"0" => text = self.objects.word(Word::None),
                    _ => {}
                }
            }
            let whole = [&start[..], &name, b"}"].concat();
            filled.text = replaced(&filled.text, &whole, &text);
            filled.code = replaced(&filled.code, &whole, &code);
        }
    }

    /// Follows the objects of `system:name`. An object without a property gives its name.
    fn find(&self, mut object: O::Object, path: &[u8]) -> Property<O::Object> {
        let mut names = Vec::new();
        split(path, b':', true, |name| names.push(name.to_vec()));
        if names.is_empty() {
            return self.objects.property(object, path);
        }
        for name in names {
            match self.objects.property(object, &name) {
                Property::Object(other) => object = other,
                property => return property,
            }
        }
        self.objects.property(object, b"name")
    }

    /// The text to show, and the one to compute.
    fn write(&self, property: Property<O::Object>) -> (Vec<u8>, Vec<u8>) {
        let same = |text: String| (text.clone().into_bytes(), text.into_bytes());
        match property {
            Property::None | Property::Object(_) => Default::default(),
            Property::Text(text) | Property::Path(text) => {
                let inside = text.iter().copied().filter(|byte| *byte != b'"');
                let mut code = vec![b'"'];
                code.extend(inside);
                code.push(b'"');
                (text, code)
            }
            Property::Integer(number) => same(number.to_string()),
            Property::Number(number) => same(fixed(number)),
            Property::Bool(true) => (self.objects.word(Word::Yes), b"1".to_vec()),
            Property::Bool(false) => (self.objects.word(Word::No), b"0".to_vec()),
        }
    }
}

/// `None` if the value is also a text.
fn only_number(value: &expression::Value) -> Option<f64> {
    value.number.filter(|_| value.text.is_none())
}

fn only_text(value: expression::Value) -> Option<Vec<u8>> {
    value.text.filter(|_| value.number.is_none())
}

/// What is between each `start` and the next `}`.
fn names(text: &[u8], start: &[u8]) -> Vec<Vec<u8>> {
    let mut names = Vec::new();
    extract(text, start, b"}", false, |name| names.push(name.to_vec()));
    names
}

fn replaced(text: &[u8], what: &[u8], with: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(text.len());
    replace(text, what, with, |piece| out.extend(piece));
    out
}

/// A component with values to show. The others find it by its name.
pub struct Named<'a> {
    pub name: &'a [u8],
    pub expressions: Vec<&'a [u8]>,
}

/// The order in which the components get their values: the ones that the expressions of another one name go first.
pub fn order(items: &[Named]) -> Vec<usize> {
    fn visit(items: &[Named], name: &[u8], seen: &mut [bool], order: &mut Vec<usize>) {
        let Some(index) = (0..items.len()).find(|&i| !seen[i] && items[i].name == name) else {
            return;
        };
        seen[index] = true;
        for expression in &items[index].expressions {
            let mut names = Vec::new();
            extract(expression, b"{", b":", false, |name| {
                names.push(name.to_vec())
            });
            // Only the first one of each expression
            let first = names.iter().find(|name| {
                !matches!(&name[..], b"system" | b"game" | b"collection" | b"grid")
                    && items.iter().any(|item| item.name == &name[..])
            });
            if let Some(name) = first {
                visit(items, name, seen, order);
            }
        }
        order.push(index);
    }

    let mut order = Vec::with_capacity(items.len());
    let mut seen = vec![false; items.len()];
    for item in items {
        visit(items, item.name, &mut seen, &mut order);
    }
    order
}

/// A property of an object of C++ (`BindableProperty`), with the conversions of `BindingManager.cpp`.
#[derive(Clone, Debug, PartialEq)]
pub enum StoredValue {
    Text(Vec<u8>, bool),
    Integer(i32),
    Number(f64),
    Bool(bool),
    Bindable,
    Null,
}

impl StoredValue {
    pub fn is_string(&self) -> bool {
        matches!(self, StoredValue::Text(..))
    }

    /// `BindableProperty::toString`.
    pub fn to_text(&self) -> Vec<u8> {
        match self {
            StoredValue::Text(text, _) => text.clone(),
            StoredValue::Integer(value) => value.to_string().into_bytes(),
            StoredValue::Number(value) => fixed(*value).into_bytes(),
            StoredValue::Bool(true) => b"true".to_vec(),
            StoredValue::Bool(false) => b"false".to_vec(),
            StoredValue::Bindable | StoredValue::Null => Vec::new(),
        }
    }

    /// `BindableProperty::toBoolean`: the first letter of a text, as `Utils::String::toBoolean` did.
    pub fn to_boolean(&self) -> bool {
        match self {
            StoredValue::Text(text, _) => text
                .first()
                .is_some_and(|byte| matches!(byte, b'1' | b't' | b'T' | b'y' | b'Y')),
            StoredValue::Integer(value) => *value != 0,
            StoredValue::Number(value) => *value != 0.0,
            StoredValue::Bool(value) => *value,
            StoredValue::Bindable | StoredValue::Null => false,
        }
    }

    /// `BindableProperty::toInteger`.
    pub fn to_integer(&self) -> i32 {
        match self {
            StoredValue::Text(text, _) => numbers::to_integer(text),
            StoredValue::Integer(value) => *value,
            StoredValue::Bool(value) => i32::from(*value),
            StoredValue::Number(value) => *value as i32,
            StoredValue::Bindable | StoredValue::Null => 0,
        }
    }

    /// `BindableProperty::toFloat`, which returns an `int` in C++ and therefore keeps its truncation.
    pub fn to_float_integer(&self) -> i32 {
        match self {
            StoredValue::Text(text, _) => numbers::to_float(text) as i32,
            StoredValue::Integer(value) => (*value as f32) as i32,
            StoredValue::Bool(value) => i32::from(*value),
            StoredValue::Number(value) => *value as i32,
            StoredValue::Bindable | StoredValue::Null => 0,
        }
    }
}

/// What the properties of a `GridTemplateBinding` answer, before it falls back to its component.
#[derive(Clone, Debug, PartialEq)]
pub enum TemplateProperty {
    Label(Vec<u8>),
    Number(f32),
}

/// `GridTemplateBinding::getProperty`: the label, and the height and width ratios of the grid cells.
pub fn grid_template_property(
    name: &[u8],
    label: &[u8],
    width: f32,
    height: f32,
) -> Option<TemplateProperty> {
    match name {
        b"label" => Some(TemplateProperty::Label(label.to_vec())),
        b"h" => Some(TemplateProperty::Number(if width != 0.0 {
            height / width
        } else {
            1.0
        })),
        b"y" => Some(TemplateProperty::Number(if height != 0.0 {
            width / height
        } else {
            1.0
        })),
        _ => None,
    }
}

/// The kind of value that `updateProperty` computes, from a `ThemeElement::Property::PropertyType`:
/// None for the positions, pairs and rects, which cannot depend on what is shown.
pub fn property_kind(property_type: i32) -> Option<Kind> {
    match property_type {
        0 => Some(Kind::Text),    // String
        1 => Some(Kind::Integer), // Int
        2 => Some(Kind::Number),  // Float
        3 => Some(Kind::Bool),    // Bool
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_ones_that_are_named_go_first() {
        let order = |items: &[(&str, &[&str])]| {
            let items: Vec<Named> = items
                .iter()
                .map(|(name, expressions)| Named {
                    name: name.as_bytes(),
                    expressions: expressions.iter().map(|text| text.as_bytes()).collect(),
                })
                .collect();
            super::order(&items)
        };
        assert_eq!(
            order(&[("a", &["{b:w} + 1"]), ("b", &["{game:name}"])]),
            [1, 0]
        );
        assert_eq!(
            order(&[("a", &["{b:w}"]), ("b", &["{c:w}"]), ("c", &[])]),
            [2, 1, 0]
        );
        // In a circle, and twice the same name
        assert_eq!(order(&[("a", &["{b:w}"]), ("b", &["{a:w}"])]), [1, 0]);
        assert_eq!(
            order(&[("a", &[]), ("b", &[]), ("a", &["{b:w}"])]),
            [0, 1, 2]
        );
        assert_eq!(
            order(&[("game", &[]), ("a", &["{game:w} {b:w}"]), ("b", &[])]),
            [0, 2, 1]
        );
    }

    #[derive(Clone, Copy)]
    enum Object {
        Game,
        System,
        Es,
        Settings,
    }

    struct Es;

    impl Objects for Es {
        type Object = Object;

        fn kind(&self, object: Object) -> Vec<u8> {
            match object {
                Object::Game => &b"game"[..],
                Object::System => b"system",
                Object::Es => b"global",
                Object::Settings => b"settings",
            }
            .to_vec()
        }

        fn parent(&self, object: Object) -> Option<Object> {
            matches!(object, Object::Game).then_some(Object::System)
        }

        fn property(&self, object: Object, name: &[u8]) -> Property<Object> {
            match (object, name) {
                (Object::Game, b"name") => Property::Text(b"The \"Game\"".to_vec()),
                (Object::Game, b"image") => Property::Path(b"".to_vec()),
                (Object::Game, b"favorite") => Property::Bool(true),
                (Object::Game, b"players") => Property::Integer(0),
                (Object::Game, b"rating") => Property::Number(0.5),
                (Object::Game, b"system") => Property::Object(Object::System),
                (Object::System, b"name") => Property::Text(b"snes".to_vec()),
                (Object::Es, b"clock") => Property::Bool(false),
                _ => Property::None,
            }
        }

        fn word(&self, word: Word) -> Vec<u8> {
            format!("{word:?}").into_bytes()
        }

        fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
            (name == b"upper").then(|| arguments[0].to_ascii_uppercase())
        }
    }

    fn binder(shown: Option<Object>, fills_blanks: bool) -> Binder<'static, Es> {
        Binder {
            objects: &Es,
            shown,
            common: [Object::Es, Object::Settings],
            fills_blanks,
        }
    }

    fn text(text: &str) -> Value {
        Value::Text(text.as_bytes().to_vec())
    }

    #[test]
    fn values() {
        let binder = binder(Some(Object::Game), false);
        for (expression, kind, expected) in [
            ("{game:name}", Kind::Text, text("The \"Game\"")),
            ("{game:name} + \"!\"", Kind::Text, text("The Game!")),
            ("{game:name}!", Kind::Text, text("The \"Game\"!")),
            ("{game:system}", Kind::Text, text("snes")),
            ("{game:system:name}", Kind::Text, text("snes")),
            ("upper({binding:name})", Kind::Text, text("SNES")),
            ("{game:players} + 2", Kind::Text, text("2")),
            ("{game:players} + 2", Kind::Integer, Value::Integer(2)),
            (
                "{game:favorite} ? 4294967295 : 0",
                Kind::Integer,
                Value::Integer(-1),
            ),
            ("{game:rating} * 3", Kind::Number, Value::Number(1.5)),
            ("{game:rating}", Kind::Number, Value::Number(0.5)),
            ("{game:favorite}", Kind::Bool, Value::Bool(true)),
            ("!{game:favorite}", Kind::Bool, Value::Bool(false)),
            ("{game:rating} > 0.2", Kind::Bool, Value::Bool(true)),
            ("{global:clock}", Kind::Text, text("No")),
            ("{game:nothing}", Kind::Text, text("")),
        ] {
            let (value, _) = binder.value(b"x", kind, expression.as_bytes());
            assert_eq!(value, expected, "{expression}");
        }
        let (_, error) = binder.value(b"x", Kind::Text, b"{game:name}!");
        assert!(error.is_some_and(|error| error.ends_with(b" : \"The Game\"!")));
    }

    #[test]
    fn blanks_and_nothing() {
        let with_words = binder(Some(Object::Game), true);
        let shown = |expression: &str| {
            with_words
                .value(b"text", Kind::Text, expression.as_bytes())
                .0
        };
        assert_eq!(shown("{game:nothing}"), text("Unknown"));
        assert_eq!(shown("{game:players}"), text("None"));
        assert_eq!(shown("{game:image}"), text(""));

        let nothing = binder(None, false);
        let (value, error) = nothing.value(b"text", Kind::Text, b"a {game:name} {b}");
        assert_eq!((value, error), (text("a  {b}"), None));
        assert!(!nothing.is_enabled(b"1"));
    }

    #[test]
    fn conditions_and_texts() {
        let binder = binder(Some(Object::Game), false);
        assert!(binder.is_enabled(b"{game:favorite}"));
        assert!(!binder.is_enabled(b"{game:name}"));
        assert_eq!(binder.text(b"{game:rating}"), Ok(b"0.500000".to_vec()));
        assert_eq!(binder.text(b"{system:name}"), Ok(b"snes".to_vec()));
        assert!(binder.text(b"oops").is_err());
    }
    #[test]
    fn stored_property_conversions() {
        let text = |value: &[u8]| StoredValue::Text(value.to_vec(), false);
        assert!(text(b"12").to_boolean());
        assert!(text(b"true").to_boolean());
        assert!(text(b"Yes").to_boolean());
        assert!(!text(b"").to_boolean());
        assert!(!text(b"0").to_boolean());
        assert!(StoredValue::Integer(-2).to_boolean());
        assert!(!StoredValue::Integer(0).to_boolean());
        assert!(StoredValue::Number(0.5).to_boolean());
        assert!(!StoredValue::Number(0.0).to_boolean());
        assert!(StoredValue::Bool(true).to_boolean());
        assert!(!StoredValue::Null.to_boolean());
        assert!(!StoredValue::Bindable.to_boolean());

        assert_eq!(text(b" -12").to_integer(), -12);
        assert_eq!(text(b" -12x").to_integer(), 0);
        assert_eq!(StoredValue::Bool(true).to_integer(), 1);
        assert_eq!(StoredValue::Number(-2.9).to_integer(), -2);
        assert_eq!(StoredValue::Null.to_integer(), 0);

        assert_eq!(text(b"1.75").to_float_integer(), 1);
        assert_eq!(StoredValue::Number(-2.9).to_float_integer(), -2);
        assert_eq!(StoredValue::Integer(42).to_float_integer(), 42);
        assert_eq!(StoredValue::Bool(true).to_float_integer(), 1);

        assert_eq!(text(b"x").to_text(), b"x");
        assert_eq!(StoredValue::Integer(-3).to_text(), b"-3");
        assert_eq!(StoredValue::Number(0.5).to_text(), b"0.500000");
        assert_eq!(StoredValue::Number(f64::NAN).to_text(), b"nan");
        assert_eq!(StoredValue::Bool(true).to_text(), b"true");
        assert_eq!(StoredValue::Bool(false).to_text(), b"false");
        assert_eq!(StoredValue::Null.to_text(), b"");
        assert!(text(b"").is_string() && !StoredValue::Integer(1).is_string());
    }

    #[test]
    fn template_ratios_and_kinds() {
        assert_eq!(
            grid_template_property(b"label", b"Tile", 10.0, 20.0),
            Some(TemplateProperty::Label(b"Tile".to_vec()))
        );
        assert_eq!(
            grid_template_property(b"h", b"", 10.0, 20.0),
            Some(TemplateProperty::Number(2.0))
        );
        assert_eq!(
            grid_template_property(b"y", b"", 10.0, 20.0),
            Some(TemplateProperty::Number(0.5))
        );
        assert_eq!(
            grid_template_property(b"h", b"", 0.0, 20.0),
            Some(TemplateProperty::Number(1.0))
        );
        assert_eq!(
            grid_template_property(b"y", b"", 10.0, 0.0),
            Some(TemplateProperty::Number(1.0))
        );
        assert_eq!(grid_template_property(b"other", b"", 10.0, 20.0), None);
        assert_eq!(property_kind(0), Some(Kind::Text));
        assert_eq!(property_kind(1), Some(Kind::Integer));
        assert_eq!(property_kind(2), Some(Kind::Number));
        assert_eq!(property_kind(3), Some(Kind::Bool));
        assert_eq!(property_kind(4), None);
    }
}
