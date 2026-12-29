//! The status strip at the bottom of the screen: pads, guns, the network and the battery.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::image_layout::Corner;
use crate::shown::Shown;
use crate::status_bars::{self, Item as BarItem, ItemPlace, Side};
use crate::text_drawing::Alignment;
use crate::widget::{Canvas, Vertex, Widget};
use crate::written::{Pen, Style, Written};
use std::any::Any;
use std::rc::Rc;

/// What a pad or a gun is drawn as when its picture cannot be shown.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Shape {
    None = 0,
    Square = 1,
    Round = 2,
}

/// What the theme and the settings ask of the strip.
#[derive(Clone, Copy, Debug)]
pub struct Setup {
    pub side: Side,
    pub spacing: f32,
    pub debug_image: bool,
    /// The color that writes the text when its cache is made, before the color of the item is set.
    pub color_shift: u32,
}

/// One thing shown in the strip: a pad, a gun, the network or the battery.
pub struct Item {
    pub picture: Option<Shown>,
    pub color: u32,
    pub shape: Shape,
    /// Empty when it has no text.
    pub text: Vec<u8>,
}

struct TextCache {
    text: Vec<u8>,
    x: f32,
    written: Box<dyn Written>,
}

pub struct ActivityWidget {
    font: Option<Pen>,
    setup: Setup,
    items: Vec<Item>,
    caches: Vec<Option<TextCache>>,
    last_size: Option<Pair>,
}

impl ActivityWidget {
    pub fn new() -> Self {
        Self {
            font: None,
            setup: Setup {
                side: Side::Left,
                spacing: 0.0,
                debug_image: false,
                color_shift: 0xFFFF_FFFF,
            },
            items: Vec::new(),
            caches: Vec::new(),
            last_size: None,
        }
    }

    /// The items, the font and what the theme asks. The text caches stay while their text and their place stay the same.
    pub fn set(&mut self, font: Option<Pen>, setup: Setup, items: Vec<Item>) {
        let same_font = match (&self.font, &font) {
            (None, None) => true,
            (Some(old), Some(new)) => Rc::ptr_eq(old, new),
            _ => false,
        };
        if !same_font {
            self.font = font;
            for cache in &mut self.caches {
                *cache = None;
            }
        }
        self.setup = setup;
        self.items = items;
        self.caches.resize_with(self.items.len(), || None);
        self.caches.truncate(self.items.len());
    }

    /// Where each item is and the height of the middle of the text, as `status_bars` places them.
    fn measure(&self, size: Pair) -> (Vec<ItemPlace>, f32) {
        let mut bars = Vec::with_capacity(self.items.len());
        let mut text_y = 0.0;
        for item in &self.items {
            let width = if item.text.is_empty() {
                -1.0
            } else if let Some(font) = &self.font {
                let text_size = font.size_with(&item.text, 1.0);
                text_y = size[1] / 2.0 - text_size[1] / 2.0;
                text_size[0]
            } else {
                0.0
            };
            bars.push(BarItem {
                text: width,
                has_picture: item.picture.is_some(),
            });
        }
        (
            status_bars::place(&bars, size, self.setup.spacing, self.setup.side),
            text_y,
        )
    }
}

impl Default for ActivityWidget {
    fn default() -> Self {
        Self::new()
    }
}

