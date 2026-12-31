//! A grid of pictures: which tiles are there, how it scrolls, its groups, the keys and the mouse. The tiles are placed by
//! [`grid`](crate::grid) and [`grid_groups`](crate::grid_groups), and drawn by C++.

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::{Rect, Transform};
use crate::grid::{inside, slide, Center, Grid, Request, Selection, EXTRA};
use crate::grid_groups::{Group, Groups, Style};
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// How long the button of the mouse is held, for a long click.
const HOLD: i32 = 1000;
/// The pixels before the mouse chooses to move a band or the grid.
const CHOICE: i32 = 8;

/// What the theme asks for.
#[derive(Clone, Debug, PartialEq)]
#[repr(C)]
pub struct Options {
    /// Left, top, right and bottom.
    pub padding: Area,
    pub margin: Pair,
    /// The size that is asked, then the one that is found.
    pub tile: Pair,
    /// The columns and the rows, or 0 to have those that `tile` leaves room for.
    pub layout: Pair,
    /// The height of the title of a group, and what separates it from the group before.
    pub title: f32,
    pub spacing: f32,
    pub center: Center,
    pub is_vertical: bool,
    pub is_loop: bool,
    /// Asked by the theme: only some grids can have them.
    pub has_groups: bool,
    pub has_bands: bool,
}

