//! A grid whose tiles are in groups, each with a title. A group can also be a band: a single row that scrolls to the side.

use crate::grid::{Grid, EXTRA};

/// What the theme asks for.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Style {
    /// The height of a title.
    pub title: f32,
    /// What separates a group from the title of the next one.
    pub spacing: f32,
    pub is_bands: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Group {
    /// The first tile, and the number of tiles.
    pub first: i32,
    pub count: i32,
    /// The top of the title.
    pub top: f32,
    /// The first column on the screen of a band, once its scroll has ended.
    column: i32,
    /// Where a band is now.
    pub scroll: f32,
}

struct Row {
    top: f32,
    /// What to show with the row: the title, for the first one of a group.
    shown: f32,
    first: i32,
}

/// The last move from a band to another: it keeps its column on the screen.
#[derive(Clone, Copy, PartialEq)]
struct Kept {
    column: i32,
    cursor: i32,
}

pub struct Groups {
    grid: Grid,
    style: Style,
    labels: Vec<Vec<u8>>,
    groups: Vec<Group>,
    rows: Vec<Row>,
    /// The column and the row of each tile.
    cells: Vec<[i32; 2]>,
    /// Where the grid goes, whatever its animation.
    camera: f32,
    kept: Option<Kept>,
}

impl Default for Groups {
    fn default() -> Self {
        let grid = Grid {
            tile: [0.0; 2],
            margin: [0.0; 2],
            count: [0; 2],
            is_vertical: true,
            is_cut: false,
        };
        let style = Style {
            title: 0.0,
            spacing: 0.0,
            is_bands: false,
        };
        Self {
            grid,
            style,
            labels: Vec::new(),
            groups: Vec::new(),
            rows: Vec::new(),
            cells: Vec::new(),
            camera: 0.0,
            kept: None,
        }
    }
}

impl Groups {
    pub fn clear(&mut self) {
        self.labels.clear();
        self.groups.clear();
        self.rows.clear();
        self.cells.clear();
    }

    /// Places tiles that are sorted. `labels` has the group of each one. The bands stay where they were.
    pub fn arrange(&mut self, labels: &[&[u8]], grid: Grid, style: Style) {
        let old: Vec<_> = std::iter::zip(std::mem::take(&mut self.labels), &self.groups)
            .map(|(label, group)| (label, group.column))
            .collect();
        self.clear();
        (self.grid, self.style) = (grid, style);

        let step = self.step();
        let line = if style.is_bands {
            i32::MAX
        } else {
            self.columns()
        };
        let mut top = 0.0;
        for (tiles, start) in same(labels) {
            if start > 0 {
                top += style.spacing;
            }
            let count = tiles.len() as i32;
            let mut group = Group {
                first: start,
                count,
                top,
                ..Group::default()
            };
            if style.is_bands {
                let column = old.iter().find(|(label, _)| label == tiles[0]);
                group.column = column
                    .map_or(0, |(_, column)| *column)
                    .min(self.last_column(count))
                    .max(0);
                group.scroll = group.column as f32 * step[0];
            }
            top += style.title;
            for tile in 0..count {
                let column = tile % line;
                if column == 0 {
                    let shown = if tile == 0 { group.top } else { top };
                    self.rows.push(Row {
                        top,
                        shown,
                        first: start + tile,
                    });
                    top += step[1];
                }
                self.cells.push([column, self.rows.len() as i32 - 1]);
            }
            self.groups.push(group);
            self.labels.push(tiles[0].to_vec());
        }
    }

    fn step(&self) -> [f32; 2] {
        std::array::from_fn(|i| self.grid.tile[i] + self.grid.margin[i])
    }

    /// The columns on the screen.
    fn columns(&self) -> i32 {
        self.grid.count[0].max(1)
    }

    /// How far a band of `count` tiles can go.
    fn last_column(&self, count: i32) -> i32 {
        (count - self.columns()).max(0)
    }

    fn cell(&self, tile: i32) -> Option<[i32; 2]> {
        self.cells.get(usize::try_from(tile).ok()?).copied()
    }

    pub fn groups(&self) -> &[Group] {
        &self.groups
    }

    pub fn label(&self, group: usize) -> &[u8] {
        &self.labels[group]
    }

    /// The left and the top of a tile.
    pub fn place(&self, tile: i32) -> Option<[f32; 2]> {
        let [column, row] = self.cell(tile)?;
        Some([column as f32 * self.step()[0], self.rows[row as usize].top])
    }

    /// How far the grid can scroll.
    pub fn length(&self) -> f32 {
        self.rows
            .last()
            .map_or(0.0, |row| (row.top - self.step()[1]).max(0.0))
    }

    pub fn set_camera(&mut self, camera: f32) {
        self.camera = camera;
    }

    /// Where the grid goes to show the whole tile, and the title if it is in the first row. `seen` is the height of the grid.
    pub fn follow(&mut self, cursor: i32, seen: f32) -> f32 {
        if let Some([_, row]) = self.cell(cursor) {
            let row = &self.rows[row as usize];
            let bottom = row.top + self.grid.tile[1];
            if row.shown < self.camera {
                self.camera = row.shown;
            } else if bottom > self.camera + seen {
                self.camera = bottom - seen;
            }
            self.camera = self.camera.max(0.0);
        }
        self.camera
    }

