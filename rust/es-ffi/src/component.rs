//! The base of all that is on the screen.

use crate::text::{Text, Texts};
use es_utils::bindings::{self, Named};
use es_utils::component::{self, Change, Pair, Value};

#[repr(u8)]
#[derive(Clone, Copy)]
pub enum ValueKind {
    None,
    Number,
    Pair,
    Area,
    Bool,
}

/// `EsComponentValue` of `es_rust.h`.
#[repr(C)]
pub struct ComponentValue {
    kind: ValueKind,
    is_true: bool,
    numbers: [f32; 4],
    number: f64,
}

impl From<Option<Value>> for ComponentValue {
    fn from(value: Option<Value>) -> Self {
        let mut result = ComponentValue {
            kind: ValueKind::None,
            is_true: false,
            numbers: [0.0; 4],
            number: 0.0,
        };
        result.kind = match value {
            None => ValueKind::None,
            Some(Value::Number(number)) => {
                result.number = number;
                ValueKind::Number
            }
            Some(Value::Pair(pair)) => {
                result.numbers[..2].copy_from_slice(&pair);
                ValueKind::Pair
            }
            Some(Value::Area(area)) => {
                result.numbers = area;
                ValueKind::Area
            }
            Some(Value::Bool(is_true)) => {
                result.is_true = is_true;
                ValueKind::Bool
            }
        };
        result
    }
}

impl ComponentValue {
    pub(crate) fn get(&self) -> Option<Value> {
        Some(match self.kind {
            ValueKind::None => return None,
            ValueKind::Number => Value::Number(self.number),
            ValueKind::Pair => Value::Pair([self.numbers[0], self.numbers[1]]),
            ValueKind::Area => Value::Area(self.numbers),
            ValueKind::Bool => Value::Bool(self.is_true),
        })
    }
}

#[repr(u8)]
pub enum ChangeKind {
    None,
    Position,
    Size,
    Origin,
    RotationOrigin,
    ScaleOrigin,
    ScreenOffset,
    Rotation,
    ZIndex,
    Scale,
    Opacity,
    Clip,
    Padding,
    Visible,
}

/// `EsComponentChange` of `es_rust.h`.
#[repr(C)]
pub struct ComponentChange {
    kind: ChangeKind,
    numbers: [f32; 4],
}

impl From<Option<Change>> for ComponentChange {
    fn from(change: Option<Change>) -> Self {
        let pair = |[x, y]: Pair| [x, y, 0.0, 0.0];
        let one = |value: f32| [value, 0.0, 0.0, 0.0];
        let (kind, numbers) = match change {
            None => (ChangeKind::None, one(0.0)),
            Some(Change::Position(place)) => (ChangeKind::Position, pair(place)),
            Some(Change::Size(size)) => (ChangeKind::Size, pair(size)),
            Some(Change::Origin(origin)) => (ChangeKind::Origin, pair(origin)),
            Some(Change::RotationOrigin(origin)) => (ChangeKind::RotationOrigin, pair(origin)),
            Some(Change::ScaleOrigin(origin)) => (ChangeKind::ScaleOrigin, pair(origin)),
            Some(Change::ScreenOffset(offset)) => (ChangeKind::ScreenOffset, pair(offset)),
            Some(Change::Rotation(degrees)) => (ChangeKind::Rotation, one(degrees)),
            Some(Change::ZIndex(index)) => (ChangeKind::ZIndex, one(index)),
            Some(Change::Scale(scale)) => (ChangeKind::Scale, one(scale)),
            Some(Change::Opacity(opacity)) => (ChangeKind::Opacity, one(f32::from(opacity))),
            Some(Change::Clip(area)) => (ChangeKind::Clip, area),
            Some(Change::Padding(area)) => (ChangeKind::Padding, area),
            Some(Change::Visible(seen)) => (ChangeKind::Visible, one(f32::from(u8::from(seen)))),
        };
        Self { kind, numbers }
    }
}

#[no_mangle]
pub extern "C" fn es_component_appearing(time: f32) -> f32 {
    component::appearing(time)
}

/// Where the corner of a component that grows is, on its way between two places.
#[no_mangle]
pub extern "C" fn es_component_growing(
    from: &Pair,
    to: &Pair,
    size: &Pair,
    scale: f32,
    percent: f32,
    out: &mut Pair,
) {
    let corner = |place: &Pair| component::while_growing(*place, *size, scale);
    *out = component::between(corner(from), corner(to), percent);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_component_is_of_container(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    component::is_of_container(unsafe { name.get() })
}

/// `EsNamedComponent` of `es_rust.h`.
#[repr(C)]
pub struct NamedComponent {
    name: Text,
    expressions: Texts,
}

/// The order in which the components get their values: `order` receives the numbers of the `count` items.
///
/// # Safety
/// There are `count` valid items, and room for as many numbers.
#[no_mangle]
pub unsafe extern "C" fn es_binding_order(
    items: *const NamedComponent,
    count: usize,
    order: *mut usize,
) {
    if count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let items = unsafe { std::slice::from_raw_parts(items, count) };
    // SAFETY: guaranteed by the caller
    let order = unsafe { std::slice::from_raw_parts_mut(order, count) };
    let items: Vec<Named> = items
        .iter()
        .map(|item| Named {
            // SAFETY: guaranteed by the caller
            name: unsafe { item.name.get() },
            // SAFETY: guaranteed by the caller
            expressions: unsafe { item.expressions.get() },
        })
        .collect();
    order.copy_from_slice(&bindings::order(&items));
}
