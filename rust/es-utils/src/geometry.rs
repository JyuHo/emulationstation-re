//! Where things are on the screen: the moves, turns and scales of the components, and the rectangles they show in.

use std::f64::consts::FRAC_PI_2;

/// A change of place, column by column: 3 columns for the axes, and the last one for the move. The last number of each
/// column is always 0, 0, 0 and 1.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(transparent)]
pub struct Transform(pub [f32; 16]);

pub type Vector = [f32; 3];

impl Transform {
    /// Nothing changes.
    pub const IDENTITY: Self = Self([
        1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0,
    ]);

    pub(crate) fn column(&self, index: usize) -> Vector {
        std::array::from_fn(|row| self.0[index * 4 + row])
    }

    fn set_column(&mut self, index: usize, column: Vector) {
        self.0[index * 4..index * 4 + 3].copy_from_slice(&column);
    }

    /// The direction once turned and scaled, without the move.
    fn turned(&self, by: Vector) -> Vector {
        std::array::from_fn(|row| {
            self.0[row] * by[0] + self.0[4 + row] * by[1] + self.0[8 + row] * by[2]
        })
    }

    pub fn apply(&self, point: Vector) -> Vector {
        let turned = self.turned(point);
        std::array::from_fn(|row| turned[row] + self.0[12 + row])
    }

    /// `other`, then this one.
    pub fn after(&self, other: &Self) -> Self {
        let mut result = Self([0.0; 16]);
        for index in 0..3 {
            result.set_column(index, self.turned(other.column(index)));
        }
        result.set_column(3, self.apply(other.column(3)));
        result.0[15] = 1.0;
        result
    }

    pub fn translate(&mut self, by: Vector) {
        let moved = self.turned(by);
        for (row, moved) in moved.into_iter().enumerate() {
            self.0[12 + row] += moved;
        }
    }

    pub fn scale(&mut self, by: Vector) {
        for (index, by) in by.into_iter().enumerate() {
            self.set_column(index, self.column(index).map(|value| value * by));
        }
    }

    /// Turns around an axis of length 1. The angle is in radians.
    pub fn rotate(&mut self, angle: f32, axis: Vector) {
        let (sin, cos) = ((-angle).sin(), (-angle).cos());
        let [x, y, z] = axis;
        let [tx, ty, tz] = axis.map(|value| (1.0 - cos) * value);
        let [sx, sy, sz] = axis.map(|value| sin * value);
        let columns = [
            [tx * x + cos, tx * y - sz, tx * z + sy],
            [ty * x + sz, ty * y + cos, ty * z - sx],
            [tz * x - sy, tz * y + sx, tz * z + cos],
        ]
        .map(|column| self.turned(column));
        for (index, column) in columns.into_iter().enumerate() {
            self.set_column(index, column);
        }
    }

    /// Turns in the plane of the screen.
    pub fn rotate_z(&mut self, angle: f32) {
        let (sin, cos) = ((-angle).sin(), (-angle).cos());
        let (first, second) = (self.column(0), self.column(1));
        let mix = |a: f32, b: f32| std::array::from_fn(|row| first[row] * a + second[row] * b);
        self.set_column(0, mix(cos, -sin));
        self.set_column(1, mix(sin, cos));
    }

    /// Puts what is between these limits in the square of the graphics card, from -1 to 1.
    pub fn project(&mut self, x: (f32, f32), y: (f32, f32), z: (f32, f32)) {
        let middle = |(from, to): (f32, f32)| -(to + from) / (to - from);
        self.translate([middle(x), middle(y), middle(z)]);
        self.scale([2.0 / (x.1 - x.0), 2.0 / (y.1 - y.0), -2.0 / (z.1 - z.0)]);
    }

