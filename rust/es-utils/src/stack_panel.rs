//! Components one after another, in a line or in a column.

use crate::component::Pair;

/// A line or a column that is being filled.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Stack {
    pub size: Pair,
    pub separator: f32,
    pub is_horizontal: bool,
    /// From the end to the start.
    pub is_reversed: bool,
    /// Whether a component has reached the end.
    pub is_full: bool,
    /// Where the next component goes.
    pub next: i32,
}

/// The room of a component in a line.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Room {
    pub width: f32,
    /// Whether the component is cut, or after one that is.
    pub is_last: bool,
}

/// A component whose size is known.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Item {
    pub size: Pair,
    pub origin: Pair,
    pub position: Pair,
    /// Whether it keeps its shape: it is then aligned as its origin says.
    pub is_picture: bool,
}

impl Stack {
    pub fn new(size: Pair, separator: f32, is_horizontal: bool, is_reversed: bool) -> Self {
        let end = if is_horizontal { size[0] } else { size[1] };
        Self {
            size,
            separator,
            is_horizontal,
            is_reversed,
            is_full: false,
            next: if is_reversed { end as i32 } else { 0 },
        }
    }

    /// What is left of the line for a component of this width.
    pub fn room(&self, width: f32) -> Room {
        let next = self.next as f32;
        let left = if self.is_reversed {
            (next - width < 0.0).then_some(next)
        } else {
            (next + width >= self.size[0]).then_some(self.size[0] - next)
        };
        match left {
            Some(left) if !self.is_full => Room {
                width: left.max(0.0),
                is_last: true,
            },
            _ => Room {
                width,
                is_last: self.is_full,
            },
        }
    }

    /// Where a component goes. `room` is the one of a line: a text that does not fill it is not the last one.
    pub fn add(&mut self, item: &Item, room: Option<Room>, is_text: bool) -> Pair {
        if let Some(room) = room {
            self.is_full |= room.is_last && !(is_text && item.size[0] < room.width);
        }
        let (along, across) = if self.is_horizontal { (0, 1) } else { (1, 0) };
        let length = item.size[along];
        let next = self.next as f32;
        let shift = length * item.origin[along];

        let mut position = item.position;
        position[along] = if self.is_reversed {
            next - length + shift
        } else {
            next + shift
        };
        if item.is_picture {
            position[across] = position[across] - item.size[across] * item.origin[across]
                + self.size[across] * item.origin[across];
        }
        if length > 0.0 {
            let by = length + self.separator;
            self.next = if self.is_reversed {
                next - by
            } else {
                next + by
            } as i32;
        }
        position
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn item(size: Pair) -> Item {
        Item {
            size,
            origin: [0.0; 2],
            position: [0.0, 3.0],
            is_picture: false,
        }
    }

    #[test]
    fn a_line() {
        let mut line = Stack::new([100.0, 20.0], 5.0, true, false);
        let room = line.room(40.0);
        assert_eq!(
            room,
            Room {
                width: 40.0,
                is_last: false
            }
        );
        assert_eq!(line.add(&item([40.0, 20.0]), Some(room), false), [0.0, 3.0]);
        let room = line.room(60.0);
        assert_eq!(
            room,
            Room {
                width: 55.0,
                is_last: true
            }
        );
        let mut text = line;
        text.add(&item([30.0, 20.0]), Some(room), true);
        assert_eq!((text.is_full, text.next), (false, 80));
        assert_eq!(line.add(&item([55.0, 20.0]), Some(room), true), [45.0, 3.0]);
        assert_eq!(
            line.room(60.0),
            Room {
                width: 60.0,
                is_last: true
            }
        );
    }

    #[test]
    fn from_the_end() {
        let mut line = Stack::new([100.0, 20.0], 5.0, true, true);
        assert_eq!(line.add(&item([40.0, 20.0]), None, false), [60.0, 3.0]);
        assert_eq!(
            line.room(60.0),
            Room {
                width: 55.0,
                is_last: true
            }
        );
        // Nothing for what has no size
        line.add(&item([0.0, 20.0]), None, false);
        assert_eq!(line.next, 55);

        let mut column = Stack::new([100.0, 200.0], 0.0, false, true);
        let logo = Item {
            size: [50.0, 20.0],
            origin: [0.5; 2],
            position: [25.0, 0.0],
            is_picture: true,
        };
        assert_eq!(column.add(&logo, None, false), [50.0, 190.0]);
    }
}
