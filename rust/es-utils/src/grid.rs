//! A grid of pictures: how many tiles there are, their size, where they are, and how it scrolls.

use crate::component::{Area, Pair};

/// The rows that are prepared before the ones on the screen, and after them.
pub const EXTRA: i32 = 2;

/// Where the grid keeps the tile that is selected.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Center {
    /// Always in the middle.
    Full,
    /// In the middle, but at the ends of the grid.
    Partial,
    /// Anywhere on the screen.
    Never,
}

/// What the theme asks for.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Request {
    pub size: Pair,
    /// Left, top, right and bottom.
    pub padding: Area,
    pub margin: Pair,
    pub tile: Pair,
    /// The columns and the rows, or 0 to have those that `tile` leaves room for.
    pub layout: Pair,
    pub is_vertical: bool,
    /// Whether each group is a row of its own, and the height of what separates them.
    pub has_bands: bool,
    pub header: f32,
    pub spacing: f32,
}

/// The tiles of a grid. A line is a row, or a column when it scrolls to the side.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Grid {
    pub tile: Pair,
    pub margin: Pair,
    /// The columns and the rows, with those that are prepared.
    pub count: [i32; 2],
    pub is_vertical: bool,
    /// Whether the last row is cut.
    pub is_cut: bool,
}

impl Request {
    pub fn grid(&self) -> Grid {
        let has_layout = self.layout[0] != 0.0 && self.layout[1] != 0.0;
        let room = if has_layout {
            self.layout
        } else {
            std::array::from_fn(|i| {
                (self.size[i] + self.margin[i]) / (self.tile[i] + self.margin[i])
            })
        };
        let mut grid = Grid {
            tile: self.tile,
            margin: self.margin,
            count: [room[0] as i32, room[1].ceil() as i32],
            is_vertical: self.is_vertical,
            is_cut: room[1].floor() != room[1],
        };
        grid.count[grid.along()] += 2 * EXTRA;
        if !has_layout {
            return grid;
        }

        let parts = self.layout.map(|count| count as i32 as f32);
        grid.tile = std::array::from_fn(|i| {
            let gaps = self.margin[i] * (self.layout[i] - 1.0);
            (self.size[i] - gaps - self.padding[i] - self.padding[i + 2]) / parts[i]
        });
        if self.has_bands {
            let [width, height] = grid.tile;
            // The headers take some height, and the tiles keep the shape they would have without them
            let shape = if height > 0.0 { width / height } else { 1.0 };
            let rows = parts[1];
            let room: Pair =
                std::array::from_fn(|i| self.size[i] - self.padding[i] - self.padding[i + 2]);
            let gaps = (rows - 1.0) * (self.margin[1] + self.spacing);
            let height = larger(1.0, (room[1] - rows * self.header - gaps) / rows);
            let alone = (room[1] - (rows - 1.0) * self.margin[1]) / rows;
            let width = smaller(alone * shape, room[0]);
            let columns = ((room[0] + self.margin[0]) / (width + self.margin[0])).floor() as i32;
            grid.count[0] = columns.max(1);
            grid.tile = [width, height];
        }
        grid
    }
}

fn larger(first: f32, second: f32) -> f32 {
    if first > second {
        first
    } else {
        second
    }
}

fn smaller(first: f32, second: f32) -> f32 {
    if first < second {
        first
    } else {
        second
    }
}

/// The selected tile, and the one before it.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Selection {
    pub cursor: i32,
    pub last: i32,
    /// The first tile of the first line on the screen.
    pub start: i32,
    /// The number of tiles of the grid.
    pub count: i32,
}

impl Grid {
    fn along(&self) -> usize {
        usize::from(self.is_vertical)
    }

    /// The tiles of a line.
    pub fn line(&self) -> i32 {
        self.count[1 - self.along()].max(1)
    }

    /// The lines on the screen.
    fn lines(&self) -> i32 {
        self.count[self.along()] - 2 * EXTRA
    }

    /// The distance between two lines.
    fn step(&self) -> f32 {
        self.tile[self.along()] + self.margin[self.along()]
    }