    /// The change that cancels this one. Zeros if there is none, as after a scale of 0.
    pub fn inverse(&self) -> Self {
        let m = &self.0;
        let pair = |a: usize, b: usize, c: usize, d: usize| m[a] * m[b] - m[c] * m[d];
        let last = [
            -(m[4] * pair(9, 14, 10, 13) - m[8] * pair(5, 14, 6, 13) + m[12] * pair(5, 10, 6, 9)),
            m[0] * pair(9, 14, 10, 13) - m[8] * pair(1, 14, 2, 13) + m[12] * pair(1, 10, 2, 9),
            -(m[0] * pair(5, 14, 6, 13) - m[4] * pair(1, 14, 2, 13) + m[12] * pair(1, 6, 2, 5)),
        ];
        let mut result = Self([0.0; 16]);
        result.set_column(0, [pair(5, 10, 9, 6), -pair(1, 10, 9, 2), pair(1, 6, 5, 2)]);
        result.set_column(
            1,
            [-pair(4, 10, 8, 6), pair(0, 10, 8, 2), -pair(0, 6, 4, 2)],
        );
        result.set_column(2, [pair(4, 9, 8, 5), -pair(0, 9, 8, 1), pair(0, 5, 4, 1)]);
        result.set_column(3, last);
        let size = m[0] * result.0[0] + m[4] * result.0[1] + m[8] * result.0[2];
        let by = if size == 0.0 { 0.0 } else { 1.0 / size };
        result.0.iter_mut().for_each(|value| *value *= by);
        result.0[15] = 1.0;
        result
    }

    /// Moves to whole pixels.
    pub fn round(&mut self) {
        for value in &mut self.0[12..15] {
            *value = (*value + 0.5) as i32 as f32;
        }
    }
}