impl Default for Options {
    fn default() -> Self {
        Self {
            padding: [0.0; 4],
            margin: [0.0; 2],
            tile: [0.0; 2],
            layout: [0.0; 2],
            title: 0.0,
            spacing: 0.0,
            center: Center::Never,
            is_vertical: true,
            is_loop: false,
            has_groups: false,
            has_bands: false,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Key {
    Up,
    Down,
    Left,
    Right,
    PageUp,
    PageDown,
}

/// What a move does.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Move {
    Nothing,
    /// It is already there.
    Done,
    /// It goes there with an animation.
    Slides,
}

/// What the mouse moves.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Dragged {
    Nothing,
    Band,
    Grid,
}

/// What to do with a tile.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Need {
    Hidden,
    Shown,
    /// Also at another place, in a grid whose end is followed by its start.
    Twice,
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Needed {
    pub item: i32,
    /// Different from the item when it is out of the grid.
    pub place: i32,
    pub need: Need,
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Released {
    /// The tile that was clicked, or -1.
    pub clicked: i32,
    /// The tile to select.
    pub cursor: i32,
}

#[derive(Clone, Copy)]
struct Way {
    from: f32,
    to: f32,
}

impl Way {
    fn at(self, time: f32) -> f32 {
        if time < 1.0 {
            slide(self.from, self.to, time)
        } else {
            self.to
        }
    }
}

/// The keys that move from a band to another, or in a band.
#[derive(Clone, Copy)]
struct Keys {
    is_across: bool,
    step: i32,
}

/// The button of the mouse that is kept.
#[derive(Clone, Copy)]
struct Press {
    place: [i32; 2],
    item: Option<i32>,
    band: i32,
    /// Whether it moves the band, once this is chosen.
    moves_band: Option<bool>,
    is_moved: bool,
}

pub struct GridView {
    pub options: Options,
    count: i32,
    cursor: i32,
    /// The columns and the rows, with those that are prepared.
    lines: [i32; 2],
    is_cut: bool,
    groups: Groups,
    pub camera: f32,
    /// The first tile of the first line on the screen.
    start: i32,
    /// How far it can scroll.
    pub length: f32,
    /// The tiles that were on the screen: the first one, and the last one.
    seen: Option<[i32; 2]>,
    /// Where the grid goes, and how much it moves first when it goes over an end.
    target: f32,
    turn: f32,
    way: Option<Way>,
    /// The band that goes to a place.
    band_target: Option<(i32, f32)>,
    band_way: Option<(i32, Way)>,
    keys: Option<Keys>,
    press: Option<Press>,
    held: Option<i32>,
    /// Its top on the screen, and its zoom.
    screen: (f32, f32),
}

impl Default for GridView {
    fn default() -> Self {
        Self {
            options: Options::default(),
            count: 0,
            cursor: 0,
            lines: [0; 2],
            is_cut: false,
            groups: Groups::default(),
            camera: 0.0,
            start: 0,
            length: 0.0,
            seen: None,
            target: 0.0,
            turn: 0.0,
            way: None,
            band_target: None,
            band_way: None,
            keys: None,
            press: None,
            held: None,
            screen: (0.0, 1.0),
        }
    }
}

/// The size, the lines and the groups
impl GridView {
    pub fn set_items(&mut self, count: i32, cursor: i32) {
        self.count = count;
        self.cursor = cursor;
    }

    pub fn has_groups(&self) -> bool {
        let options = &self.options;
        options.has_groups && options.is_vertical && options.center == Center::Never
    }

    /// Whether each group is a row that scrolls to the side.
    pub fn has_bands(&self) -> bool {
        self.has_groups() && self.options.has_bands
    }

    fn grid(&self) -> Grid {
        Grid {
            tile: self.options.tile,
            margin: self.options.margin,
            count: self.lines,
            is_vertical: self.options.is_vertical,
            is_cut: self.is_cut,
        }
    }

    /// Finds the size of the tiles, and returns the columns and the rows on the screen.
    pub fn measure(&mut self, size: Pair) -> [i32; 2] {
        let options = &self.options;
        let request = Request {
            size,
            padding: options.padding,
            margin: options.margin,
            tile: options.tile,
            layout: options.layout,
            is_vertical: options.is_vertical,
            has_bands: self.has_bands(),
            header: options.title,
            spacing: options.spacing,
        };
        let grid = request.grid();
        self.options.tile = grid.tile;
        (self.lines, self.is_cut) = (grid.count, grid.is_cut);
        let mut shown = grid.count;
        shown[usize::from(self.options.is_vertical)] -= 2 * EXTRA;
        shown
    }

    /// Back to the first tile.
    pub fn restart(&mut self) {
        self.groups.set_camera(0.0);
        let selection = Selection {
            cursor: 0,
            last: 0,
            start: 0,
            count: self.count,
        };
        let grid = self.grid();
        self.start = grid.start(selection, self.options.center, self.options.is_loop);
        self.camera = grid.camera(self.start);
        self.way = None;
    }

    /// Without any group. `is_sorted`: the tiles have changed places.
    pub fn ungroup(&mut self, is_sorted: bool) {
        self.groups.clear();
        if is_sorted {
            self.start = 0;
            self.camera = 0.0;
            self.way = None;
        }
    }

    /// Places tiles that are sorted. `labels` has the group of each one. Returns the number of groups.
    pub fn arrange(&mut self, labels: &[&[u8]], is_sorted: bool, size: Pair) -> usize {
        if is_sorted {
            self.groups.set_camera(0.0);
            self.camera = 0.0;
            self.way = None;
        }
        let style = Style {
            title: self.options.title,
            spacing: self.options.spacing,
            is_bands: self.has_bands(),
        };
        self.groups.arrange(labels, self.grid(), style);
        self.length = self.groups.length();
        self.band_way = None; // the bands are at their place
        self.band_target = self.groups.show(self.cursor);
        self.aim_band(false);
        if is_sorted {
            self.camera = self.follow(size);
        }
        self.groups.groups().len()
    }

    /// Where the grid goes to show the selected tile, when it has groups.
    fn follow(&mut self, size: Pair) -> f32 {
        let [_, top, _, bottom] = self.options.padding;
        self.groups.follow(self.cursor, size[1] - top - bottom)
    }

    pub fn group(&self, group: usize) -> (Group, &[u8]) {
        (self.groups.groups()[group], self.groups.label(group))
    }

    /// The groups whose title is on the screen.
    pub fn titles(&self, size: Pair) -> impl Iterator<Item = usize> + '_ {
        let groups = if self.has_groups() {
            self.groups.groups()
        } else {
            &[]
        };
        let is_seen = move |group: &Group| {
            let top = group.top + self.options.padding[1];
            top + self.options.title >= self.camera && top <= self.camera + size[1]
        };
        let titles = groups.iter().enumerate();
        titles.filter_map(move |(i, group)| is_seen(group).then_some(i))
    }
}

/// The tiles
impl GridView {
    /// The tiles to look at, and what to do with each one.
    pub fn prepare(&mut self, size: Pair) -> Vec<Needed> {
        if self.count == 0 || self.lines.contains(&0) {
            return Vec::new();
        }
        let (count, grid, is_loop) = (self.count, self.grid(), self.options.is_loop);
        let [first, last] = if self.has_groups() {
            self.groups.range(self.camera, size[1])
        } else {
            self.length = grid.length(count);
            grid.range(self.camera)
        };
        if is_loop {
            self.seen = None;
            let places = first.min(0)..last.max(count);
            let needed = places.filter_map(|place| {
                let item = grid.looped(place, count)?;
                let need = if !(first..=last).contains(&place) {
                    Need::Hidden
                } else if place != item {
                    Need::Twice
                } else {
                    Need::Shown
                };
                Some(Needed { item, place, need })
            });
            return needed.collect();
        }
        let seen = [first.max(0), last.min(count - 1)];

        // Those that were there and those that are now: the others are already hidden
        let old = self.seen.replace(seen).unwrap_or([0, count - 1]);
        let from = seen[0].min(old[0]).min(count - 1).max(0);
        let to = seen[1].max(old[1]).min(count - 1).max(0);
        let is_shown = |item: i32| {
            let is_near = !self.has_bands() || self.groups.is_near(item, size[0]);
            (seen[0]..=seen[1]).contains(&item) && is_near
        };
        let needed = (from..=to).map(|item| Needed {
            item,
            place: item,
            need: if is_shown(item) {
                Need::Shown
            } else {
                Need::Hidden
            },
        });
        needed.collect()
    }

