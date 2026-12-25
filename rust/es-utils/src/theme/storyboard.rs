//! What moves in an element, when something happens.

use super::node::Node;
use super::value::{self, Kind, Value};
use super::{names, Level, Reader};
use crate::case;
use crate::numbers::to_integer;
use crate::text::starts_with;

#[derive(Clone, Debug)]
pub struct Storyboard {
    pub event: Vec<u8>,
    /// 0: forever.
    pub repeat: i32,
    pub repeat_at: i32,
    pub animations: Vec<Animation>,
}

/// The same numbers are in `ThemeAnimation::EasingMode`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Easing {
    Linear,
    In,
    InCubic,
    InQuint,
    Out,
    OutCubic,
    OutQuint,
    InOut,
    Bump,
}

impl Easing {
    pub fn from_number(number: u8) -> Self {
        [
            Easing::In,
            Easing::InCubic,
            Easing::InQuint,
            Easing::Out,
            Easing::OutCubic,
            Easing::OutQuint,
            Easing::InOut,
            Easing::Bump,
        ]
        .into_iter()
        .find(|easing| *easing as u8 == number)
        .unwrap_or(Easing::Linear)
    }
}

/// Without a value, it is the one that the element has.
#[derive(Clone, Debug)]
pub struct Animation {
    /// `None` for a sound, whose path is in `to`.
    pub kind: Option<Kind>,
    pub property: Vec<u8>,
    pub from: Option<Value>,
    pub to: Option<Value>,
    pub begin: i32,
    pub duration: i32,
    pub repeat: i32,
    pub auto_reverse: bool,
    pub easing: Easing,
    pub enabled: bool,
    pub enabled_if: Vec<u8>,
}

impl Animation {
    fn new(kind: Option<Kind>, property: &[u8]) -> Self {
        Animation {
            kind,
            property: property.to_vec(),
            from: None,
            to: None,
            begin: 0,
            duration: 0,
            repeat: 1,
            auto_reverse: false,
            easing: Easing::Linear,
            enabled: true,
            enabled_if: Vec::new(),
        }
    }

    /// The attributes that a sound also has. False if it is not one of them.
    fn set_time(&mut self, name: &[u8], value: &[u8]) -> bool {
        match name {
            b"begin" => self.begin = to_integer(value),
            b"duration" => self.duration = to_integer(value),
            b"repeat" => self.repeat = repeat(value).unwrap_or(self.repeat),
            b"autoreverse" | b"autoReverse" => self.auto_reverse = is_true(value),
            _ => return false,
        }
        true
    }

    fn set(&mut self, name: &[u8], value: &[u8]) {
        match name {
            b"enabled" => {
                self.enabled = is_true(value);
                if super::is_binding(value) {
                    self.enabled_if = value.to_vec();
                }
            }
            b"mode" | b"easingMode" => self.easing = easing(&case::lower(value)),
            _ => _ = self.set_time(name, value),
        }
    }
}

fn is_true(value: &[u8]) -> bool {
    matches!(value, b"true" | b"1")
}

fn repeat(value: &[u8]) -> Option<i32> {
    match value {
        b"" | b"none" => None,
        b"forever" | b"infinite" => Some(0),
        _ => Some(to_integer(value)),
    }
}

fn easing(mode: &[u8]) -> Easing {
    match mode {
        b"easein" => Easing::In,
        b"easeincubic" => Easing::InCubic,
        b"easeinquint" => Easing::InQuint,
        b"easeout" => Easing::Out,
        b"easeoutcubic" => Easing::OutCubic,
        b"easeoutquint" => Easing::OutQuint,
        b"easeinout" => Easing::InOut,
        b"bump" => Easing::Bump,
        _ => Easing::Linear,
    }
}

impl Reader<'_> {
    /// Without animations, it is of no use.
    pub(super) fn storyboard(&self, node: Node, properties: names::Properties) -> Storyboard {
        let mut storyboard = Storyboard {
            event: self.fill(node.attribute("event")),
            repeat: repeat(&self.fill(node.attribute("repeat"))).unwrap_or(1),
            repeat_at: 0,
            animations: Vec::new(),
        };
        let mut start = self.fill(node.attribute("repeatAt"));
        if start.is_empty() {
            start = self.fill(node.attribute("repeatat"));
        }
        if !start.is_empty() {
            storyboard.repeat = 0;
            storyboard.repeat_at = to_integer(&start);
        }

        let animations = node.children("animation");
        let animations = animations.filter_map(|node| self.animation(node, properties));
        storyboard.animations.extend(animations);
        let sounds = node.children("sound");
        let sounds = sounds.filter_map(|node| self.sound(node));
        storyboard.animations.extend(sounds);
        storyboard
    }

    fn animation(&self, node: Node, properties: names::Properties) -> Option<Animation> {
        let property = node.attribute("property");
        if property.is_empty() {
            return None;
        }
        let kind = match names::kind(properties, property) {
            Some(kind) => kind,
            None if starts_with(property, b"shader.") => Kind::Float,
            None => {
                let parts = [b"Unknown storyboard property type \"", property, b"\""];
                self.host.log(Level::Warning, &parts.concat());
                return None;
            }
        };
        let read = |name| {
            let text = self.fill(node.get(name)?);
            let text = match kind {
                Kind::Path => self.resolve(&text),
                _ => text,
            };
            Some(value::read(kind, &text, self.host))
        };

        let mut animation = Animation::new(Some(kind), property);
        animation.from = read("from");
        animation.to = read("to");
        for (name, value) in node.attributes() {
            animation.set(name, value);
        }
        Some(animation)
    }

    /// A file that is not there is ignored.
    fn sound(&self, node: Node) -> Option<Animation> {
        let path = self.fill(node.attribute("path"));
        if path.is_empty() {
            return None;
        }
        let path = self.resolve(&path);
        if !self.host.has_file(&path) {
            return None;
        }

        let mut sound = Animation::new(None, b"sound");
        sound.to = Some(path[..].into());
        for (name, value) in node.attributes() {
            match name {
                b"at" => sound.begin = to_integer(value),
                _ => _ = sound.set_time(name, value),
            }
        }
        Some(sound)
    }
}