/// To the nearest whole number, as `Math::round` of C++.
pub(crate) fn round(number: f32) -> i32 {
    (f64::from(number) + 0.5) as i32
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Rect {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

fn is_between(value: i32, start: i32, length: i32) -> bool {
    value >= start && value <= start + length
}

impl Rect {
    pub fn new(x: i32, y: i32, width: i32, height: i32) -> Self {
        Self {
            x,
            y,
            width,
            height,
        }
    }

    /// Only the part that is also in `other`.
    pub fn inside(self, other: Self) -> Self {
        let (x, y) = (self.x.max(other.x), self.y.max(other.y));
        let right = (self.x + self.width).min(other.x + other.width);
        let bottom = (self.y + self.height).min(other.y + other.height);
        Self::new(x, y, right - x, bottom - y)
    }

    /// Also true if they only touch each other.
    pub fn overlaps(&self, other: &Self) -> bool {
        let meet = |a: i32, a_length: i32, b: i32, b_length: i32| {
            is_between(a, b, b_length) || is_between(b, a, a_length)
        };
        meet(self.x, self.width, other.x, other.width)
            && meet(self.y, self.height, other.y, other.height)
    }

    /// The place of a component on the screen.
    pub fn of_component(transform: &Transform, width: f32, height: f32) -> Self {
        let m = &transform.0;
        Self::new(
            round(m[12]),
            round(m[13]),
            round(width * m[0]),
            round(height * m[5]),
        )
    }
}

/// The screen of ES in its window. It can be turned, and smaller than the window.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Screen {
    pub window_width: i32,
    pub window_height: i32,
    pub width: i32,
    pub height: i32,
    pub offset_x: i32,
    pub offset_y: i32,
    pub margin_x: i32,
    pub margin_y: i32,
    /// The number of quarters of a turn.
    pub turns: i32,
}

impl Screen {
    /// The place in the window of a rectangle of the screen.
    pub(crate) fn in_window(&self, rect: Rect) -> Rect {
        let (x, y) = (self.offset_x + rect.x, self.offset_y + rect.y);
        let Rect { width, height, .. } = rect;
        let (from_right, from_bottom) = (self.window_width, self.window_height);
        match self.turns {
            0 => Rect::new(x, y, width, height),
            1 => Rect::new(from_right - y - height, x, height, width),
            2 => Rect::new(
                from_right - x - width,
                from_bottom - y - height,
                width,
                height,
            ),
            3 => Rect::new(y, from_bottom - x - width, height, width),
            _ => rect,
        }
    }

    /// What can be drawn, in the window: a part of the screen, in the one that could be drawn until then. A width or a
    /// height of 0 goes to the end of the screen.
    pub fn clip(&self, mut rect: Rect, parent: Option<Rect>) -> Rect {
        if rect.width == 0 {
            rect.width = self.width - rect.x;
        }
        if rect.height == 0 {
            rect.height = self.height - rect.y;
        }
        let mut clipped = self.in_window(rect);
        if let Some(parent) = parent {
            clipped = clipped.inside(parent);
        }
        clipped.width = clipped.width.max(0);
        clipped.height = clipped.height.max(0);
        clipped
    }

    /// The same rectangle once the screen is made smaller to leave its margins, if it has both.
    pub fn leave_margins(&self, rect: Rect) -> Rect {
        if self.margin_x == 0 || self.margin_y == 0 {
            return rect;
        }
        let scale = |length: i32, margin: i32| (length - 2 * margin) as f32 / length as f32;
        let (by_x, by_y) = (
            scale(self.width, self.margin_x),
            scale(self.height, self.margin_y),
        );
        Rect::new(
            (self.margin_x as f32 + rect.x as f32 * by_x) as i32,
            (self.margin_y as f32 + rect.y as f32 * by_y) as i32,
            (rect.width as f32 * by_x) as i32,
            (rect.height as f32 * by_y) as i32,
        )
    }

    /// Whether a part of the component is on the screen, and in what can be drawn. The place is not in whole pixels.
    pub fn shows(&self, place: [f32; 4], clip: Option<Rect>) -> bool {
        let [x, y, width, height] = place;
        if (width > 0.0 && x + width <= 0.0) || (height > 0.0 && y + height <= 0.0) {
            return false;
        }
        if x == self.width as f32 || y == self.height as f32 {
            return false;
        }
        let rect = Rect::new(x as i32, y as i32, width as i32, height as i32);
        rect.overlaps(&Rect::new(0, 0, self.width, self.height))
            && clip.is_none_or(|clip| clip.overlaps(&rect))
    }

    /// The place on the screen of a point of the window, as a touch or the mouse.
    pub fn from_window(&self, x: i32, y: i32) -> (i32, i32) {
        match self.turns {
            1 => (y, self.height - x),
            2 => (self.width - x, self.height - y),
            3 => (self.width - y, x),
            _ => (x, y),
        }
    }
}

/// The shapes of a screen that the themes know, as `16/9`, by name.
const SHAPES: [(&str, f32); 20] = [
    ("1/1", 1.0),
    ("16/10", 16.0 / 10.0),
    ("16/15", 16.0 / 15.0),
    ("16/9", 16.0 / 9.0),
    ("19/12", 19.0 / 12.0),
    ("19/14", 19.0 / 14.0),
    ("2/1", 2.0),
    ("21/9", 21.0 / 9.0),
    ("3/2", 3.0 / 2.0),
    ("3/4", 3.0 / 4.0),
    ("30/17", 30.0 / 17.0),
    ("32/9", 32.0 / 9.0),
    ("4/1", 4.0),
    ("4/3", 4.0 / 3.0),
    ("5/4", 5.0 / 4.0),
    ("6/5", 6.0 / 5.0),
    ("7/9", 7.0 / 9.0),
    ("8/3", 8.0 / 3.0),
    ("8/7", 8.0 / 7.0),
    ("9/16", 9.0 / 16.0),
];

/// The name of the shape that is the closest to the one of the screen.
pub fn shape(width: i32, height: i32) -> &'static str {
    let own = if height == 0 {
        1.0
    } else {
        width as f32 / height as f32
    };
    let distance = |shape: &(&str, f32)| (own - shape.1).abs();
    SHAPES
        .iter()
        .min_by(|a, b| distance(a).total_cmp(&distance(b)))
        .map_or("", |shape| shape.0)
}

