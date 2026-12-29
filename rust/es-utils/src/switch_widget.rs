//! A switch of the menus (see [`slider`](crate::slider)): a picture for each choice.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::parts::Image;
use crate::shown::Library;
use crate::slider::{Press, Switch};
use crate::widget::{Canvas, Widget};
use std::any::Any;
use std::rc::Rc;

/// What the theme gives.
pub struct Look {
    pub on: Vec<u8>,
    pub off: Vec<u8>,
    pub auto: Vec<u8>,
    pub color: u32,
    pub height: f32,
    /// The language is read from the right.
    pub is_mirrored: bool,
}

pub struct SwitchWidget {
    look: Look,
    image: Image,
    switch: Switch,
    /// To know if the user changed it.
    first: Switch,
}

impl SwitchWidget {
    pub fn new(library: Rc<dyn Library>, look: Look, switch: Switch) -> Self {
        let mut image = Image::new(library);
        image.set_color(look.color);
        let height = look.height;
        let mut widget = Self {
            look,
            image,
            switch,
            first: switch,
        };
        widget.show();
        widget.image.resize([0.0, height]);
        widget
    }

    fn show(&mut self) {
        let look = &self.look;
        let is_auto = self.switch.has_auto && self.switch.is_auto;
        let path = match (is_auto, self.switch.is_on) {
            (true, _) => &look.auto,
            (_, true) => &look.on,
            _ => &look.off,
        };
        self.image.show(path);
        // The automatic choice is a word
        self.image.set_flipped(look.is_mirrored && !is_auto);
    }

    pub fn switch(&self) -> Switch {
        self.switch
    }

    pub fn change(&mut self, change: impl FnOnce(&mut Switch)) {
        change(&mut self.switch);
        self.show();
    }

    /// The choice that is already in the settings.
    pub fn start(&mut self, is_on: bool) {
        self.first.is_on = is_on;
        self.change(|switch| switch.is_on = is_on);
    }

    /// False if it is already at the end.
    pub fn press(&mut self, press: Press) -> bool {
        let is_changed = self.switch.press(press);
        if is_changed {
            self.show();
        }
        is_changed
    }

    pub fn is_changed(&self) -> bool {
        let (first, now) = (self.first, self.switch);
        first.is_on != now.is_on || (now.has_auto && first.is_auto != now.is_auto)
    }

    /// The size of its picture.
    pub fn size(&self) -> Pair {
        self.image.size()
    }

    pub fn fit(&mut self, size: Pair) {
        self.image.set_size(size);
    }

    pub fn set_color(&mut self, color: u32) {
        self.image.set_color(color);
    }
}

impl Widget for SwitchWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        self.image.render(place, state.seen_opacity(), canvas);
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

    #[test]
    fn changed_by_the_user() {
        let look = Look {
            on: b":/on.svg".to_vec(),
            off: b":/off.svg".to_vec(),
            auto: b":/auto.svg".to_vec(),
            color: 0xFFFF_FFFF,
            height: 20.0,
            is_mirrored: true,
        };
        let auto = Switch {
            is_on: false,
            has_auto: true,
            is_auto: true,
        };
        let mut widget = SwitchWidget::new(library(), look, auto);
        widget.start(true);
        assert!(!widget.is_changed() && widget.switch().is_auto);
        // It is already at the end once it is on
        assert!(widget.press(Press::Right) && !widget.press(Press::Right));
        assert!(widget.is_changed() && !widget.switch().is_auto);
        widget.change(|switch| switch.has_auto = false);
        assert!(!widget.is_changed());
        assert!(widget.press(Press::Ok) && widget.is_changed());
    }
}