    /// The first tile of the first line on the screen, once the selection has moved.
    pub fn start(&self, selection: Selection, center: Center, is_loop: bool) -> i32 {
        let Selection {
            cursor,
            last,
            start,
            count,
        } = selection;
        let (line, lines) = (self.line(), self.lines());
        let row = cursor / line;
        let first = start / line;
        if center == Center::Never {
            return if row == 0 {
                0
            } else if row < first {
                row * line
            } else if row >= first + lines {
                (row - lines + 1) * line
            } else {
                start
            };
        }

        // With an even number of lines, there are two in the middle
        let middle = (f64::from(lines) - 0.5) as i32 / 2;
        let other = lines / 2;
        let end = ((count - 1) / line + 1 - lines).max(0);
        if center == Center::Partial {
            if row < middle || row == 0 && middle == 0 {
                return 0;
            }
            if row - middle > end && !is_loop {
                return end * line;
            }
        }
        let is_other = |row: i32| row == first + other;
        let is_middle = is_other(row) || row == first + middle;
        let shown = if is_middle { row } else { last / line };
        (row - if is_other(shown) { other } else { middle }) * line
    }

    /// Where the grid is when it starts with this tile.
    pub fn camera(&self, start: i32) -> f32 {
        self.step() * (start as f32 / self.line() as f32)
    }

    /// The first tile to prepare, and the last one. They can be out of the grid.
    pub fn range(&self, camera: f32) -> [i32; 2] {
        let line = self.line();
        let start = (camera / self.step() * line as f32) as i32 - EXTRA * line;
        [start, start + self.count[self.along()] * line]
    }

    /// How far a grid of `count` tiles can scroll.
    pub fn length(&self, count: i32) -> f32 {
        larger(
            0.0,
            self.step() * ((count - 1).max(0) / self.line() - 1) as f32,
        )
    }

    /// The length of a turn, for a grid whose end is followed by its start.
    pub fn turn(&self, count: i32) -> f32 {
        self.step() * ((count - 1).max(0) / self.line() + 1) as f32
    }

    /// The tile in the middle of the screen.
    pub fn middle(&self, camera: f32) -> i32 {
        let step = self.step();
        ((camera + step * self.lines() as f32 / 2.0) * self.line() as f32 / step) as i32
    }

    /// Where the grid is once the mouse has moved it. `length` is how far it can scroll.
    pub fn dragged(&self, camera: f32, by: i32, length: f32, center: Center, is_loop: bool) -> f32 {
        let camera = camera + by as f32;
        let step = self.step();
        let before = if center == Center::Never {
            0.0
        } else {
            step * (self.lines() / 2) as f32
        };
        if center != Center::Never && is_loop {
            let turn = (length + step) as i32 as f32 + step;
            return if camera < -before {
                camera + turn
            } else if camera > turn - before {
                camera - turn
            } else {
                camera
            };
        }
        let camera = if camera < -before { -before } else { camera };
        if camera > length {
            length
        } else {
            camera
        }
    }

    /// The tile after the wheel of the mouse has turned.
    pub fn wheeled(&self, cursor: i32, by_lines: i32, count: i32, is_loop: bool) -> i32 {
        inside(cursor + by_lines * self.line(), count, is_loop)
    }

    /// The column and the row of a tile. Those before the first one follow the last one, in a grid that is a loop.
    pub fn cell(&self, tile: i32, count: i32) -> [i32; 2] {
        let line = self.line();
        let (place, row) = if tile >= 0 {
            (tile % line, tile / line)
        } else {
            let tile = tile + count - 1;
            (
                tile.rem_euclid(line),
                tile.div_euclid(line) - (count - 1) / line,
            )
        };
        if self.is_vertical {
            [place, row]
        } else {
            [row, place]
        }
    }

    /// The tile to draw at a place that can be before the start or after the end. None for an empty place.
    pub fn looped(&self, place: i32, count: i32) -> Option<i32> {
        let line = self.line();
        // The last line can be cut
        let first = if line == 1 { 0 } else { count % line - line };
        let turn = count - first;
        let tile = if place < first {
            place + (first - place + turn - 1) / turn * turn
        } else {
            place % turn
        };
        (0..count).contains(&tile).then_some(tile)
    }
}

/// The place at a time of a scroll, that goes from 0 to 1: fast, then slower.
pub fn slide(from: f32, to: f32, time: f32) -> f32 {
    let time = time - 1.0;
    let part = (time * time * time + 1.0).clamp(0.0, 1.0);
    (f64::from(to * part) + f64::from(from) * (1.0 - f64::from(part))) as f32
}

