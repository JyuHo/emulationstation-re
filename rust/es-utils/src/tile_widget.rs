//! A tile of a grid of games: its looks, and the way from one to another when it is selected or when its video starts.
//! Its parts are placed by [`grid_tile`](crate::grid_tile), and drawn by C++.

use crate::animation::mix_colors;
use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::{Rect, Transform};
use crate::grid_tile::{background, mix, slide, Around, Tile, TilePlaces};
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// How a picture takes the size that is asked.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Fit {
    /// The largest that goes in it, with its shape.
    Inside,
    /// The smallest that covers it, with its shape.
    Cover,
    /// Its shape changes.
    Stretch,
    /// Asked by a theme, but unknown.
    Other,
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct PictureLook {
    pub place: Pair,
    pub size: Pair,
    pub origin: Pair,
    pub reflection: Pair,
    pub color: u32,
    pub color_end: u32,
    pub round_corners: f32,
    pub fit: Fit,
    /// Whether the theme has this picture.
    pub is_there: bool,
}

const PICTURE: PictureLook = PictureLook {
    place: [0.5; 2],
    size: [1.0; 2],
    origin: [0.5; 2],
    reflection: [0.0; 2],
    color: 0xFFFF_FFFF,
    color_end: 0xFFFF_FFFF,
    round_corners: 0.0,
    fit: Fit::Inside,
    is_there: false,
};

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct LabelLook {
    /// Less than 0 to put it under the picture.
    pub place: Pair,
    pub size: Pair,
    pub color: u32,
    pub back_color: u32,
    pub glow_color: u32,
    pub glow_size: f32,
    /// As a part of the screen.
    pub font_size: f32,
    pub auto_scroll: bool,
    pub is_there: bool,
    pub is_visible: bool,
}

const LABEL: LabelLook = LabelLook {
    place: [-1.0; 2],
    size: [1.0, 0.3],
    color: 0xFFFF_FFFF,
    back_color: 0,
    glow_color: 0,
    glow_size: 0.0,
    font_size: 0.0,
    auto_scroll: false,
    is_there: false,
    is_visible: false,
};

/// The pictures of a tile: the one of the game, its logo, the marks of the favorites and of the achievements, and what
/// is over them.
pub const PICTURES: usize = 5;

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Look {
    pub size: Pair,
    /// Left, top, right, bottom.
    pub padding: Area,
    pub label: LabelLook,
    pub pictures: [PictureLook; PICTURES],
    /// The background goes around the picture, not around the tile.
    pub is_around_picture: bool,
}

const LOOK: Look = Look {
    size: [0.0; 2],
    padding: [16.0; 4],
    label: LABEL,
    pictures: [PICTURE; PICTURES],
    is_around_picture: false,
};

/// Of the looks of a tile.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Default,
    Selected,
    /// Selected, once its video plays.
    Video,
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Options {
    /// In the order of [`Kind`].
    pub looks: [Look; 3],
    /// The label is over the picture.
    pub is_label_merged: bool,
    /// The game has no picture: a drawing takes its place.
    pub is_default_picture: bool,
    /// The theme draws the tile with its own components.
    pub has_template: bool,
}

impl Options {
    fn look(&self, kind: Kind) -> &Look {
        &self.looks[kind as usize]
    }
}

/// The video of the tile.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Video {
    pub is_there: bool,
    pub is_playing: bool,
    /// It appears, from 0 to 1.
    pub is_fading: bool,
    pub fade: f32,
    /// Whether the player wants animations.
    pub is_animated: bool,
}

/// The look of a tile at a time.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Current {
    pub look: Look,
    pub places: TilePlaces,
    /// The look that has what is not a number: the background, the font.
    pub kind: Kind,
    /// The ones that have the shaders of the pictures.
    pub shaders: [Kind; PICTURES],
}

/// Fast, then slower.
fn ease(time: f32) -> f32 {
    let time = time - 1.0;
    (time * time * time + 1.0).clamp(0.0, 1.0)
}

fn mix_pictures(look: &mut PictureLook, from: &PictureLook, to: &PictureLook, part: f32) {
    let shown = *look;
    *look = *from;
    for (now, to) in [
        (&mut look.place, &to.place),
        (&mut look.size, &to.size),
        (&mut look.origin, &to.origin),
        (&mut look.reflection, &to.reflection),
    ] {
        mix(now, to, part);
    }
    mix(
        std::slice::from_mut(&mut look.round_corners),
        &[to.round_corners],
        part,
    );
    look.color = mix_colors(from.color, to.color, part);
    look.color_end = mix_colors(from.color_end, to.color_end, part);
    (look.fit, look.is_there) = (shown.fit, shown.is_there);
}