    /// The middle of the tile of a place.
    pub fn place(&self, place: i32) -> Pair {
        let Options {
            tile,
            margin,
            padding,
            ..
        } = self.options;
        let group = if self.has_groups() {
            self.groups.place(place)
        } else {
            None
        };
        let corner = group.unwrap_or_else(|| {
            let cell = self.grid().cell(place, self.count);
            std::array::from_fn(|i| cell[i] as f32 * (tile[i] + margin[i]))
        });
        std::array::from_fn(|i| corner[i] + (tile[i] / 2.0 + padding[i]))
    }

    /// Where the band of a tile is, from the middle of the tile.
    pub fn band_scroll(&self, middle: f32) -> f32 {
        if !self.has_bands() {
            return 0.0;
        }
        let top = middle - self.options.tile[1] / 2.0 - self.options.padding[1];
        self.groups.scroll_at(top)
    }
}

/// The moves
impl GridView {
    /// Gives how much the list has to move.
    pub fn press_key(&mut self, key: Key) -> i32 {
        let along = usize::from(self.options.is_vertical);
        let page = self.lines[along] - 2 * EXTRA;
        // From a line to another, or in a line
        let (is_across, by) = match (key, self.options.is_vertical) {
            (Key::PageUp, _) => (true, -page),
            (Key::PageDown, _) => (true, page),
            (Key::Up, true) | (Key::Left, false) => (true, -1),
            (Key::Down, true) | (Key::Right, false) => (true, 1),
            (Key::Left, true) | (Key::Up, false) => (false, -1),
            (Key::Right, true) | (Key::Down, false) => (false, 1),
        };
        if self.has_bands() {
            // The list repeats a move of one, that `step` changes
            let step = by.abs().max(1);
            self.keys = Some(Keys { is_across, step });
            return if by < 0 { -1 } else { 1 };
        }
        match is_across {
            false => by,
            true if self.has_groups() => self.groups.by_rows(self.cursor, by) - self.cursor,
            true => by * self.grid().line(),
        }
    }

    pub fn release_keys(&mut self) {
        self.keys = None;
    }

    /// The tile to select once the list has moved by one from `last`, when the keys move bands.
    pub fn step(&mut self, last: i32) -> i32 {
        let by = self.cursor - last;
        let keys = self.keys.filter(|_| self.has_bands());
        match keys.filter(|_| (0..self.count).contains(&last) && by.abs() == 1) {
            None => self.cursor,
            Some(keys) if keys.is_across => self.groups.by_rows(last, by * keys.step),
            Some(keys) => self.groups.in_band(last, by * keys.step),
        }
    }

