//! Reads the answers of web sites. What is missing, or has the wrong type, gives nothing: a whole path can be followed
//! before looking at the result.

use crate::json::{Json, Value};
use crate::text::until_zero;

#[derive(Clone, Copy)]
pub struct View<'a> {
    json: &'a Json,
    node: Option<usize>,
}

impl<'a> View<'a> {
    /// The value that contains all the others
    pub fn root(json: &'a Json) -> Self {
        let node = Some(0);
        View { json, node }
    }

    pub fn at(json: &'a Json, node: usize) -> Self {
        let node = Some(node);
        View { json, node }
    }

    fn value(self) -> Option<&'a Value> {
        self.node.map(|node| self.json.value(node))
    }

    /// The value of an object with this key
    pub fn get(self, name: &str) -> Self {
        let find = |node| self.json.find(node, name.as_bytes());
        View {
            node: self.node.and_then(find),
            ..self
        }
    }

    /// The key of a value of an object
    pub fn name(self) -> &'a [u8] {
        self.node.map_or(b"", |node| self.json.name(node))
    }

    pub fn exists(self) -> bool {
        self.node.is_some()
    }

    pub fn is_text(self) -> bool {
        matches!(self.value(), Some(Value::Text(_)))
    }

    pub fn is_object(self) -> bool {
        matches!(self.value(), Some(Value::Object(_)))
    }

    pub fn is_array(self) -> bool {
        matches!(self.value(), Some(Value::Array(_)))
    }

    /// An empty text for what is not a text
    pub fn text(self) -> &'a [u8] {
        match self.value() {
            Some(Value::Text(text)) => text,
            _ => b"",
        }
    }

    /// The text of a field, up to its first zero: C++ stops there
    pub fn field(self, name: &str) -> &'a [u8] {
        until_zero(self.get(name).text())
    }

    /// A whole number that the type can hold
    pub fn integer<T: TryFrom<i64>>(self) -> Option<T> {
        match self.value() {
            Some(&Value::Integer(value)) => value.try_into().ok(),
            _ => None,
        }
    }

    #[allow(clippy::cast_precision_loss)] // the caller wants a double
    pub fn number(self) -> Option<f64> {
        match self.value()? {
            Value::Integer(value) => Some(*value as f64),
            Value::Large(value) => Some(*value as f64),
            Value::Float(value) => Some(*value),
            _ => None,
        }
    }

    /// A number without its decimals. Nothing if it is too large.
    #[allow(clippy::cast_possible_truncation)] // the limits are checked
    pub fn whole(self) -> Option<i64> {
        const LIMIT: f64 = 9_223_372_036_854_775_808.0;
        self.integer().or_else(|| {
            let number = self.number()?;
            (-LIMIT..LIMIT).contains(&number).then_some(number as i64)
        })
    }

    pub fn is_true(self) -> bool {
        matches!(self.value(), Some(Value::Bool(true)))
    }

    /// It is there and it says no: what is missing is not false.
    pub fn is_false(self) -> bool {
        matches!(self.value(), Some(Value::Bool(false)))
    }

    /// The values of an array
    pub fn items(self) -> impl ExactSizeIterator<Item = View<'a>> {
        let children: &[usize] = match self.value() {
            Some(Value::Array(children)) => children,
            _ => &[],
        };
        self.views(children)
    }

    /// The values of an object
    pub fn fields(self) -> impl ExactSizeIterator<Item = View<'a>> {
        let children: &[usize] = match self.value() {
            Some(Value::Object(children)) => children,
            _ => &[],
        };
        self.views(children)
    }

    fn views(self, children: &'a [usize]) -> impl ExactSizeIterator<Item = View<'a>> {
        children.iter().map(move |&child| View {
            node: Some(child),
            ..self
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn missing_values() {
        let json = Json::parse(br#"{"a":{"b":[1,"x",true]},"c":300}"#).unwrap();
        let root = View::root(&json);
        let items: Vec<_> = root.get("a").get("b").items().collect();
        assert_eq!(items[0].integer(), Some(1_i32));
        assert_eq!(items[1].text(), b"x");
        assert!(items[2].is_true());
        assert_eq!(root.get("c").integer::<u8>(), None);
        assert_eq!(root.get("x").get("b").items().len(), 0);
        assert_eq!(root.get("c").get("b").text(), b"");
    }

    #[test]
    fn numbers() {
        let json = Json::parse(b"[-2.9,1e300,18446744073709551615,7,\"7\"]").unwrap();
        let numbers: Vec<_> = View::root(&json).items().map(View::whole).collect();
        assert_eq!(numbers, [Some(-2), None, None, Some(7), None]);
    }
}
