//! Components in the cells of a table: the size of its columns and rows, where a cell is, and the moves from one to another.

use crate::component::{Area, Pair};

/// The width of a column, or the height of a row.
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Length {
    /// 0 to share what the others leave, unless it is in pixels.
    pub value: f32,
    /// A part of the table otherwise.
    pub is_pixels: bool,
}

impl Length {
    fn is_shared(self) -> bool {
        self.value == 0.0 && !self.is_pixels
    }

    fn pixels(self, total: f32) -> f32 {
        if self.is_pixels {
            self.value
        } else {
            self.value * total
        }
    }
}

/// The length of a column or a row, 0 when it is out of the table.
pub fn length(lengths: &[Length], total: f32, index: i32) -> f32 {
    let Some(length) = usize::try_from(index)
        .ok()
        .and_then(|index| lengths.get(index))
    else {
        return 0.0;
    };
    if !length.is_shared() {
        return length.pixels(total);
    }
    let shared = lengths.iter().filter(|length| length.is_shared()).count();
    let free = lengths
        .iter()
        .filter(|length| !length.is_shared())
        .fold(total, |free, length| free - length.pixels(total));
    free / shared as f32
}

/// What a component takes in a table.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Cell {
    /// Its first column and its first row.
    pub start: [i32; 2],
    /// Its columns and its rows.
    pub count: [i32; 2],
    pub can_focus: bool,
}

impl Cell {
    fn contains(&self, place: [i32; 2]) -> bool {
        (0..2).all(|i| (self.start[i]..self.start[i] + self.count[i]).contains(&place[i]))
    }

    /// The left, the top, the width and the height of the cell.
    pub fn area(&self, columns: &[Length], rows: &[Length], size: Pair) -> Area {
        let sum = |lengths, total, from: i32, to: i32| {
            (from..to).fold(0.0, |sum, index| sum + length(lengths, total, index))
        };
        let [x, y] = self.start;
        let [width, height] = self.count;
        [
            sum(columns, size[0], 0, x),
            sum(rows, size[1], 0, y),
            sum(columns, size[0], x, x + width),
            sum(rows, size[1], y, y + height),
        ]
    }
}

/// The number of the cell at a place.
pub fn find(cells: &[Cell], place: [i32; 2]) -> Option<usize> {
    cells.iter().position(|cell| cell.contains(place))
}

/// The next place that can have the focus, in a table with these columns and rows.
pub fn go(cells: &[Cell], table: [i32; 2], from: [i32; 2], by: [i32; 2]) -> Option<[i32; 2]> {
    let current = find(cells, from);
    let step = |place: [i32; 2]| [place[0] + by[0], place[1] + by[1]];
    std::iter::successors(Some(step(from)), |place| Some(step(*place)))
        .take_while(|place| (0..2).all(|i| (0..table[i]).contains(&place[i])))
        .find(|place| {
            find(cells, *place).is_some_and(|cell| cells[cell].can_focus && Some(cell) != current)
        })
}

/// The lines around a cell: 1 for the top, 2 for the bottom, 4 for the left and 8 for the right.
pub fn borders([x, y, width, height]: Area, sides: u32) -> impl Iterator<Item = Area> {
    let (right, bottom) = (x + width, y + height);
    [
        [x, y, right, y],
        [x, bottom, right, bottom],
        [x, y, x, bottom],
        [right, y, right, bottom],
    ]
    .into_iter()
    .enumerate()
    .filter(move |(side, _)| sides & (1 << side) != 0)
    .map(|(_, line)| line)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn part(value: f32) -> Length {
        Length {
            value,
            is_pixels: false,
        }
    }

    fn cell(start: [i32; 2], count: [i32; 2], can_focus: bool) -> Cell {
        Cell {
            start,
            count,
            can_focus,
        }
    }

    #[test]
    fn sizes() {
        let pixels = |value| Length {
            value,
            is_pixels: true,
        };
        let columns = [part(0.25), part(0.0), pixels(10.0), part(0.0), pixels(0.0)];
        let widths: Vec<f32> = (-1..6).map(|i| length(&columns, 100.0, i)).collect();
        assert_eq!(widths, [0.0, 25.0, 32.5, 10.0, 32.5, 0.0, 0.0]);
        let area =
            cell([1, 0], [2, 1], true).area(&columns, &[part(0.5), part(0.0)], [100.0, 40.0]);
        assert_eq!(area, [25.0, 0.0, 42.5, 20.0]);
    }

    #[test]
    fn moves() {
        // A title, then a wide list, then two buttons
        let cells = [
            cell([0, 0], [2, 1], false),
            cell([0, 1], [2, 2], true),
            cell([0, 3], [1, 1], true),
            cell([1, 3], [1, 1], true),
        ];
        let go = |from, by| go(&cells, [2, 4], from, by);
        assert_eq!(
            (go([0, 1], [0, 1]), go([0, 1], [0, -1])),
            (Some([0, 3]), None)
        );
        assert_eq!(
            (go([1, 3], [0, -1]), go([0, 1], [1, 0])),
            (Some([1, 2]), None)
        );
        assert_eq!(
            (go([0, 3], [1, 0]), go([1, 3], [1, 0])),
            (Some([1, 3]), None)
        );
    }

    #[test]
    fn lines() {
        let lines: Vec<_> = borders([1.0, 2.0, 10.0, 20.0], 2 | 4).collect();
        assert_eq!(lines, [[1.0, 22.0, 11.0, 22.0], [1.0, 2.0, 1.0, 22.0]]);
        assert_eq!(borders([1.0, 2.0, 10.0, 20.0], 1 | 8).count(), 2);
    }
}
