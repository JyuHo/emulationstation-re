//! The base of all that is on the screen: where a component is, how it is turned and seen, and the properties that
//! the themes and their animations read and change.

use crate::geometry::{Transform, Vector};

pub type Pair = [f32; 2];
/// x, y, width and height, or left, top, right and bottom for a padding.
pub type Area = [f32; 4];

/// The state of a component. The origins are parts of the size: 0.5 is the middle.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Place {
    pub position: Vector,
    pub origin: Pair,
    pub rotation_origin: Pair,
    pub size: Pair,
    pub scale_origin: Pair,
    /// A move that does not count as a new position.
    pub screen_offset: Pair,
    pub padding: Area,
    pub clip: Area,
    /// In radians.
    pub rotation: f32,
    pub scale: f32,
    pub z_index: f32,
    pub opacity: u8,
    pub is_visible: bool,
}

impl Place {
    /// `turned`: the size that `rotation_origin` is a part of. It is not always the one of the component.
    pub fn transform(&self, turned: Pair) -> Transform {
        const NOWHERE: Pair = [0.0; 2];
        const IDENTITY: Transform = Transform([
            1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0,
        ]);
        let mut transform = IDENTITY;
        let go = |transform: &mut Transform, [x, y]: Pair| transform.translate([x, y, 0.0]);

        transform.translate(self.position);
        if self.screen_offset != NOWHERE {
            go(&mut transform, self.screen_offset);
        }
        if self.scale != 1.0 {
            let center = both(|i| self.size[i] * self.scale_origin[i]);
            go(&mut transform, center);
            transform.scale([self.scale; 3]);
            go(&mut transform, center.map(|value| -value));
        }
        if self.rotation != 0.0 {
            let center = both(|i| (self.origin[i] - self.rotation_origin[i]) * turned[i]);
            go(&mut transform, center.map(|value| -value));
            transform.rotate_z(self.rotation);
            go(&mut transform, center);
        }
        go(&mut transform, both(|i| -(self.origin[i] * self.size[i])));
        transform
    }
}

fn both(value: impl Fn(usize) -> f32) -> Pair {
    std::array::from_fn(value)
}

/// Where the children of a component can be, from its own corner.
pub fn inside(size: Pair, [left, top, right, bottom]: Area) -> Area {
    [left, top, size[0] - left - right, size[1] - top - bottom]
}

/// The place of a child whose `bounds` are parts of the area of its parent.
pub fn in_parent(bounds: Area, parent: Area) -> Area {
    let [x, y, width, height] = parent;
    [
        bounds[0] * width + x,
        bounds[1] * height + y,
        bounds[2] * width,
        bounds[3] * height,
    ]
}

/// The opacity of a component in a parent that is not fully opaque.
pub fn seen_opacity(own: u8, parent: u8) -> u8 {
    // The result is never above 255
    (u32::from(own) * u32::from(parent) / 255) as u8
}

/// A color with a part of its opacity.
pub fn seen_color(color: u32, opacity: u8) -> u32 {
    (color & 0xFFFF_FF00) | u32::from(seen_opacity(color as u8, opacity))
}

/// The middle of a component that grows from the middle of its place: where its corner is.
pub fn while_growing(corner: Pair, size: Pair, scale: f32) -> Pair {
    both(|i| corner[i] + size[i] / 2.0 - size[i] / 2.0 * scale)
}

/// The speed of a component that appears: fast, then slower. `time` goes from 0 to 1, and the result too.
pub fn appearing(time: f32) -> f32 {
    let left = time - 1.0;
    (left * left * left + 1.0).clamp(0.0, 1.0)
}

/// Between two places.
pub fn between(from: Pair, to: Pair, percent: f32) -> Pair {
    both(|i| from[i] * (1.0 - percent) + to[i] * percent)
}

/// What the properties are parts of.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Space {
    /// The inside of the parent, or the screen without one.
    pub parent: Area,
    pub screen: Pair,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Value {
    Number(f64),
    Pair(Pair),
    Area(Area),
    Bool(bool),
}

