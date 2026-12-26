//! A tile of a grid of games: the place of its picture, its label and its background, and the way from the look of a
//! tile to the one of the selected tile.

#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Tile {
    pub size: [f32; 2],
    /// Left, top, right, bottom
    pub padding: [f32; 4],
    /// As a part of the height of the tile
    pub label: f32,
    /// The label is under the picture, not over it
    pub is_label_apart: bool,
    /// The game has no picture: a drawing takes its place
    pub is_default_picture: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct TilePlaces {
    /// Of the picture
    pub place: [f32; 2],
    pub size: [f32; 2],
    pub label_height: f32,
    /// What the label takes under the picture
    pub label_room: f32,
    /// Under the picture, with the label
    pub bottom: f32,
}

impl Tile {
    pub fn places(&self) -> TilePlaces {
        let [left, top, right, bottom] = self.padding;
        let label_height = (self.size[1] * self.label).trunc();
        let label_room = if self.is_label_apart {
            label_height
        } else {
            0.0
        };
        let bottom = bottom.max(label_room);

        let mut x = left;
        let mut width = self.size[0] - left - right;
        if self.is_default_picture {
            x = (f64::from(x) + f64::from(width) * 0.05) as f32;
            width = (f64::from(width) * 0.90) as f32;
        }
        TilePlaces {
            place: [x, top],
            size: [width, self.size[1] - top - bottom],
            label_height,
            label_room,
            bottom,
        }
    }
}

/// What the background of a tile goes around.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Around {
    Tile,
    /// The tile without its label
    TileWithoutLabel,
    Picture,
}

/// The place then the size of the background. `padding`: left and top, of a selected tile.
pub fn background(
    tile: [f32; 2],
    places: &TilePlaces,
    top: f32,
    padding: [f32; 2],
    around: Around,
) -> [f32; 4] {
    match around {
        Around::Tile => [0.0, 0.0, tile[0], tile[1]],
        Around::TileWithoutLabel => [0.0, 0.0, tile[0], tile[1] - places.bottom + top],
        Around::Picture => [
            places.place[0] - padding[0],
            places.place[1] - padding[1],
            places.size[0] + 2.0 * padding[0],
            places.size[1] + 2.0 * padding[1],
        ],
    }
}

/// `part` goes from 0 (`from`) to 1 (`to`).
fn mix_number(from: f32, to: f32, part: f32) -> f32 {
    (f64::from(from) * (1.0 - f64::from(part)) + f64::from(to * part)) as f32
}

/// The background that goes from the tile that was selected (`start`) to the new one, that is at `tile`: its place
/// from this tile.
pub fn slide(start: [f32; 2], tile: [f32; 2], background: [f32; 2], part: f32) -> [f32; 2] {
    std::array::from_fn(|axis| {
        mix_number(start[axis], tile[axis] + background[axis], part) - tile[axis]
    })
}

/// Between two sizes, two places... `from` becomes the result.
pub fn mix(from: &mut [f32], to: &[f32], part: f32) {
    if from == to || part == 0.0 {
        return;
    }
    for (from, to) in from.iter_mut().zip(to) {
        *from = if part == 1.0 {
            *to
        } else {
            mix_number(*from, *to, part)
        };
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const TILE: Tile = Tile {
        size: [200.0, 101.0],
        padding: [10.0, 5.0, 20.0, 4.0],
        label: 0.25,
        is_label_apart: true,
        is_default_picture: false,
    };

    #[test]
    fn picture_and_label() {
        let places = TILE.places();
        assert_eq!((places.place, places.size), ([10.0, 5.0], [170.0, 71.0]));
        assert_eq!(
            (places.label_height, places.label_room, places.bottom),
            (25.0, 25.0, 25.0)
        );

        let over = Tile {
            is_label_apart: false,
            ..TILE
        }
        .places();
        assert_eq!(
            (over.size[1], over.label_height, over.label_room),
            (92.0, 25.0, 0.0)
        );
        let drawing = Tile {
            is_default_picture: true,
            ..TILE
        }
        .places();
        assert_eq!((drawing.place, drawing.size), ([18.5, 5.0], [153.0, 71.0]));
    }

    #[test]
    fn backgrounds() {
        let places = TILE.places();
        let around = |around| background(TILE.size, &places, 5.0, [3.0, 2.0], around);
        assert_eq!(around(Around::Tile), [0.0, 0.0, 200.0, 101.0]);
        assert_eq!(around(Around::TileWithoutLabel), [0.0, 0.0, 200.0, 81.0]);
        assert_eq!(around(Around::Picture), [7.0, 3.0, 176.0, 75.0]);
        assert_eq!(
            slide([100.0, 0.0], [300.0, 0.0], [8.0, 4.0], 0.5),
            [-96.0, 2.0]
        );
        assert_eq!(
            slide([100.0, 0.0], [300.0, 0.0], [8.0, 4.0], 1.0),
            [8.0, 4.0]
        );
    }

    #[test]
    fn mixes() {
        let mixed = |part| {
            let mut numbers = [0.0, 10.0];
            mix(&mut numbers, &[1.0, 30.0], part);
            numbers
        };
        assert_eq!(
            (mixed(0.0), mixed(0.25), mixed(1.0)),
            ([0.0, 10.0], [0.25, 15.0], [1.0, 30.0])
        );
    }
}
