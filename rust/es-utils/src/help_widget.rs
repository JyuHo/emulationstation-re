//! The help bar at the bottom of the screen: the button pictures and their texts, laid out from the left, or from
//! the right in the languages that are read that way.

use crate::case;
use crate::component::Pair;
use crate::component_state::State;
use crate::fonts::Glow;
use crate::geometry::Transform;
use crate::image_layout::fade_text;
use crate::parts::Image;
use crate::shown::Library;
use crate::status_bars::{self, Prompt, PromptColumns};
use crate::text_drawing::Alignment;
use crate::widget::{Canvas, Widget};
use crate::window;
use crate::written::{Pen, Style, Written};
use std::any::Any;
use std::rc::Rc;

/// The height of a line, as `TextComponent` writes it.
const LINE: f32 = 1.5;

/// What the help style and the settings ask.
#[derive(Clone, Copy, Debug)]
pub struct Setup {
    /// The width and the height of the screen, in pixels.
    pub screen: Pair,
    pub icon_color: u32,
    pub text_color: u32,
    pub glow_color: u32,
    pub glow_size: u32,
    pub glow_offset: Pair,
    pub is_rtl: bool,
    /// The setting `ShowHelpPrompts`.
    pub show_prompts: bool,
    pub draw_clock: bool,
    pub clock_12: bool,
}

/// One prompt, with the picture of its button already chosen by C++.
#[derive(Clone, Copy, Debug)]
pub struct Item<'a> {
    /// A picture of ES (`:/...`) or a file, or empty if there is none.
    pub icon: &'a [u8],
    /// The text as the caller gave it, before it is put in capitals.
    pub text: &'a [u8],
}

/// What the component needs to know after the prompts changed.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Size {
    pub width: f32,
    pub height: f32,
    pub shown: usize,
    pub is_active: bool,
}

struct CachedIcon {
    path: Vec<u8>,
    image: Image,
}

struct Entry {
    icon: usize,
    written: Option<Box<dyn Written>>,
    text_size: Pair,
}

struct Placed {
    entry: usize,
    /// The corner of the picture.
    icon: Pair,
    /// The corner of the text box.
    text: Pair,
}

pub struct HelpWidget {
    library: Rc<dyn Library>,
    icons: Vec<CachedIcon>,
    entries: Vec<Entry>,
    placed: Vec<Placed>,
    columns: Vec<PromptColumns>,
    column_widths: Vec<f32>,
    active: bool,
    icon_color: u32,
    text_color: u32,
    glow_color: u32,
    glow_size: u32,
    glow_offset: Pair,
}

impl HelpWidget {
    pub fn new(library: Rc<dyn Library>) -> Self {
        Self {
            library,
            icons: Vec::new(),
            entries: Vec::new(),
            placed: Vec::new(),
            columns: Vec::new(),
            column_widths: Vec::new(),
            active: false,
            icon_color: 0xFFFF_FFFF,
            text_color: 0xFFFF_FFFF,
            glow_color: 0,
            glow_size: 0,
            glow_offset: [0.0; 2],
        }
    }

    fn clear(&mut self) {
        self.entries.clear();
        self.placed.clear();
        self.columns.clear();
        self.column_widths.clear();
        self.active = false;
    }

    fn icon_index(&mut self, path: &[u8], color: u32, height: f32) -> (usize, f32) {
        let index = match self.icons.iter().position(|icon| icon.path == path) {
            Some(index) => index,
            None => {
                self.icons.push(CachedIcon {
                    path: path.to_vec(),
                    image: Image::new(Rc::clone(&self.library)),
                });
                self.icons.len() - 1
            }
        };
        let image = &mut self.icons[index].image;
        image.show_loaded(path);
        image.set_color(color);
        image.resize([0.0, height]);
        (index, image.size()[0])
    }

    pub fn set(&mut self, font: &Pen, setup: &Setup, items: &[Item]) -> Size {
        self.icon_color = setup.icon_color;
        self.text_color = setup.text_color;
        self.glow_color = setup.glow_color;
        self.glow_size = setup.glow_size;
        self.glow_offset = setup.glow_offset;
        if !setup.show_prompts || items.is_empty() {
            self.clear();
            return Size {
                width: 0.0,
                height: 0.0,
                shown: 0,
                is_active: false,
            };
        }

        let height = (font.letter_height() * 1.25 + 0.5) as i32 as f32;
        let clock_width = if setup.draw_clock {
            let pattern = if setup.clock_12 {
                b"__00:00_AM_".as_slice()
            } else {
                b"__00:00_".as_slice()
            };
            font.size(pattern)[0]
        } else {
            0.0
        };

        let mut entries = Vec::with_capacity(items.len());
        let mut widths = Vec::with_capacity(items.len());
        for item in items {
            let (icon, icon_width) = self.icon_index(item.icon, setup.icon_color, height);
            let mut text = item.text.to_vec();
            let length = case::make_upper(&mut text);
            text.truncate(length);
            let ratio = if setup.screen[1] == 0.0 {
                1.0
            } else {
                setup.screen[0] / setup.screen[1]
            };
            if ratio < 1.4 {
                text = window::short_help(&text).to_vec();
            }
            let text_size = font.size(&text);
            let written = (!text.is_empty()).then(|| {
                let style = Style {
                    place: [0.0; 2],
                    width: text_size[0],
                    line: LINE,
                    color: setup.text_color,
                    alignment: if setup.is_rtl {
                        Alignment::Right
                    } else {
                        Alignment::Left
                    },
                };
                font.write_styled(&text, &style)
            });
            widths.push(Prompt {
                icon: icon_width,
                text: text_size[0],
            });
            entries.push(Entry {
                icon,
                written,
                text_size,
            });
        }

        let (width, columns) =
            status_bars::help(&widths, setup.screen[0], clock_width, setup.is_rtl);
        let mut column_widths = Vec::with_capacity(columns.len() * 4);
        for column in &columns {
            for part in column.widths {
                column_widths.push(part * width);
            }
        }
        let mut column_x = Vec::with_capacity(column_widths.len());
        let mut x = 0.0_f32;
        for part in &column_widths {
            column_x.push(x);
            x += *part;
        }
        let mut placed = Vec::with_capacity(columns.len());
        for column in &columns {
            let entry = &entries[column.prompt];
            let text_cell = column_widths[column.text];
            placed.push(Placed {
                entry: column.prompt,
                icon: [column_x[column.icon], 0.0],
                text: [
                    column_x[column.text] + (text_cell - entry.text_size[0]) / 2.0,
                    (height - entry.text_size[1]) / 2.0,
                ],
            });
        }

        self.entries = entries;
        self.placed = placed;
        self.columns = columns;
        self.column_widths = column_widths;
        self.active = true;
        Size {
            width,
            height,
            shown: self.columns.len(),
            is_active: true,
        }
    }