    /// The first tile to prepare, and the last one.
    pub fn range(&self, camera: f32, seen: f32) -> [i32; 2] {
        let more = EXTRA as f32 * self.step()[1];
        let (top, bottom) = (camera - more - self.grid.tile[1], camera + seen + more);
        let first = |row: usize| {
            self.rows
                .get(row)
                .map_or(self.cells.len() as i32, |row| row.first)
        };
        [
            first(self.rows.partition_point(|row| row.top < top)),
            first(self.rows.partition_point(|row| row.top <= bottom)) - 1,
        ]
    }

    /// The tile some rows further, in the same column if there is one.
    pub fn by_rows(&mut self, cursor: i32, rows: i32) -> i32 {
        if self.style.is_bands {
            return self.by_bands(cursor, rows);
        }
        let Some([column, row]) = self.cell(cursor) else {
            return cursor;
        };
        let row = (row + rows).min(self.rows.len() as i32 - 1).max(0) as usize;
        let next = self
            .rows
            .get(row + 1)
            .map_or(self.cells.len() as i32, |row| row.first);
        (self.rows[row].first + column).min(next - 1)
    }

    /// The tile some columns further, in the same band.
    pub fn in_band(&self, cursor: i32, by: i32) -> i32 {
        let Some([_, band]) = self.cell(cursor).filter(|_| self.style.is_bands) else {
            return cursor;
        };
        let band = &self.groups[band as usize];
        (cursor + by)
            .min(band.first + band.count - 1)
            .max(band.first)
    }

    /// The tile some bands further, at the same place on the screen.
    fn by_bands(&mut self, cursor: i32, by: i32) -> i32 {
        let Some([column, band]) = self.cell(cursor) else {
            return cursor;
        };
        let next = (band + by).min(self.groups.len() as i32 - 1).max(0);
        if next == band {
            return cursor;
        }
        let shown = match self.kept {
            Some(kept) if kept.cursor == cursor => kept.column,
            _ => column - self.groups[band as usize].column,
        };
        let shown = shown.min(self.columns() - 1).max(0);
        let next = &self.groups[next as usize];
        let cursor = next.first + (next.column + shown).min(next.count - 1).max(0);
        self.kept = Some(Kept {
            column: shown,
            cursor,
        });
        cursor
    }

    /// The band that has to move to show this tile, and where.
    pub fn show(&mut self, cursor: i32) -> Option<(i32, f32)> {
        let [column, band] = self.cell(cursor).filter(|_| self.style.is_bands)?;
        let columns = self.columns();
        let group = self.groups[band as usize];
        let shown = if column < group.column {
            column
        } else if column >= group.column + columns {
            column - columns + 1
        } else {
            group.column
        };
        let to = self.go(band, shown.min(self.last_column(group.count)).max(0));
        (group.scroll != to).then_some((band, to))
    }

    /// Chooses the first column of a band. Returns where it is.
    fn go(&mut self, band: i32, column: i32) -> f32 {
        self.groups[band as usize].column = column;
        column as f32 * self.step()[0]
    }

    /// Ends the moves of all the bands but this one.
    pub fn stop_others(&mut self, band: i32) {
        let step = self.step()[0];
        for (i, group) in self.groups.iter_mut().enumerate() {
            if i as i32 != band {
                group.scroll = group.column as f32 * step;
            }
        }
    }

    /// Puts a band where its animation is.
    pub fn scroll_to(&mut self, band: i32, scroll: f32) {
        if let Some(group) = usize::try_from(band)
            .ok()
            .and_then(|band| self.groups.get_mut(band))
        {
            group.scroll = scroll;
        }
    }

    /// The band at this height, or -1 without any band.
    pub fn band_at(&self, top: f32) -> i32 {
        let after = self.groups.partition_point(|group| group.top <= top).max(1);
        after.min(self.groups.len()) as i32 - 1
    }

    /// Moves a band with the mouse.
    pub fn drag(&mut self, band: i32, by: i32) {
        let step = self.step()[0];
        let Some(group) = usize::try_from(band)
            .ok()
            .and_then(|band| self.groups.get(band))
        else {
            return;
        };
        let end = self.last_column(group.count) as f32 * step;
        self.scroll_to(band, (group.scroll + by as f32).min(end).max(0.0));
    }

    /// Once the mouse has let a band go: where it goes to have a whole column, and the tile that is selected, still on the
    /// screen.
    pub fn drop(&mut self, band: i32, cursor: i32) -> Option<(f32, i32)> {
        let group = *self.groups.get(usize::try_from(band).ok()?)?;
        let column = (group.scroll / self.step()[0]).round() as i32;
        let column = column.min(self.last_column(group.count)).max(0);
        let to = self.go(band, column);
        let cursor = match self.cell(cursor) {
            Some([place, row]) if row == band => {
                let last = (column + self.columns() - 1).min(group.count - 1);
                group.first + place.min(last).max(column)
            }
            _ => cursor,
        };
        Some((to, cursor))
    }