impl Widget for ActivityWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let size = state.place.size;
        if !canvas.shows(&*place, size) {
            return false;
        }
        canvas.set_matrix(place);
        if self.setup.debug_image {
            canvas.rect([0.0, 0.0, size[0], size[1]], 0xFFFF_0090);
        }
        if self.last_size != Some(size) {
            self.last_size = Some(size);
            for cache in &mut self.caches {
                *cache = None;
            }
        }
        let (places, text_y) = self.measure(size);
        for (index, item) in self.items.iter().enumerate() {
            let Some(item_place) = places.get(index) else {
                continue;
            };
            let mut drew_picture = false;
            if let Some(texture) = &item.picture {
                if canvas.bind(texture) {
                    let (_, (pixel_width, pixel_height)) = texture.sizes();
                    if let Some([left, top, right, bottom]) =
                        status_bars::picture(item_place.picture, size, [pixel_width, pixel_height])
                    {
                        let color = item.color;
                        let vertices = [
                            Vertex {
                                corner: Corner {
                                    place: [left, top],
                                    texture: [0.0, 1.0],
                                },
                                color,
                            },
                            Vertex {
                                corner: Corner {
                                    place: [left, bottom],
                                    texture: [0.0, 0.0],
                                },
                                color,
                            },
                            Vertex {
                                corner: Corner {
                                    place: [right, top],
                                    texture: [1.0, 1.0],
                                },
                                color,
                            },
                            Vertex {
                                corner: Corner {
                                    place: [right, bottom],
                                    texture: [1.0, 0.0],
                                },
                                color,
                            },
                        ];
                        canvas.strip(&vertices, false);
                    }
                    drew_picture = true;
                }
            }
            if !drew_picture {
                match item.shape {
                    Shape::Round => canvas.round_rect(
                        [item_place.picture, 0.0, size[1], size[1]],
                        size[1] / 2.0,
                        item.color,
                    ),
                    Shape::Square => {
                        canvas.rect([item_place.picture, 0.0, size[1], size[1]], item.color)
                    }
                    Shape::None => {}
                }
            }
            if item.text.is_empty() {
                continue;
            }
            let Some(font) = &self.font else {
                continue;
            };
            let x = item_place.text;
            let needs_cache = match self.caches[index].as_ref() {
                Some(cache) => cache.text != item.text || cache.x != x,
                None => true,
            };
            if needs_cache {
                let style = Style {
                    place: [x, text_y],
                    width: size[0],
                    line: 1.0,
                    color: self.setup.color_shift,
                    alignment: Alignment::Left,
                };
                let written = font.write_styled(&item.text, &style);
                self.caches[index] = Some(TextCache {
                    text: item.text.clone(),
                    x,
                    written,
                });
            }
            if let Some(cache) = self.caches[index].as_mut() {
                cache.written.set_color(item.color);
                cache.written.draw();
            }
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
    use crate::shown::fake::Fake;
    use crate::written::fake::Squares;

    fn setup() -> Setup {
        Setup {
            side: Side::Left,
            spacing: 2.0,
            debug_image: false,
            color_shift: 0xFFFF_FFFF,
        }
    }

    #[test]
    fn places_shapes_and_texts() {
        let font: Pen = Rc::new(Squares(10.0));
        let picture: Shown = Fake::new(true);
        let mut widget = ActivityWidget::new();
        widget.set(
            Some(font),
            setup(),
            vec![
                Item {
                    picture: None,
                    color: 0xFF0000FF,
                    shape: Shape::Round,
                    text: Vec::new(),
                },
                Item {
                    picture: None,
                    color: 0xFF0000FF,
                    shape: Shape::Square,
                    text: b"75% ".to_vec(),
                },
                Item {
                    picture: Some(picture),
                    color: 0xFF0000FF,
                    shape: Shape::None,
                    text: Vec::new(),
                },
            ],
        );
        let (places, text_y) = widget.measure([200.0, 10.0]);
        assert_eq!(places.len(), 3);
        // Two shapes of 10.5 pixels, then the text of 4 squares of 10, then the picture of 10.5
        assert!(places[0].picture == 0.0 && places[0].text == 12.0);
        assert!((places[1].picture - 12.0).abs() < 0.01);
        assert!(places[1].text > places[1].picture);
        assert!(places[2].picture > places[1].text);
        // The text is centered on the height of the strip.
        assert!((text_y - 0.0).abs() < 0.01);
    }

    #[test]
    fn keeps_text_until_it_changes() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut widget = ActivityWidget::new();
        let item = || Item {
            picture: None,
            color: 0xFFFF_FFFF,
            shape: Shape::None,
            text: b"50%".to_vec(),
        };
        widget.set(Some(Rc::clone(&font)), setup(), vec![item()]);
        widget.caches[0] = Some(TextCache {
            text: b"50%".to_vec(),
            x: 0.0,
            written: font.write(b"50%", [0.0; 2], 0xFFFF_FFFF),
        });
        // A new set with the same font and item keeps the cache
        widget.set(Some(Rc::clone(&font)), setup(), vec![item()]);
        assert!(widget.caches[0]
            .as_ref()
            .is_some_and(|cache| cache.text == b"50%"));
        // Another font forgets it
        let other: Pen = Rc::new(Squares(12.0));
        widget.set(Some(other), setup(), vec![item()]);
        assert!(widget.caches[0].is_none());
    }
}