/// How much larger the texts are: what the user chose, or else more on a small screen.
pub fn font_scale(chosen: Option<f32>, width: i32, height: i32) -> f32 {
    match (chosen, width.min(height)) {
        (Some(scale), _) if scale > 0.0 && scale < 4.0 => scale,
        (_, ..320) => 1.5,
        (_, 320..720) => 1.31,
        _ => 1.0,
    }
}

/// The points of a rectangle with round corners, clockwise from the left. `add` receives each of them.
pub fn round_rect(place: [f32; 4], radius: f32, mut add: impl FnMut(f32, f32)) {
    let [x, y, width, height] = place;
    let (right, bottom) = (x + width, y + height);
    let corners = [
        (x, y + radius, 3.0 * FRAC_PI_2),
        (right - radius, y, 0.0),
        (right, bottom - radius, FRAC_PI_2),
        (x + radius, bottom, 2.0 * FRAC_PI_2),
    ];
    for (x, y, start) in corners {
        round_corner((x, y), start, radius, &mut add);
    }
}

/// The parts of each corner: enough for all the sizes.
const PARTS: u8 = 3;

/// A quarter of a circle, that starts at `from` in the direction `start`.
fn round_corner(from: (f32, f32), start: f64, radius: f32, add: &mut impl FnMut(f32, f32)) {
    let to_center = (start + FRAC_PI_2) as f32;
    let center = (
        from.0 + radius * to_center.cos(),
        from.1 + radius * to_center.sin(),
    );
    let step = (FRAC_PI_2 / f64::from(PARTS)) as f32;
    for part in 0..=PARTS {
        let angle = (start + f64::from(step) * f64::from(part)) as f32;
        add(
            center.0 + radius * angle.sin(),
            center.1 - radius * angle.cos(),
        );
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const IDENTITY: Transform = Transform::IDENTITY;

    fn placed(x: f32, y: f32, scale: f32) -> Transform {
        let mut transform = IDENTITY;
        transform.translate([x, y, 0.0]);
        transform.scale([scale, scale, 1.0]);
        transform
    }

    #[test]
    fn transforms() {
        let parent = placed(10.0, 20.0, 2.0);
        let child = parent.after(&placed(5.0, 5.0, 3.0));
        assert_eq!(child.apply([1.0, 0.0, 0.0]), [26.0, 30.0, 0.0]);
        let back = child.after(&child.inverse());
        let close = |(a, b): (&f32, &f32)| (a - b).abs() < 1e-5;
        assert!(back.0.iter().zip(&IDENTITY.0).all(close));
        assert_eq!(placed(1.0, 1.0, 0.0).inverse().0[..15], [0.0; 15]);
        let mut half = placed(1.4, 1.5, 1.0);
        half.round();
        assert_eq!(half.0[12..14], [1.0, 2.0]);
    }

    #[test]
    fn turns() {
        let mut turned = IDENTITY;
        turned.rotate_z(std::f32::consts::FRAC_PI_2);
        let mut other = IDENTITY;
        other.rotate(std::f32::consts::FRAC_PI_2, [0.0, 0.0, 1.0]);
        for transform in [turned, other] {
            let [x, y, _] = transform.apply([1.0, 0.0, 0.0]);
            assert!(x.abs() < 1e-6 && (y - 1.0).abs() < 1e-6);
        }
        // All that a turn keeps is seen with an axis that is not one of the screen
        let mut tilted = IDENTITY;
        tilted.rotate(1.0, [0.6, 0.0, 0.8]);
        let [x, y, z] = tilted.apply([1.0, 2.0, 3.0]);
        assert!((x * x + y * y + z * z - 14.0).abs() < 1e-4);
        tilted.translate([5.0, 6.0, 7.0]);
        let back = tilted.after(&tilted.inverse());
        let close = |(a, b): (&f32, &f32)| (a - b).abs() < 1e-5;
        assert!(back.0.iter().zip(&IDENTITY.0).all(close), "{back:?}");
    }

    #[test]
    fn projection() {
        let mut screen = IDENTITY;
        screen.project((0.0, 100.0), (50.0, 0.0), (-1.0, 1.0));
        assert_eq!(screen.apply([0.0, 0.0, 0.0]), [-1.0, 1.0, 0.0]);
        assert_eq!(screen.apply([100.0, 50.0, 0.0]), [1.0, -1.0, 0.0]);
    }

    fn screen(turns: i32) -> Screen {
        Screen {
            window_width: 100,
            window_height: 50,
            width: if turns % 2 == 0 { 100 } else { 50 },
            height: if turns % 2 == 0 { 50 } else { 100 },
            offset_x: 0,
            offset_y: 0,
            margin_x: 10,
            margin_y: 5,
            turns,
        }
    }

    #[test]
    fn clips() {
        let part = Rect::new(10, 5, 20, 10);
        assert_eq!(screen(0).clip(part, None), part);
        assert_eq!(screen(1).clip(part, None), Rect::new(85, 10, 10, 20));
        assert_eq!(screen(2).clip(part, None), Rect::new(70, 35, 20, 10));
        assert_eq!(screen(3).clip(part, None), Rect::new(5, 20, 10, 20));
        let all = screen(0).clip(Rect::new(10, 0, 0, 0), Some(part));
        assert_eq!(all, part);
        let none = screen(0).clip(Rect::new(80, 0, 5, 5), Some(part));
        assert_eq!((none.width, none.height), (0, 0));
        assert_eq!(screen(0).leave_margins(part), Rect::new(18, 9, 16, 8));
    }

    #[test]
    fn visible() {
        let shows = |place, clip| screen(0).shows(place, clip);
        assert!(shows([10.0, 10.0, 5.0, 5.0], None));
        assert!(!shows([-10.0, 10.0, 5.0, 5.0], None));
        assert!(!shows([-5.0, 10.0, 5.0, 5.0], None) && !shows([10.0, -5.0, 5.0, 5.0], None));
        assert!(!shows([100.0, 10.0, 5.0, 5.0], None));
        assert!(!shows([10.0, 10.0, 5.0, 5.0], Some(Rect::new(20, 0, 9, 9))));
    }

    #[test]
    fn points() {
        assert_eq!(screen(0).from_window(1, 2), (1, 2));
        assert_eq!(screen(1).from_window(1, 2), (2, 99));
        assert_eq!(screen(2).from_window(1, 2), (99, 48));
        assert_eq!(screen(3).from_window(1, 2), (48, 1));
    }

    #[test]
    fn shapes() {
        assert_eq!(shape(1920, 1080), "16/9");
        assert_eq!(shape(1280, 800), "16/10");
        assert_eq!(shape(640, 480), "4/3");
        assert_eq!(shape(640, 0), "1/1");
        assert_eq!(font_scale(None, 1920, 1080), 1.0);
        assert_eq!(font_scale(None, 640, 480), 1.31);
        assert_eq!(font_scale(Some(9.0), 320, 240), 1.5);
        assert_eq!(font_scale(Some(2.0), 320, 240), 2.0);
    }

    #[test]
    fn round_corners() {
        let mut points = Vec::new();
        round_rect([0.0, 0.0, 100.0, 50.0], 10.0, |x, y| points.push((x, y)));
        assert_eq!(points.len(), 16);
        let near = |a: (f32, f32), b: (f32, f32)| (a.0 - b.0).abs() + (a.1 - b.1).abs() < 1e-4;
        assert!(near(points[0], (0.0, 10.0)) && near(points[3], (10.0, 0.0)));
        assert!(near(points[8], (100.0, 40.0)) && near(points[15], (0.0, 40.0)));
    }
}