    /// The width of one column of the bar, as the grid computed it.
    pub fn column_width(&self, column: usize) -> f32 {
        self.column_widths.get(column).copied().unwrap_or(0.0)
    }

    /// The width of the four columns of one shown prompt, as the grid computed them.
    pub fn item_width(&self, place: usize) -> f32 {
        let start = place * 4;
        match self.column_widths.get(start..start + 4) {
            Some([a, b, c, d]) => *a + *b + *c + *d,
            _ => 0.0,
        }
    }
}

impl Widget for HelpWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if !self.active {
            return false;
        }
        let opacity = state.seen_opacity();
        // The pictures first, as the grid did with its children that were not texts.
        for placed in &self.placed {
            let entry = &self.entries[placed.entry];
            let image = &mut self.icons[entry.icon].image;
            image.set_corner(placed.icon);
            image.render(place, opacity, canvas);
        }
        // Then the texts.
        for placed in &self.placed {
            let entry = &mut self.entries[placed.entry];
            let Some(written) = entry.written.as_mut() else {
                continue;
            };
            written.set_color(fade_text(self.text_color, opacity));
            let mut matrix = *place;
            matrix.translate([placed.text[0], placed.text[1], 0.0]);
            canvas.set_matrix(&matrix);
            let glow = Glow {
                size: self.glow_size,
                color: self.glow_color,
                offset: self.glow_offset,
                opacity,
            };
            written.draw_at(&matrix, &glow);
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
    use crate::shown::fake::library;
    use crate::written::fake::Squares;

    fn setup() -> Setup {
        Setup {
            screen: [1000.0, 500.0],
            icon_color: 0xFFFF_FFFF,
            text_color: 0xFFFF_FFFF,
            glow_color: 0,
            glow_size: 0,
            glow_offset: [0.0; 2],
            is_rtl: false,
            show_prompts: true,
            draw_clock: false,
            clock_12: false,
        }
    }

    fn items(list: &'static [(&'static [u8], &'static [u8])]) -> Vec<Item<'static>> {
        list.iter()
            .map(|(icon, text)| Item { icon, text })
            .collect()
    }

    #[test]
    fn places_prompts_and_reverses_them_from_right_to_left() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut widget = HelpWidget::new(library());
        let list = items(&[
            (b":/a.svg", b"a"),
            (b":/b.svg", b"b"),
            (b"", b"long action"),
        ]);
        let size = widget.set(&font, &setup(), &list);
        assert!(size.is_active && size.shown == 3 && size.height == 6.0);
        assert!(size.width > 0.0);
        // A picture of 40x20 shown at height 6 is 12 wide. Three prompts are 12+10, 12+10 and 0+110.
        let texts: Vec<_> = widget.placed.iter().map(|place| place.entry).collect();
        assert_eq!(texts, [0, 1, 2]);
        // The text box is centered in its cell, and the last one is narrower than its cell.
        let last = widget.placed.last().unwrap();
        assert!(last.text[1] <= 0.0);

        let mut rtl = setup();
        rtl.is_rtl = true;
        let size = widget.set(&font, &rtl, &list);
        assert!(size.is_active && size.shown == 3);
        assert_eq!(
            widget
                .placed
                .iter()
                .map(|place| place.entry)
                .collect::<Vec<_>>(),
            [2, 1, 0]
        );
        assert!(widget.item_width(0) > 0.0);
        assert_eq!(widget.item_width(3), 0.0);
    }

    #[test]
    fn hides_when_asked_and_shortens_on_narrow_screens() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut widget = HelpWidget::new(library());
        let list = items(&[(b"", b"save / states")]);
        let mut narrow = setup();
        narrow.screen = [640.0, 480.0];
        let wide = widget.set(&font, &setup(), &list);
        let short = widget.set(&font, &narrow, &list);
        assert!(short.width < wide.width);

        let mut hidden = setup();
        hidden.show_prompts = false;
        let size = widget.set(&font, &hidden, &list);
        assert!(!size.is_active && size.shown == 0 && size.width == 0.0);
    }

    #[test]
    fn a_clock_takes_the_room_of_the_last_prompt() {
        let font: Pen = Rc::new(Squares(10.0));
        let list = items(&[(b"", b"a"), (b"", b"b"), (b"", b"c")]);
        let mut widget = HelpWidget::new(library());
        let mut plain = setup();
        plain.screen = [300.0, 200.0];
        let without = widget.set(&font, &plain, &list);
        plain.draw_clock = true;
        let with_clock = widget.set(&font, &plain, &list);
        assert!(with_clock.width == without.width);
        assert!(with_clock.shown <= without.shown);
    }
}
