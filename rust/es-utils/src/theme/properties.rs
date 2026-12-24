//! The properties of an element.

use super::names;
use super::value::Value;
use std::borrow::Cow;

type Name = Cow<'static, [u8]>;

/// A list, because an element has few properties, and all the themes stay in memory.
#[derive(Clone, Debug, Default)]
pub struct Properties(Vec<(Name, Value)>);

impl Properties {
    fn position(&self, name: &[u8]) -> Option<usize> {
        self.0.iter().position(|(known, _)| **known == *name)
    }

    pub fn get(&self, name: &[u8]) -> Option<&Value> {
        self.position(name).map(|at| &self.0[at].1)
    }

    pub fn insert(&mut self, name: &[u8], value: Value) {
        match self.position(name) {
            Some(at) => self.0[at].1 = value,
            None => self.0.push((names::known(name), value)),
        }
    }

    pub fn remove(&mut self, name: &[u8]) {
        if let Some(at) = self.position(name) {
            self.0.swap_remove(at);
        }
    }

    pub fn iter(&self) -> impl Iterator<Item = (&[u8], &Value)> {
        self.0.iter().map(|(name, value)| (&**name, value))
    }

    pub fn is_empty(&self) -> bool {
        self.0.is_empty()
    }

    /// Gives back the memory that is not used.
    pub fn shrink(&mut self) {
        self.0.shrink_to_fit();
    }
}