    /// Finds where the grid and the bands go to show the selected tile, that was `last`.
    pub fn select(&mut self, last: i32, size: Pair) {
        let grid = self.grid();
        let selection = Selection {
            cursor: self.cursor,
            last,
            start: self.start,
            count: self.count,
        };
        let start = grid.start(selection, self.options.center, self.options.is_loop);
        let old = std::mem::replace(&mut self.start, start);
        self.target = if self.has_groups() {
            self.follow(size)
        } else if start != old {
            grid.camera(start)
        } else {
            self.camera
        };
        self.band_target = self.groups.show(self.cursor);

        let by = self.cursor - last;
        self.turn = if self.options.is_loop && by.abs() == self.count - 1 {
            grid.turn(self.count) * if by < 0 { -1.0 } else { 1.0 }
        } else {
            0.0
        };
    }

    /// Goes to the selected tile.
    pub fn aim(&mut self, is_animated: bool) -> Move {
        let turn = std::mem::take(&mut self.turn);
        if is_animated {
            self.camera += turn;
        }
        if self.camera == self.target {
            // It may still go there
            return if turn == 0.0 {
                Move::Nothing
            } else {
                Move::Done
            };
        }
        if !is_animated {
            self.camera = self.target;
            self.way = None;
            return Move::Done;
        }
        let way = Way {
            from: self.camera,
            to: self.target,
        };
        if let Some(old) = self.way.replace(way) {
            self.camera = old.to;
        }
        Move::Slides
    }

    /// `time`: from 0 to 1.
    pub fn go(&mut self, time: f32) {
        if let Some(way) = self.way {
            self.camera = way.at(time);
            self.way = self.way.filter(|_| time < 1.0);
        }
    }

    /// Moves the band that has to.
    pub fn aim_band(&mut self, is_animated: bool) -> Move {
        let Some((band, to)) = self.band_target.take() else {
            return Move::Nothing;
        };
        // Only one band moves at a time
        self.groups.stop_others(band);
        let from = self.groups.groups()[band as usize].scroll;
        if !is_animated || from == to {
            self.groups.scroll_to(band, to);
            self.band_way = None;
            return Move::Done;
        }
        if let Some((old, way)) = self.band_way.replace((band, Way { from, to })) {
            self.groups.scroll_to(old, way.to);
        }
        Move::Slides
    }

    /// `time`: from 0 to 1.
    pub fn go_band(&mut self, time: f32) {
        if let Some((band, way)) = self.band_way {
            self.groups.scroll_to(band, way.at(time));
            self.band_way = self.band_way.filter(|_| time < 1.0);
        }
    }

    /// Forgets which line is the first one, to have the selected tile in the middle again.
    pub fn realign(&mut self) {
        self.start = -9999;
    }
}

/// The mouse
impl GridView {
    fn other(&self, item: i32) -> Option<i32> {
        (item != self.cursor && (0..self.count).contains(&item)).then_some(item)
    }

    /// The tile after the wheel has turned, if it changes.
    pub fn wheel(&mut self, lines: i32) -> Option<i32> {
        let is_loop = self.options.is_loop;
        let item = if self.has_groups() {
            inside(self.groups.by_rows(self.cursor, lines), self.count, is_loop)
        } else {
            let grid = self.grid();
            grid.wheeled(self.cursor, lines, self.count, is_loop)
        };
        self.other(item)
    }

    /// The tile in the middle when it is not the selected one, in a grid that keeps this one there.
    pub fn middle(&self) -> Option<i32> {
        if self.options.center == Center::Never {
            return None;
        }
        self.other(self.grid().middle(self.camera))
    }