/// A tile that is in the grid.
pub fn inside(tile: i32, count: i32, is_loop: bool) -> i32 {
    if is_loop {
        if tile < 0 {
            tile + count
        } else if tile >= count {
            tile - count
        } else {
            tile
        }
    } else {
        tile.min(count - 1).max(0)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const REQUEST: Request = Request {
        size: [1000.0, 500.0],
        padding: [0.0; 4],
        margin: [10.0, 10.0],
        tile: [190.0, 90.0],
        layout: [0.0; 2],
        is_vertical: true,
        has_bands: false,
        header: 0.0,
        spacing: 0.0,
    };

    #[test]
    fn sizes() {
        let grid = REQUEST.grid();
        assert_eq!((grid.count, grid.is_cut), ([5, 10], true));
        let layout = Request {
            layout: [4.0, 2.0],
            padding: [5.0; 4],
            ..REQUEST
        };
        assert_eq!(
            (layout.grid().count, layout.grid().tile),
            ([4, 6], [240.0, 240.0])
        );
        let bands = Request {
            has_bands: true,
            header: 40.0,
            spacing: 20.0,
            ..layout
        };
        assert_eq!(
            (bands.grid().count, bands.grid().tile),
            ([4, 6], [240.0, 190.0])
        );
    }

    #[test]
    fn follows_the_selection() {
        // 5 columns and 5 rows on the screen, 20 rows
        let grid = Grid {
            count: [5, 9],
            ..REQUEST.grid()
        };
        let start = |cursor, last, start, center| {
            grid.start(
                Selection {
                    cursor,
                    last,
                    start,
                    count: 100,
                },
                center,
                false,
            )
        };
        assert_eq!(
            (
                start(26, 21, 0, Center::Never),
                start(24, 19, 0, Center::Never)
            ),
            (5, 0)
        );
        assert_eq!(
            (
                start(6, 11, 10, Center::Never),
                start(3, 8, 5, Center::Never)
            ),
            (5, 0)
        );
        assert_eq!(
            (
                start(5, 0, 0, Center::Partial),
                start(50, 45, 35, Center::Partial)
            ),
            (0, 40)
        );
        assert_eq!(
            (
                start(99, 94, 75, Center::Partial),
                start(99, 94, 75, Center::Full)
            ),
            (75, 85)
        );
        assert_eq!((grid.camera(40), grid.range(800.0)), (800.0, [30, 75]));
        assert_eq!(
            (grid.length(100), grid.turn(100), grid.middle(800.0)),
            (1800.0, 2000.0, 52)
        );
    }

    #[test]
    fn slides() {
        let places = [0.0, 0.5, 1.0, 1.5].map(|time| slide(100.0, 20.0, time));
        assert_eq!(places, [100.0, 30.0, 20.0, 20.0]);
    }

    #[test]
    fn with_the_mouse() {
        let grid = Grid {
            count: [5, 9],
            ..REQUEST.grid()
        };
        assert_eq!(grid.dragged(10.0, -50, 1800.0, Center::Never, false), 0.0);
        assert_eq!(
            grid.dragged(10.0, -500, 1800.0, Center::Full, false),
            -200.0
        );
        assert_eq!(
            grid.dragged(-190.0, -20, 1800.0, Center::Full, true),
            1790.0
        );
        assert_eq!(
            (
                grid.wheeled(3, -1, 100, false),
                grid.wheeled(3, -1, 100, true)
            ),
            (0, 98)
        );
    }

    #[test]
    fn places() {
        let grid = Grid {
            count: [5, 9],
            ..REQUEST.grid()
        };
        assert_eq!((grid.cell(7, 23), grid.cell(-1, 23)), ([2, 1], [1, 0]));
        // More than a turn before the start
        assert_eq!(grid.cell(-25, 23), [2, -5]);
        assert_eq!(
            Grid {
                is_vertical: false,
                count: [9, 5],
                ..grid
            }
            .cell(7, 23),
            [1, 2]
        );
        // 23 tiles and 2 empty places
        assert_eq!(
            (
                grid.looped(22, 23),
                grid.looped(23, 23),
                grid.looped(25, 23)
            ),
            (Some(22), None, Some(0))
        );
        assert_eq!((grid.looped(-1, 23), grid.looped(-3, 23)), (None, Some(22)));
    }
}