    /// Whether a tile is on the screen or near it. `seen` is the width of the grid.
    pub fn is_near(&self, tile: i32, seen: f32) -> bool {
        let Some([column, band]) = self.cell(tile).filter(|_| self.style.is_bands) else {
            return true;
        };
        let step = self.step()[0];
        let (x, more) = (column as f32 * step, EXTRA as f32 * step);
        let scroll = self.groups[band as usize].scroll;
        x + self.grid.tile[0] >= scroll - more && x <= scroll + seen + more
    }

    /// Where the band of a tile is, from the top of the tile.
    pub fn scroll_at(&self, top: f32) -> f32 {
        let half = (self.grid.tile[1] + self.grid.margin[1]) / 2.0;
        let band = self
            .rows
            .partition_point(|row| row.top <= top + half)
            .max(1)
            - 1;
        self.groups
            .get(band)
            .or(self.groups.last())
            .map_or(0.0, |group| group.scroll)
    }
}

/// The labels that follow each other and are the same, with the number of the first one.
fn same<'a, 'b>(labels: &'b [&'a [u8]]) -> impl Iterator<Item = (&'b [&'a [u8]], i32)> {
    labels.chunk_by(|a, b| a == b).scan(0, |start, group| {
        let first = *start;
        *start += group.len() as i32;
        Some((group, first))
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    /// 3 columns, tiles of 90 every 100. The groups have 4, 1 and 6 tiles.
    fn groups(is_bands: bool) -> Groups {
        let grid = Grid {
            tile: [90.0, 90.0],
            margin: [10.0, 10.0],
            count: [3, 8],
            is_vertical: true,
            is_cut: false,
        };
        let mut groups = Groups::default();
        let labels: Vec<&[u8]> = [&b"a"[..]; 4]
            .into_iter()
            .chain([&b"b"[..]; 1])
            .chain([&b"c"[..]; 6])
            .collect();
        groups.arrange(
            &labels,
            grid,
            Style {
                title: 20.0,
                spacing: 5.0,
                is_bands,
            },
        );
        groups
    }

    #[test]
    fn places() {
        let groups = groups(false);
        let tops: Vec<_> = groups
            .groups()
            .iter()
            .map(|group| (group.first, group.count, group.top))
            .collect();
        assert_eq!(tops, [(0, 4, 0.0), (4, 1, 225.0), (5, 6, 350.0)]);
        assert_eq!(
            (groups.place(3), groups.place(9), groups.place(11)),
            (Some([0.0, 120.0]), Some([100.0, 470.0]), None)
        );
        assert_eq!((groups.length(), groups.label(1)), (370.0, &b"b"[..]));
        assert_eq!(
            (groups.range(0.0, 200.0), groups.range(370.0, 50.0)),
            ([0, 7], [3, 10])
        );
    }

    #[test]
    fn follows_the_selection() {
        let mut groups = groups(false);
        assert_eq!(
            (groups.follow(8, 300.0), groups.follow(5, 300.0)),
            (260.0, 260.0)
        );
        assert_eq!(
            (groups.follow(4, 300.0), groups.follow(0, 300.0)),
            (225.0, 0.0)
        );
        assert_eq!(
            (
                groups.by_rows(1, 1),
                groups.by_rows(2, 2),
                groups.by_rows(7, 9)
            ),
            (3, 4, 10)
        );
        assert_eq!((groups.by_rows(0, -1), groups.by_rows(10, -1)), (0, 7));
    }

    #[test]
    fn bands() {
        let mut groups = groups(true);
        // To the end of the last band, then up: the last column of the screen, and back
        assert_eq!(
            (groups.in_band(5, 9), groups.show(10)),
            (10, Some((2, 300.0)))
        );
        groups.scroll_to(2, 300.0);
        assert_eq!((groups.show(10), groups.by_rows(10, -1)), (None, 4));
        assert_eq!((groups.by_rows(4, -1), groups.by_rows(2, 2)), (2, 10));
        assert_eq!(
            (
                groups.is_near(5, 300.0),
                groups.is_near(6, 300.0),
                groups.scroll_at(270.0)
            ),
            (false, true, 300.0)
        );
        assert_eq!(
            (
                groups.band_at(-5.0),
                groups.band_at(130.0),
                groups.band_at(999.0)
            ),
            (0, 1, 2)
        );
    }

    #[test]
    fn bands_with_the_mouse() {
        let mut groups = groups(true);
        groups.drag(2, 130);
        assert_eq!(
            (groups.groups()[2].scroll, groups.drop(2, 5)),
            (130.0, Some((100.0, 6)))
        );
        groups.stop_others(0);
        assert_eq!(groups.groups()[2].scroll, 100.0);
        groups.drag(2, 900);
        assert_eq!(
            (
                groups.groups()[2].scroll,
                groups.drop(2, 0),
                groups.drop(3, 0)
            ),
            (300.0, Some((300.0, 0)), None)
        );
    }
}