/// What a property changes, in pixels.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Change {
    Position(Pair),
    Size(Pair),
    Origin(Pair),
    RotationOrigin(Pair),
    ScaleOrigin(Pair),
    ScreenOffset(Pair),
    /// In degrees.
    Rotation(f32),
    ZIndex(f32),
    Scale(f32),
    Opacity(u8),
    Clip(Area),
    Padding(Area),
    Visible(bool),
}

/// Whether the property of a component that scrolls is the one of its container.
pub fn is_of_container(name: &[u8]) -> bool {
    matches!(
        name,
        b"pos" | b"x" | b"y" | b"size" | b"w" | b"h" | b"offset" | b"offsetX" | b"offsetY"
    )
}

/// The property `name`, as the themes write it.
pub fn property(name: &[u8], place: &Place, space: &Space) -> Option<Value> {
    let [left, top, width, height] = space.parent;
    let screen = space.screen;
    let number = |value: f32| Value::Number(f64::from(value));
    let position = [
        (place.position[0] - left) / width,
        (place.position[1] - top) / height,
    ];
    let size = [place.size[0] / width, place.size[1] / height];
    let offset = both(|i| place.screen_offset[i] / screen[i]);

    Some(match name {
        b"pos" => Value::Pair(position),
        b"x" => number(position[0]),
        b"y" => number(position[1]),
        b"size" => Value::Pair(size),
        b"w" => number(size[0]),
        b"h" => number(size[1]),
        b"offset" => Value::Pair(offset),
        b"offsetX" => number(offset[0]),
        b"offsetY" => number(offset[1]),
        b"origin" => Value::Pair(place.origin),
        b"rotationOrigin" => Value::Pair(place.rotation_origin),
        b"scaleOrigin" => Value::Pair(place.scale_origin),
        b"rotation" => number(degrees(place.rotation)),
        b"zIndex" => number(place.z_index),
        b"scale" => number(place.scale),
        b"opacity" => number(f32::from(place.opacity) / 255.0),
        b"padding" => Value::Area(place.padding),
        b"clipRect" => Value::Area(std::array::from_fn(|i| place.clip[i] / screen[i % 2])),
        b"visible" => Value::Bool(place.is_visible),
        _ => return None,
    })
}

pub fn degrees(radians: f32) -> f32 {
    (f64::from(radians) * (180.0 / std::f64::consts::PI)) as f32
}

