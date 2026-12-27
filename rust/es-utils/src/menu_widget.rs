//! The base of the menus: a title, tabs, rows and buttons. C++ keeps the components that show them.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::menu_layout::{Around, Screen};
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// The parts of a menu, measured by C++.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Parts {
    pub screen: Screen,
    /// The height of the letters of the title.
    pub letters: f32,
    pub subtitle: f32,
    pub tabs: f32,
    pub buttons: f32,
    /// The height of a line of text.
    pub text: f32,
    pub has_subtitle: bool,
    pub has_tabs: bool,
    pub has_buttons: bool,
    /// On the small screens, a menu takes all of it.
    pub is_full_screen: bool,
}

/// Where the picture of the title is.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Picture {
    None,
    Beside,
    /// The text is hidden.
    Instead,
}

/// The heights of the rows around the list.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Rows {
    pub title: f32,
    pub tabs: f32,
    pub buttons: f32,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Header {
    /// The parts of the text and of the picture.
    pub columns: Pair,
    /// The most that the picture can take.
    pub picture: Pair,
}

pub struct MenuView {
    parts: Parts,
    /// The height that the menu cannot pass, or 0 for the usual part of the screen.
    most: f32,
    pub tab: i32,
}

impl Default for MenuView {
    fn default() -> Self {
        Self {
            parts: Parts {
                screen: Screen {
                    width: 0,
                    height: 0,
                },
                letters: 0.0,
                subtitle: 0.0,
                tabs: 0.0,
                buttons: 0.0,
                text: 0.0,
                has_subtitle: false,
                has_tabs: false,
                has_buttons: false,
                is_full_screen: false,
            },
            most: 0.0,
            tab: 0,
        }
    }
}

impl MenuView {
    /// To call before the other functions when they may have changed.
    pub fn set_parts(&mut self, parts: Parts) {
        self.parts = parts;
    }

    /// Returns whether it changes.
    pub fn set_most(&mut self, most: f32) -> bool {
        std::mem::replace(&mut self.most, most) != most
    }

    /// Returns whether it changes.
    pub fn set_tab(&mut self, tab: i32) -> bool {
        std::mem::replace(&mut self.tab, tab) != tab
    }

    pub fn title(&self) -> f32 {
        let parts = &self.parts;
        let subtitle = parts.has_subtitle.then_some(parts.subtitle);
        parts.screen.title(parts.letters, subtitle)
    }

    /// The part of the title that is above the subtitle.
    pub fn title_part(&self) -> f32 {
        let parts = &self.parts;
        parts.screen.title_part(parts.letters, parts.subtitle)
    }

    pub fn buttons(&self) -> f32 {
        let parts = &self.parts;
        if parts.has_buttons {
            parts.buttons
        } else {
            parts.screen.no_buttons(parts.text)
        }
    }

    /// The size of the menu, that shows the `rows` that fit whole.
    pub fn size(&self, rows: &[f32]) -> Pair {
        let parts = &self.parts;
        if parts.is_full_screen {
            return [parts.screen.width as f32, parts.screen.height as f32];
        }
        let around = Around {
            title: self.title(),
            tabs: if parts.has_tabs { parts.tabs } else { 0.0 },
            buttons: self.buttons(),
            most: self.most,
        };
        parts.screen.menu(around, rows)
    }

    pub fn rows(&self) -> Rows {
        let tabs = if self.parts.has_tabs {
            self.parts.letters * 2.0
        } else {
            0.00001 // a row without height would share what is left
        };
        Rows {
            title: self.title(),
            tabs,
            buttons: self.buttons(),
        }
    }

    /// `menu`: its width.
    pub fn header(&self, picture: Picture, menu: f32) -> Header {
        let title = self.title();
        match picture {
            Picture::None => Header {
                columns: [1.0, 0.0],
                picture: [0.0; 2],
            },
            Picture::Beside => {
                let part = title / self.parts.screen.menu_width();
                Header {
                    columns: [1.0 - part, part],
                    picture: [1.3 * part * menu, title],
                }
            }
            Picture::Instead => Header {
                columns: [0.0, 1.0],
                picture: [menu * 0.85, title],
            },
        }
    }

    /// The middle of the picture that is instead of the title. `place` and `width`: of the menu.
    pub fn picture_place(&self, place: Pair, width: f32) -> Pair {
        [place[0] + width / 2.0, place[1] + self.title() / 2.0]
    }
}

impl Widget for MenuView {
    /// Its background and its rows are its children.
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        state.place.rotation != 0.0 || place.0[1] != 0.0 || canvas.shows(place, state.place.size)
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn menu() -> MenuView {
        let mut menu = MenuView::default();
        menu.set_parts(Parts {
            screen: Screen {
                width: 1920,
                height: 1000,
            },
            letters: 20.0,
            subtitle: 30.0,
            tabs: 40.0,
            buttons: 50.0,
            text: 25.0,
            ..menu.parts
        });
        menu
    }

    #[test]
    fn changes() {
        let mut menu = menu();
        assert!(menu.set_tab(2) && !menu.set_tab(2));
        assert!(menu.set_most(300.0) && !menu.set_most(300.0));
        assert_eq!(menu.tab, 2);
    }

    #[test]
    fn heights() {
        let mut menu = menu();
        let near = |a: f32, b: f32| (a - b).abs() < 0.001;
        assert!(near(menu.title(), 83.7) && near(menu.buttons(), 54.6296));
        assert_eq!(menu.rows().tabs, 0.00001);
        menu.parts.has_tabs = true;
        menu.parts.has_buttons = true;
        menu.parts.has_subtitle = true;
        assert!(near(menu.title(), 119.0));
        let rows = Rows {
            title: menu.title(),
            tabs: 40.0,
            buttons: 50.0,
        };
        assert_eq!(menu.rows(), rows);
        assert!(near(menu.size(&[100.0; 2])[1], 411.0));
        menu.set_most(300.0);
        assert!(near(menu.size(&[100.0; 2])[1], 269.0));
        menu.parts.is_full_screen = true;
        assert_eq!(menu.size(&[100.0; 2]), [1920.0, 1000.0]);
    }

    #[test]
    fn pictures() {
        let menu = menu();
        let title = menu.title();
        assert_eq!(menu.header(Picture::None, 1000.0).columns, [1.0, 0.0]);
        let instead = menu.header(Picture::Instead, 1000.0);
        assert_eq!(
            (instead.columns, instead.picture),
            ([0.0, 1.0], [850.0, title])
        );
        let beside = menu.header(Picture::Beside, 1000.0);
        assert!((beside.columns[1] - 0.0837).abs() < 0.0001);
        assert!((beside.picture[0] - 1.3 * title).abs() < 0.001);
        assert_eq!(
            menu.picture_place([10.0, 20.0], 100.0),
            [60.0, 20.0 + title / 2.0]
        );
    }
}
