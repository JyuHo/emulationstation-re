//! The components of a row of a menu, or of a tab.

use crate::component::Pair;

#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Item {
    pub size: Pair,
    /// Whether it takes its share of what the others leave.
    pub is_stretched: bool,
}

/// A row, or a tab.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Row {
    /// Its height, or the width of a tab.
    pub length: f32,
    pub is_selectable: bool,
    /// The title of the rows that follow.
    pub is_group: bool,
}

/// The length of each stretched item. `axis` is 0 for items from left to right, and 1 from top to bottom.
pub fn share(items: &[Item], axis: usize, total: f32) -> f32 {
    let stretched = items.iter().filter(|item| item.is_stretched).count();
    let free = items
        .iter()
        .filter(|item| !item.is_stretched)
        .fold(total, |free, item| free - item.size[axis]);
    free / stretched as f32
}

/// Where the items are, one after another from `start`, and in the middle of the row.
pub fn places(
    items: &[Item],
    axis: usize,
    start: f32,
    row: f32,
    thickness: f32,
) -> impl Iterator<Item = Pair> + '_ {
    items.iter().scan(start, move |along, item| {
        let mut place = [(thickness - item.size[1 - axis]) / 2.0 + row; 2];
        place[axis] = *along;
        *along += item.size[axis];
        Some(place)
    })
}

/// The first row that can be selected from `cursor`, or `current` when there is none on this side.
pub fn selectable(rows: &[Row], cursor: i32, by: i32, current: i32) -> i32 {
    let row = |cursor: i32| {
        usize::try_from(cursor)
            .ok()
            .and_then(|cursor| rows.get(cursor))
    };
    let is_title = |cursor| row(cursor).is_some_and(|row| !row.is_selectable);
    if !is_title(cursor) {
        return cursor;
    }
    if by == 0 {
        return current;
    }
    let mut cursor = cursor;
    while is_title(cursor) {
        cursor += by;
    }
    row(cursor).map_or(current, |_| cursor)
}

#[cfg(test)]
mod tests {
    use super::*;

    const ITEMS: [Item; 3] = [
        Item {
            size: [20.0, 10.0],
            is_stretched: false,
        },
        Item {
            size: [40.0, 30.0],
            is_stretched: true,
        },
        Item {
            size: [10.0, 20.0],
            is_stretched: true,
        },
    ];

    #[test]
    fn layout() {
        assert_eq!(
            (share(&ITEMS, 0, 100.0), share(&ITEMS, 1, 100.0)),
            (40.0, 45.0)
        );
        let places = |axis| places(&ITEMS, axis, 5.0, 100.0, 40.0).collect::<Vec<_>>();
        assert_eq!(places(0), [[5.0, 115.0], [25.0, 105.0], [65.0, 110.0]]);
        assert_eq!(places(1), [[110.0, 5.0], [100.0, 15.0], [115.0, 45.0]]);
    }

    #[test]
    fn rows_that_cannot_be_selected() {
        let rows = [false, true, false, false, true, false].map(|is_selectable| Row {
            length: 0.0,
            is_selectable,
            is_group: false,
        });
        assert_eq!(
            (selectable(&rows, 1, 1, 0), selectable(&rows, 2, 1, 1)),
            (1, 4)
        );
        assert_eq!(
            (selectable(&rows, 3, -1, 4), selectable(&rows, 0, -1, 1)),
            (1, 1)
        );
        assert_eq!(
            (selectable(&rows, 5, 1, 4), selectable(&rows, 3, 0, 4)),
            (4, 4)
        );
        assert_eq!(selectable(&rows, 6, 1, 4), 6);
    }
}