    /// `item`: the tile that a click would start. `is_held`: the mouse is on a tile.
    pub fn press(&mut self, place: [i32; 2], item: Option<i32>, is_held: bool) {
        let band = if self.has_bands() {
            let (top, zoom) = self.screen;
            let zoom = if zoom > 0.0 { zoom } else { 1.0 };
            let y = (place[1] as f32 - top) / zoom;
            self.groups
                .band_at(y + self.camera - self.options.padding[1])
        } else {
            -1
        };
        self.press = Some(Press {
            place,
            item,
            band,
            moves_band: None,
            is_moved: false,
        });
        self.held = is_held.then_some(0);
    }

    /// True for a long click.
    pub fn hold(&mut self, elapsed: i32) -> bool {
        self.held = self.held.map(|held| held + elapsed);
        let is_long = self.held.is_some_and(|held| held >= HOLD);
        if is_long {
            self.held = None;
            self.press = None;
        }
        is_long
    }

    /// The mouse moves with its button pressed.
    pub fn drag(&mut self, place: [i32; 2]) -> Dragged {
        let has_bands = self.has_bands();
        let Some(press) = &mut self.press else {
            return Dragged::Nothing;
        };
        let by: [i32; 2] = std::array::from_fn(|i| press.place[i] - place[i]);
        let [x, y] = by.map(i32::abs);
        if has_bands && press.moves_band.is_none() {
            if x < CHOICE && y < CHOICE {
                return Dragged::Nothing; // it can still be a click
            }
            press.moves_band = Some(x > y);
        }
        press.is_moved = true;
        press.place = place;
        self.held = None;
        if has_bands && press.moves_band == Some(true) {
            let band = press.band;
            self.band_way = None;
            self.groups.drag(band, by[0]);
            return Dragged::Band;
        }

        let Options {
            center, is_loop, ..
        } = self.options;
        let by = by[usize::from(self.options.is_vertical)];
        let grid = self.grid();
        self.camera = grid.dragged(self.camera, by, self.length, center, is_loop);
        self.groups.set_camera(self.camera);
        self.way = None;
        Dragged::Grid
    }

    pub fn release(&mut self) -> Released {
        let mut released = Released {
            clicked: -1,
            cursor: self.cursor,
        };
        self.held = None;
        let Some(press) = self.press.take() else {
            return released;
        };
        if self.has_bands() && press.moves_band == Some(true) {
            if let Some((to, cursor)) = self.groups.drop(press.band, self.cursor) {
                self.band_target = Some((press.band, to));
                released.cursor = cursor;
            }
        }
        released.clicked = press.item.filter(|_| !press.is_moved).unwrap_or(-1);
        released
    }
}

impl Widget for GridView {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let size = state.place.size;
        if !canvas.shows(place, size) {
            return false;
        }
        let mut area = Rect::of_component(place, size[0], size[1]);
        let zoom = if size[1] > 0.0 {
            area.height as f32 / size[1]
        } else {
            1.0
        };
        self.screen = (area.y as f32, zoom);
        if self.options.layout == [0.0; 2] && self.is_cut {
            // The whole last row is shown
            let row = self.options.tile[1] + self.options.margin[1];
            area.height = (row * (self.lines[1] - 2 * EXTRA) as f32) as i32;
        }
        canvas.push_area(area);
        true
    }