/// What the property `name` changes when it gets this value. `bounds` keeps the parts of the parent that the place
/// and the size are.
pub fn change(
    name: &[u8],
    value: Value,
    place: &Place,
    space: &Space,
    bounds: &mut Area,
) -> Option<Change> {
    let [left, top, width, height] = space.parent;
    let screen = space.screen;
    let [x, y, _] = place.position;

    Some(match value {
        Value::Pair(pair) => match name {
            b"pos" => {
                bounds[..2].copy_from_slice(&pair);
                Change::Position([left + pair[0] * width, top + pair[1] * height])
            }
            b"size" => {
                bounds[2..].copy_from_slice(&pair);
                Change::Size([pair[0] * width, pair[1] * height])
            }
            b"origin" => Change::Origin(pair),
            b"rotationOrigin" => Change::RotationOrigin(pair),
            b"scaleOrigin" => Change::ScaleOrigin(pair),
            b"offset" => Change::ScreenOffset(both(|i| pair[i] * screen[i])),
            _ => return None,
        },
        Value::Number(number) => {
            // The numbers have more decimals than the places
            let part =
                |start: f32, length: f32| (f64::from(start) + number * f64::from(length)) as f32;
            let single = number as f32;
            match name {
                b"x" => {
                    bounds[0] = single;
                    Change::Position([part(left, width), y])
                }
                b"y" => {
                    bounds[1] = single;
                    Change::Position([x, part(top, height)])
                }
                b"w" => {
                    bounds[2] = single;
                    Change::Size([part(0.0, width), place.size[1]])
                }
                b"h" => {
                    bounds[3] = single;
                    Change::Size([place.size[0], part(0.0, height)])
                }
                b"offsetX" => Change::ScreenOffset([part(0.0, screen[0]), place.screen_offset[1]]),
                b"offsetY" => Change::ScreenOffset([place.screen_offset[0], part(0.0, screen[1])]),
                b"rotation" => Change::Rotation(single),
                b"zIndex" => Change::ZIndex(single),
                b"scale" => Change::Scale(single),
                // Out of 0 to 1, it starts again from the other side, as a byte does
                b"opacity" => Change::Opacity((number * 255.0) as i32 as u8),
                _ => return None,
            }
        }
        Value::Area(area) => match name {
            b"clipRect" => Change::Clip(std::array::from_fn(|i| area[i] * screen[i % 2])),
            b"padding" => Change::Padding(area),
            _ => return None,
        },
        Value::Bool(is_true) => match name {
            b"visible" => Change::Visible(is_true),
            _ => return None,
        },
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    const PLACE: Place = Place {
        position: [100.0, 50.0, 0.0],
        origin: [0.5; 2],
        rotation_origin: [0.5; 2],
        size: [40.0, 20.0],
        scale_origin: [0.5; 2],
        screen_offset: [0.0; 2],
        padding: [0.0; 4],
        clip: [0.0; 4],
        rotation: 0.0,
        scale: 1.0,
        z_index: 0.0,
        opacity: 255,
        is_visible: true,
    };
    const SPACE: Space = Space {
        parent: [10.0, 0.0, 200.0, 100.0],
        screen: [1280.0, 720.0],
    };

    #[test]
    fn corners() {
        let corner = |place: Place| place.transform(place.size).apply([0.0; 3]);
        assert_eq!(corner(PLACE), [80.0, 40.0, 0.0]);
        // Twice as large: the origin counts twice too
        let large = Place {
            scale: 2.0,
            ..PLACE
        };
        assert_eq!(corner(large), [40.0, 20.0, 0.0]);
        let moved = Place {
            screen_offset: [5.0, -5.0],
            ..PLACE
        };
        assert_eq!(corner(moved), [85.0, 35.0, 0.0]);
        // A quarter of a turn around its middle
        let turned = Place {
            rotation: std::f32::consts::FRAC_PI_2,
            ..PLACE
        };
        let [x, y, _] = corner(turned);
        assert!(
            (x - 110.0).abs() < 0.001 && (y - 30.0).abs() < 0.001,
            "{x} {y}"
        );
    }

    #[test]
    fn properties_come_back() {
        let mut bounds = [0.0; 4];
        let changed = change(b"x", Value::Number(0.25), &PLACE, &SPACE, &mut bounds);
        assert_eq!(changed, Some(Change::Position([60.0, 50.0])));
        assert_eq!(bounds, [0.25, 0.0, 0.0, 0.0]);
        let place = Place {
            position: [60.0, 50.0, 0.0],
            ..PLACE
        };
        assert_eq!(property(b"x", &place, &SPACE), Some(Value::Number(0.25)));
        assert_eq!(
            in_parent([0.25, 0.5, 0.2, 0.2], SPACE.parent),
            [60.0, 50.0, 40.0, 20.0]
        );
    }

    #[test]
    fn a_property_needs_its_kind() {
        let mut bounds = [0.0; 4];
        let mut set = |name: &[u8], value| change(name, value, &PLACE, &SPACE, &mut bounds);
        assert_eq!(set(b"pos", Value::Number(1.0)), None);
        assert_eq!(set(b"x", Value::Pair([1.0; 2])), None);
        assert_eq!(set(b"color", Value::Number(1.0)), None);
        assert_eq!(
            set(b"opacity", Value::Number(0.5)),
            Some(Change::Opacity(127))
        );
        assert_eq!(
            set(b"visible", Value::Bool(false)),
            Some(Change::Visible(false))
        );
    }

    #[test]
    fn growth() {
        assert_eq!((appearing(0.0), appearing(1.0)), (0.0, 1.0));
        assert_eq!(while_growing([10.0, 10.0], [40.0, 20.0], 0.0), [30.0, 20.0]);
        assert_eq!(while_growing([10.0, 10.0], [40.0, 20.0], 1.0), [10.0, 10.0]);
        assert_eq!(seen_opacity(255, 128), 128);
        assert_eq!(seen_opacity(100, 100), 39);
    }
}