fn mix_labels(look: &mut LabelLook, from: &LabelLook, to: &LabelLook, part: f32) {
    let shown = *look;
    *look = *from;
    mix(&mut look.place, &to.place, part);
    mix(&mut look.size, &to.size, part);
    let mut sizes = [from.glow_size, from.font_size];
    for (size, to) in sizes.iter_mut().zip([to.glow_size, to.font_size]) {
        mix(std::slice::from_mut(size), &[to], part);
    }
    [look.glow_size, look.font_size] = sizes;
    look.color = mix_colors(from.color, to.color, part);
    look.back_color = mix_colors(from.back_color, to.back_color, part);
    look.glow_color = mix_colors(from.glow_color, to.glow_color, part);
    look.auto_scroll = shown.auto_scroll;
    (look.is_there, look.is_visible) = (shown.is_there, shown.is_visible);
}

pub struct TileView {
    pub options: Options,
    video: Video,
    pub is_selected: bool,
    /// How much it is selected, from 0 to 1.
    zoom: f32,
    /// Where the background comes from.
    start: Option<Pair>,
    pub current: Current,
    /// Whether only a part of the picture is drawn.
    is_cut: bool,
}

impl Default for TileView {
    fn default() -> Self {
        Self {
            options: Options {
                looks: [LOOK; 3],
                is_label_merged: false,
                is_default_picture: false,
                has_template: false,
            },
            video: Video::default(),
            is_selected: false,
            zoom: 1.0,
            start: None,
            current: Current {
                look: LOOK,
                places: TilePlaces::default(),
                kind: Kind::Default,
                shaders: [Kind::Default; PICTURES],
            },
            is_cut: false,
        }
    }
}

impl TileView {
    /// The looks before those of the theme. `size`: of a tile that is not selected.
    pub fn reset(&mut self, size: Pair) {
        let selected = Look {
            size: size.map(|size| size * 1.2),
            ..LOOK
        };
        let mut default = Look { size, ..LOOK };
        default.pictures[0].color = 0xFFFF_FFDD;
        default.pictures[0].color_end = 0xFFFF_FFDD;
        self.options.looks = [default, selected, selected];
    }

    /// To call before the other functions when the video may have changed.
    pub fn watch(&mut self, video: Video) {
        self.video = video;
    }

    /// `start`: where the background comes from, when it moves.
    pub fn select(&mut self, is_selected: bool, start: Option<Pair>) {
        self.is_selected = is_selected;
        self.start = start;
    }

    /// Returns whether it changes.
    pub fn set_zoom(&mut self, zoom: f32) -> bool {
        std::mem::replace(&mut self.zoom, zoom) != zoom
    }

    /// At a time from 0 to 1 of the selection, or of its end. Returns whether it changes.
    pub fn go(&mut self, time: f32) -> bool {
        let part = ease(time);
        self.set_zoom(if self.is_selected { part } else { 1.0 - part })
    }

    fn shown(&self) -> Kind {
        if self.is_selected {
            Kind::Selected
        } else {
            Kind::Default
        }
    }

    /// The look to draw, whatever the animations.
    fn kind(&self) -> Kind {
        let video = &self.video;
        let is_fading = video.is_fading && video.is_animated;
        let is_video = video.is_there && video.is_playing && !is_fading;
        if self.is_selected && is_video {
            Kind::Video
        } else {
            self.shown()
        }
    }

    pub fn fit(&self) -> Fit {
        self.options.look(self.kind()).pictures[0].fit
    }

    /// Between two looks: how far it is from the first one. None when there is a single one.
    fn way(&self) -> Result<Kind, (Kind, Kind, f32)> {
        let video = &self.video;
        let is_still = self.zoom == 0.0 || self.zoom == 1.0;
        if is_still && (!self.is_selected || video.is_there && !video.is_playing) {
            return Ok(self.shown());
        }
        if self.is_selected && video.is_there && video.is_playing {
            if !video.is_fading || !video.is_animated {
                return Ok(Kind::Video);
            }
            return Err((Kind::Selected, Kind::Video, ease(video.fade)));
        }
        Err((Kind::Default, Kind::Selected, self.zoom))
    }

