//! What a component keeps between two frames: where it is, what the themes asked for, and how it is shown.

use crate::component::{change, in_parent, inside, property, seen_opacity};
use crate::component::{Area, Change, Pair, Place, Space, Value};
use crate::geometry::Transform;

#[derive(Clone, Debug)]
#[repr(C)]
pub struct State {
    pub place: Place,
    /// The place and the size as parts of the parent, as the themes write them.
    pub bounds: Area,
    /// Out of date while `is_moved`.
    pub transform: Transform,
    pub default_z_index: f32,
    /// The opacity of what it is in.
    pub ambient_opacity: u8,
    pub is_showing: bool,
    pub is_moved: bool,
    /// Whether the order of the children has changed.
    pub is_to_sort: bool,
    pub is_under_mouse: bool,
    pub clips_children: bool,
}

impl Default for State {
    fn default() -> Self {
        Self {
            place: Place {
                position: [0.0; 3],
                origin: [0.0; 2],
                rotation_origin: [0.5; 2],
                size: [0.0; 2],
                scale_origin: [0.5; 2],
                screen_offset: [0.0; 2],
                padding: [0.0; 4],
                clip: [0.0; 4],
                rotation: 0.0,
                scale: 1.0,
                z_index: 0.0,
                opacity: 255,
                is_visible: true,
            },
            bounds: [0.0; 4],
            transform: Transform::IDENTITY,
            default_z_index: 0.0,
            ambient_opacity: 255,
            is_showing: false,
            is_moved: true,
            is_to_sort: false,
            is_under_mouse: false,
            clips_children: false,
        }
    }
}

impl State {
    /// `turned`: the size that the origin of the rotation is a part of.
    pub fn update_transform(&mut self, turned: Pair) {
        self.is_moved = false;
        self.transform = self.place.transform(turned);
    }

    pub fn seen_opacity(&self) -> u8 {
        seen_opacity(self.place.opacity, self.ambient_opacity)
    }

    /// Where the parent puts a component that has its place in it: `parent` is its inside.
    pub fn in_parent(&self, parent: Area) -> Area {
        in_parent(self.bounds, parent)
    }

    /// Where its children can be. `size` is not always the one of the component.
    pub fn inside(&self, size: Pair) -> Area {
        inside(size, self.place.padding)
    }

    pub fn property(&self, name: &[u8], space: &Space) -> Option<Value> {
        property(name, &self.place, space)
    }

    /// What a property changes. Only the bounds are changed here.
    pub fn change(&mut self, name: &[u8], value: Value, space: &Space) -> Option<Change> {
        change(name, value, &self.place, space, &mut self.bounds)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SPACE: Space = Space {
        parent: [10.0, 0.0, 200.0, 100.0],
        screen: [1280.0, 720.0],
    };

    #[test]
    fn a_new_component_changes_nothing() {
        let mut state = State::default();
        assert!(state.is_moved && state.place.is_visible && !state.is_showing);
        assert_eq!(state.seen_opacity(), 255);
        state.update_transform([0.0; 2]);
        assert_eq!(state.transform.apply([3.0, 4.0, 0.0]), [3.0, 4.0, 0.0]);
        assert!(!state.is_moved);
    }

    #[test]
    fn a_property_keeps_its_bounds() {
        let mut state = State::default();
        let size = state.change(b"size", Value::Pair([0.5, 0.25]), &SPACE);
        assert_eq!(size, Some(Change::Size([100.0, 25.0])));
        assert_eq!(state.place.size, [0.0; 2]);
        // The parent grows
        assert_eq!(
            state.in_parent([0.0, 0.0, 400.0, 100.0]),
            [0.0, 0.0, 200.0, 25.0]
        );
    }

    #[test]
    fn in_something_half_seen() {
        let mut state = State {
            ambient_opacity: 128,
            ..State::default()
        };
        assert_eq!(state.seen_opacity(), 128);
        state.place.opacity = 0;
        assert_eq!(state.seen_opacity(), 0);
    }
}