    fn render_over(&mut self, _state: &State, _place: &Transform, canvas: &mut dyn Canvas) {
        canvas.pop_area();
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SIZE: Pair = [1000.0, 500.0];

    /// 5 columns and 5 rows on the screen
    fn view(options: Options, count: i32) -> GridView {
        let mut view = GridView {
            options: Options {
                margin: [10.0; 2],
                tile: [192.0, 92.0],
                layout: [5.0, 5.0],
                ..options
            },
            ..GridView::default()
        };
        view.set_items(count, 0);
        assert_eq!(view.measure(SIZE), [5, 5]);
        view.restart();
        view
    }

    fn bands() -> GridView {
        let options = Options {
            has_groups: true,
            has_bands: true,
            ..Options::default()
        };
        let mut view = view(options, 40);
        let labels: Vec<&[u8]> = (0..40).map(|i| [&b"a"[..], b"b"][i / 20]).collect();
        assert_eq!(view.arrange(&labels, false, SIZE), 2);
        view
    }

    #[test]
    fn tiles_to_prepare() {
        let mut grid = view(Options::default(), 100);
        assert_eq!(grid.prepare(SIZE).len(), 100);
        let needed = grid.prepare(SIZE);
        assert!(needed.iter().all(|tile| tile.need == Need::Shown));
        assert_eq!(needed.len(), 36);

        let options = Options {
            center: Center::Full,
            is_loop: true,
            ..Options::default()
        };
        let mut grid = view(options, 100);
        let needed = grid.prepare(SIZE);
        // There is an empty line between the end and the start
        assert_eq!((needed[0].item, needed[0].place), (85, -20));
        assert_eq!(needed[0].need, Need::Twice);
        assert!(GridView::default().prepare(SIZE).is_empty());
    }

    #[test]
    fn looped_tiles_before_the_first_are_drawn_again() {
        // 5 logos on one line, 6 games: the two last games are shown again before the first one.
        let mut grid = GridView {
            options: Options {
                margin: [10.0; 2],
                tile: [192.0, 92.0],
                layout: [5.0, 1.0],
                center: Center::Full,
                is_vertical: false,
                is_loop: true,
                ..Options::default()
            },
            ..GridView::default()
        };
        grid.set_items(6, 0);
        assert_eq!(grid.measure([1000.0, 100.0]), [5, 1]);
        grid.restart();
        let needed = grid.prepare([1000.0, 100.0]);
        let before: Vec<_> = needed
            .iter()
            .filter(|tile| tile.place < 0)
            .map(|tile| (tile.item, tile.place, tile.need))
            .collect();
        assert_eq!(
            before,
            [
                (2, -4, Need::Twice),
                (3, -3, Need::Twice),
                (4, -2, Need::Twice),
                (5, -1, Need::Twice)
            ]
        );
    }

    #[test]
    fn scrolls() {
        let mut grid = view(Options::default(), 100);
        let down = grid.press_key(Key::Down);
        assert_eq!((down, grid.press_key(Key::PageUp)), (5, -25));
        grid.set_items(100, 25);
        grid.select(20, SIZE);
        assert_eq!((grid.aim(true), grid.camera), (Move::Slides, 0.0));
        grid.go(0.5);
        let middle = grid.camera;
        assert!(middle > 0.0 && middle < 102.0);
        // The next tile is on the screen: the grid still goes to its place
        grid.set_items(100, 26);
        grid.select(25, SIZE);
        assert_eq!(grid.aim(true), Move::Nothing);
        grid.go(1.0);
        assert!((grid.camera - 98.4 - 10.0).abs() < 10.0);
        let end = grid.camera;
        grid.go(0.2);
        assert_eq!(grid.camera, end);
    }

    #[test]
    fn moves_of_the_bands() {
        let mut grid = bands();
        assert_eq!(grid.press_key(Key::Right), 1);
        grid.set_items(40, 5);
        assert_eq!(grid.step(4), 5);
        grid.select(4, SIZE);
        assert_eq!(grid.aim_band(true), Move::Slides);
        grid.go_band(1.0);
        let step = grid.options.tile[0] + 10.0;
        assert_eq!(grid.band_scroll(60.0), step);
        grid.press_key(Key::Down);
        grid.set_items(40, 6);
        assert_eq!(grid.step(5), 24);
        grid.release_keys();
        assert_eq!(grid.step(5), 6);
    }

    #[test]
    fn mouse() {
        let mut grid = bands();
        grid.press([100, 50], Some(0), true);
        assert_eq!(grid.drag([95, 50]), Dragged::Nothing);
        assert_eq!(grid.release().clicked, 0);
        grid.press([500, 50], Some(0), true);
        assert_eq!(grid.drag([80, 50]), Dragged::Band);
        assert_eq!(
            grid.release(),
            Released {
                clicked: -1,
                cursor: 2
            }
        );
        assert_eq!(grid.aim_band(false), Move::Done);
        grid.press([100, 50], Some(0), true);
        assert!(!grid.hold(999) && grid.hold(1) && !grid.hold(1));
        assert_eq!(grid.drag([0, 0]), Dragged::Nothing);
    }
}