    /// Finds the look at this time, and the place of the picture.
    pub fn update(&mut self) -> &Current {
        let kind = match self.way() {
            Ok(kind) => {
                self.current.look = *self.options.look(kind);
                self.current.shaders = [kind; PICTURES];
                kind
            }
            Err((from, to, part)) => {
                let kind = self.shown();
                self.mix(kind, (from, to), part);
                kind
            }
        };
        self.current.kind = kind;

        let look = &self.current.look;
        let tile = Tile {
            size: look.size,
            padding: look.padding,
            label: look.label.size[1],
            is_label_apart: look.label.is_visible
                && !self.options.is_label_merged
                && look.label.size[0] != 0.0,
            is_default_picture: self.options.is_default_picture && look.pictures[0].is_there,
        };
        self.current.places = tile.places();
        &self.current
    }

    fn mix(&mut self, kind: Kind, (first, second): (Kind, Kind), part: f32) {
        let mut look = *self.options.look(kind);
        let (from, to) = (self.options.look(first), self.options.look(second));
        look.size = from.size;
        mix(&mut look.size, &to.size, part);
        look.padding = from.padding;
        mix(&mut look.padding, &to.padding, part);
        if from.label.is_there {
            mix_labels(&mut look.label, &from.label, &to.label, part);
        }
        let mut shaders = [kind; PICTURES];
        for (i, shader) in shaders.iter_mut().enumerate() {
            let (from, to) = (&from.pictures[i], &to.pictures[i]);
            if from.is_there {
                mix_pictures(&mut look.pictures[i], from, to, part);
                *shader = if part >= 0.02 { second } else { first };
            }
        }
        (self.current.look, self.current.shaders) = (look, shaders);
    }

    /// When the picture has found its own size. `area`: its left, its top and its size.
    pub fn set_picture(&mut self, [left, top, width, height]: Area) {
        self.current.places.place = [left, top];
        self.current.places.size = [width, height];
    }

    /// The place then the size of the label. `picture`: the middle of the picture, then its size. None when it is not
    /// there.
    pub fn label(&self, tile: Pair, picture: Area) -> Option<Area> {
        let Current { look, places, .. } = &self.current;
        let label = &look.label;
        if !label.is_visible {
            let part = |size: f32, part: f64| (f64::from(size) * part) as f32;
            let left = |size: f32, part: f64| (f64::from(size) - f64::from(size) * part) as f32;
            return self.options.is_default_picture.then(|| {
                [
                    part(tile[0], 0.1),
                    part(tile[1], 0.2),
                    left(tile[0], 0.2),
                    left(tile[1], 0.3),
                ]
            });
        }
        let is_merged = self.options.is_label_merged;
        let room: Pair = if is_merged {
            std::array::from_fn(|i| tile[i] - places.place[i])
        } else {
            tile
        };
        let height = places.label_height;
        Some(if label.place[0] >= 0.0 {
            [
                label.place[0] * room[0],
                label.place[1] * room[1],
                label.size[0] * room[0],
                label.size[1] * room[1],
            ]
        } else if look.padding[0] == 0.0 && !is_merged {
            let [middle, _, width, bottom] = picture;
            [middle - width / 2.0, bottom, width, height]
        } else {
            [0.0, room[1] - height, look.size[0], height]
        })
    }

    /// The middle then the size of the video.
    pub fn video(&self) -> Area {
        let Current { look, places, .. } = &self.current;
        let [width, height] = places.size;
        if look.pictures[0].fit != Fit::Stretch {
            let [left, top] = places.place;
            return [left + width / 2.0, top + height / 2.0, width, height];
        }
        [
            look.size[0] / 2.0,
            (look.size[1] - places.label_room) / 2.0,
            width,
            look.size[1] - look.padding[1] - places.bottom,
        ]
    }

    /// The place then the size of the background. `tile`: the place of the tile. `has_picture`: it is not empty.
    pub fn background(&self, tile: Pair, has_picture: bool) -> Area {
        let Current { look, places, .. } = &self.current;
        let around = if !has_picture || !look.is_around_picture {
            Around::Tile
        } else if look.pictures[0].fit != Fit::Cover {
            Around::Picture
        } else if !self.options.is_label_merged && look.label.is_visible {
            Around::TileWithoutLabel
        } else {
            Around::Tile
        };
        let [left, top, ..] = self.options.look(Kind::Selected).padding;
        let area = background(look.size, places, look.padding[1], [left, top], around);
        // From a border of the screen, it does not move
        let start = self
            .start
            .filter(|[x, y]| self.is_selected && self.zoom != 1.0 && *x != 0.0 && *y != 0.0);
        let [x, y, width, height] = area;
        start.map_or(area, |start| {
            let [x, y] = slide(start, tile, [x, y], self.zoom);
            [x, y, width, height]
        })
    }

