//! A table of components: what [`table`](crate::table) calculates, for its cells, its cursor and the lines around them.

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::Transform;
use crate::table::{borders, find, go, length, Cell, Length};
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// The number of a column and the number of a row.
pub type Place = [i32; 2];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Side {
    Column,
    Row,
}

/// When the component of a cell is updated.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Update {
    Always,
    WhenSelected,
    Never,
}

/// What a cell has besides its place.
#[derive(Clone, Copy, Debug)]
struct Style {
    /// The lines around it, as [`borders`] wants them.
    sides: u32,
    update: Update,
}

pub struct Table {
    /// The columns, then the rows.
    lengths: [Vec<Length>; 2],
    cells: Vec<Cell>,
    /// Of the cells, in the same order.
    styles: Vec<Style>,
    cursor: Place,
    lines: Vec<Area>,
    color: u32,
}

impl Table {
    pub fn new(count: Place) -> Self {
        Self {
            lengths: count
                .map(|count| vec![Length::default(); usize::try_from(count).unwrap_or(0)]),
            cells: Vec::new(),
            styles: Vec::new(),
            cursor: [0; 2],
            lines: Vec::new(),
            color: 0,
        }
    }

    pub fn set_length(&mut self, side: Side, index: usize, length: Length) {
        if let Some(old) = self.lengths[side as usize].get_mut(index) {
            *old = length;
        }
    }

    /// In pixels, 0 out of the table.
    pub fn length(&self, side: Side, index: i32, size: Pair) -> f32 {
        length(&self.lengths[side as usize], size[side as usize], index)
    }

    /// Puts a component after the other ones. True if it takes the focus, because the cursor was on nothing.
    pub fn add(&mut self, cell: Cell, sides: u32, update: Update) -> bool {
        self.cells.push(cell);
        self.styles.push(Style { sides, update });
        let is_taken = cell.can_focus && !self.is_on_cell();
        if is_taken {
            self.cursor = cell.start;
        }
        is_taken
    }

    /// The lines stay until the next change.
    pub fn remove(&mut self, index: usize) {
        if index < self.cells.len() {
            self.cells.remove(index);
            self.styles.remove(index);
        }
    }

    pub fn cell(&self, index: usize) -> Option<&Cell> {
        self.cells.get(index)
    }

    /// The left, the top, the width and the height of a cell.
    pub fn area(&self, index: usize, size: Pair) -> Area {
        let [columns, rows] = &self.lengths;
        self.cells
            .get(index)
            .map_or([0.0; 4], |cell| cell.area(columns, rows, size))
    }

    pub fn find(&self, place: Place) -> Option<usize> {
        find(&self.cells, place)
    }

    pub fn cursor(&self) -> Place {
        self.cursor
    }

    pub fn set_cursor(&mut self, place: Place) {
        self.cursor = place;
    }

    /// Whether the cursor is on something that can have the focus.
    pub fn is_on_cell(&self) -> bool {
        self.find(self.cursor)
            .is_some_and(|cell| self.cells[cell].can_focus)
    }

    /// The next place that can have the focus.
    pub fn next(&self, by: Place) -> Option<Place> {
        let count = [0, 1].map(|side: usize| self.lengths[side].len() as i32);
        go(&self.cells, count, self.cursor, by)
    }

    /// The place of the first component that can have the focus.
    pub fn first(&self) -> Option<Place> {
        let cell = self.cells.iter().find(|cell| cell.can_focus);
        cell.map(|cell| cell.start)
    }

    pub fn is_updated(&self, index: usize) -> bool {
        match self.styles.get(index).map(|style| style.update) {
            Some(Update::Always) => true,
            Some(Update::WhenSelected) => self.find(self.cursor) == Some(index),
            Some(Update::Never) | None => false,
        }
    }

    /// Finds the lines again. `is_all`: around all the cells, to see where they are.
    pub fn update_lines(&mut self, size: Pair, color: u32, is_all: bool) {
        self.color = color;
        let sides = self.styles.iter().map(|style| style.sides);
        self.lines = sides
            .enumerate()
            .flat_map(|(cell, sides)| {
                borders(self.area(cell, size), if is_all { 15 } else { sides })
            })
            .collect();
    }
}

impl Widget for Table {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        canvas.shows(place, state.place.size)
    }

    fn render_over(&mut self, _state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        if !self.lines.is_empty() {
            canvas.set_matrix(place);
            canvas.lines(&self.lines, self.color);
        }
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

/// Where a component goes in its cell. `origin`: only for a picture, that is placed from there. In the middle otherwise.
pub fn place_in_cell(cell: Area, size: Pair, origin: Option<Pair>) -> Pair {
    std::array::from_fn(|i| {
        cell[i]
            + match origin {
                Some(origin) => cell[i + 2] * origin[i],
                None => (cell[i + 2] - size[i]) / 2.0,
            }
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn cell(start: Place, can_focus: bool) -> Cell {
        Cell {
            start,
            count: [1, 1],
            can_focus,
        }
    }

    #[test]
    fn focus() {
        let mut table = Table::new([1, 3]);
        assert!(!table.is_on_cell());
        assert!(!table.add(cell([0, 0], false), 0, Update::Always));
        assert!(table.add(cell([0, 1], true), 0, Update::WhenSelected));
        assert!(!table.add(cell([0, 2], true), 0, Update::Never));
        assert_eq!((table.cursor(), table.next([0, 1])), ([0, 1], Some([0, 2])));
        let updated = |table: &Table| [0, 1, 2, 3].map(|cell| table.is_updated(cell));
        assert_eq!(updated(&table), [true, true, false, false]);
        table.set_cursor([0, 2]);
        assert_eq!(updated(&table), [true, false, false, false]);
        table.remove(1);
        assert_eq!((table.first(), table.is_on_cell()), (Some([0, 2]), true));
    }

    #[test]
    fn drawing() {
        let mut table = Table::new([2, 1]);
        table.add(cell([1, 0], true), 1, Update::Always);
        table.update_lines([100.0, 40.0], 0xFF, false);
        assert_eq!(table.lines, [[50.0, 0.0, 100.0, 0.0]]);
        table.update_lines([100.0, 40.0], 0xFF, true);
        assert_eq!(table.lines.len(), 4);

        let area = table.area(0, [100.0, 40.0]);
        assert_eq!(place_in_cell(area, [10.0, 20.0], None), [70.0, 10.0]);
        assert_eq!(
            place_in_cell(area, [10.0, 20.0], Some([1.0, 0.5])),
            [100.0, 20.0]
        );
    }
}