    /// The background appears when it does not come from another tile.
    pub fn background_opacity(&self) -> u8 {
        let is_moving = self.start.is_some_and(|start| start != [0.0; 2]);
        if self.is_selected && !is_moving && self.zoom != 1.0 {
            (self.zoom * 255.0) as u8
        } else {
            255
        }
    }

    /// The part of the tile where the picture is, when it covers it: its left, its top and its size.
    fn picture_area(&self, tile: Pair) -> Option<Area> {
        let look = self.options.look(self.kind());
        let is_cover = look.pictures[0].fit == Fit::Cover;
        if !is_cover || self.options.is_default_picture || self.options.has_template {
            return None;
        }
        let [left, top, ..] = look.padding;
        let mut bottom = top;
        if look.label.is_visible && !self.options.is_label_merged {
            bottom = (top as i32).max((tile[1] * look.label.size[1]) as i32) as f32;
        }
        Some([left, top, tile[0] - 2.0 * left, tile[1] - top - bottom])
    }

    /// Ends the part of the picture. `has_label`: the label is drawn. Returns whether it ends now.
    pub fn end_picture(&mut self, has_label: bool) -> bool {
        let ends = self.is_cut && has_label == self.options.is_label_merged;
        self.is_cut &= !ends;
        ends
    }
}

impl Widget for TileView {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let size = state.place.size;
        let is_turned = state.place.rotation != 0.0 || place.0[1] != 0.0;
        if !is_turned && !canvas.shows(place, size) {
            return false;
        }
        let area = self.picture_area(size);
        self.is_cut = area.is_some();
        if let Some([left, top, width, height]) = area {
            let mut corner = *place;
            corner.translate([left, top, 0.0]);
            canvas.push_area(Rect::of_component(&corner, width, height));
        }
        true
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tile() -> TileView {
        let mut tile = TileView::default();
        tile.reset([100.0, 200.0]);
        tile
    }

    #[test]
    fn selection() {
        let mut tile = tile();
        assert_eq!(tile.update().look.size, [100.0, 200.0]);
        tile.select(true, None);
        assert!(tile.go(0.0) && !tile.go(0.0));
        assert_eq!(tile.update().look.size, [100.0, 200.0]);
        assert_eq!(tile.background_opacity(), 0);
        tile.go(0.5);
        assert_eq!(tile.update().look.size.map(f32::round), [118.0, 235.0]);
        assert_eq!(tile.current.kind, Kind::Selected);
        tile.go(1.0);
        assert_eq!(tile.update().look.size.map(f32::round), [120.0, 240.0]);
        assert_eq!(tile.background_opacity(), 255);
        tile.select(false, None);
        tile.go(0.5);
        assert_eq!(tile.update().look.size.map(f32::floor), [102.0, 205.0]);
    }

    #[test]
    fn video() {
        let mut tile = tile();
        tile.options.looks[Kind::Video as usize].size = [200.0, 240.0];
        tile.select(true, None);
        let mut video = Video {
            is_there: true,
            is_playing: true,
            is_fading: true,
            fade: 0.5,
            is_animated: true,
        };
        tile.watch(video);
        assert_eq!(tile.update().look.size.map(f32::round), [190.0, 240.0]);
        assert_eq!(tile.kind(), Kind::Selected);
        video.is_fading = false;
        tile.watch(video);
        assert_eq!(tile.update().look.size, [200.0, 240.0]);
        assert_eq!((tile.current.kind, tile.kind()), (Kind::Video, Kind::Video));
    }

    #[test]
    fn parts() {
        let mut tile = tile();
        tile.options.looks[0].label.is_visible = true;
        tile.update();
        let picture = [50.0, 60.0, 40.0, 30.0];
        assert_eq!(
            tile.label([100.0, 200.0], picture),
            Some([0.0, 140.0, 100.0, 60.0])
        );
        tile.options.looks[0].padding = [0.0; 4];
        tile.update();
        assert_eq!(
            tile.label([100.0, 200.0], picture),
            Some([30.0, 30.0, 40.0, 60.0])
        );
        assert_eq!(tile.video(), [50.0, 70.0, 100.0, 140.0]);
        tile.options.looks[0].is_around_picture = true;
        tile.update();
        assert_eq!(
            tile.background([0.0; 2], true),
            [-16.0, -16.0, 132.0, 172.0]
        );
        assert_eq!(tile.background([0.0; 2], false), [0.0, 0.0, 100.0, 200.0]);
        assert_eq!(tile.picture_area([100.0, 200.0]), None);
        tile.options.looks[0].pictures[0].fit = Fit::Cover;
        assert_eq!(
            tile.picture_area([100.0, 200.0]),
            Some([0.0, 0.0, 100.0, 140.0])
        );
    }
}
