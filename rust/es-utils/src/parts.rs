//! The components that other ones are made of: the picture of a switch, or the frame of a button.

use crate::component::Pair;
use crate::component_state::State;
use crate::frame_widget::Frame;
use crate::geometry::Transform;
use crate::picture::Picture;
use crate::shown::Library;
use crate::widget::{Canvas, Widget};
use std::rc::Rc;

/// A widget and where it is in the component that has it.
struct Part<W> {
    widget: W,
    state: State,
}

impl<W: Widget> Part<W> {
    fn new(widget: W) -> Self {
        Self {
            widget,
            state: State::default(),
        }
    }

    /// `parent`: where the component is on the screen.
    fn render(&mut self, parent: &Transform, canvas: &mut dyn Canvas) {
        let state = &mut self.state;
        if state.is_moved {
            state.update_transform(state.place.size);
        }
        let mut place = parent.after(&state.transform);
        if self.widget.render(state, &mut place, canvas) {
            self.widget.render_over(state, &place, canvas);
        }
    }
}

/// A picture of the theme.
pub struct Image {
    part: Part<Picture>,
    path: Vec<u8>,
    library: Rc<dyn Library>,
}

impl Image {
    pub fn new(library: Rc<dyn Library>) -> Self {
        Self {
            part: Part::new(Picture::new(false)),
            path: Vec::new(),
            library,
        }
    }

    /// Nothing is shown if the path is empty.
    pub fn show(&mut self, path: &[u8]) {
        self.show_with(path, false);
    }

    /// As `show`, reading the picture before this returns.
    pub fn show_loaded(&mut self, path: &[u8]) {
        self.show_with(path, true);
    }

    fn show_with(&mut self, path: &[u8], is_now: bool) {
        if !path.is_empty() && self.path == path {
            return;
        }
        self.path = path.to_vec();
        let Part { widget, state } = &mut self.part;
        widget.held.leave();
        let texture = (!path.is_empty()).then(|| {
            let limit = widget.loaded_size(state, self.library.screen());
            if is_now {
                self.library.picture_now(path, false, limit)
            } else {
                self.library.picture(path, false, limit)
            }
        });
        widget.held.show(state, texture, false);
        if widget.options.target != [0.0; 2] {
            self.fit();
        }
    }

    /// Finds its size, once its texture is loaded.
    fn fit(&mut self) {
        let Part { widget, state } = &mut self.part;
        if widget.resize(state) {
            self.arrange();
        }
    }

    fn arrange(&mut self) {
        let Part { widget, state } = &mut self.part;
        state.is_moved = true;
        if widget.update_corners(state) {
            widget.update_colors(state);
            widget.update_cut(state, false);
        }
    }

    /// A side that is 0 follows the other one.
    pub fn resize(&mut self, target: Pair) {
        let Part { widget, state } = &mut self.part;
        let is_known = state.place.size.iter().all(|side| *side != 0.0);
        if is_known && widget.options.target == target {
            return;
        }
        widget.options.target = target;
        state.place.size = target;
        self.fit();
    }

    /// The largest size it can take, keeping the shape of the picture.
    pub fn set_max_size(&mut self, size: Pair) {
        let Part { widget, state } = &mut self.part;
        if state.place.size[0] != 0.0
            && state.place.size[1] != 0.0
            && widget.options.is_max
            && !widget.options.is_min
            && widget.options.target == size
        {
            return;
        }
        widget.options.is_max = true;
        widget.options.is_min = false;
        widget.options.target = size;
        state.place.size = size;
        self.fit();
    }

    /// Exactly this size.
    pub fn set_size(&mut self, size: Pair) {
        let Part { widget, state } = &mut self.part;
        state.place.size = size;
        if widget.held.texture().is_some() {
            widget.options.target = size;
            self.fit();
        }
        self.arrange();
    }

    pub fn size(&self) -> Pair {
        self.part.widget.shown_size(&self.part.state)
    }

    pub fn set_color(&mut self, color: u32) {
        let Part { widget, state } = &mut self.part;
        (widget.options.color, widget.options.color_end) = (color, color);
        widget.update_colors(state);
    }

    /// The middle of the picture is at this place.
    pub fn set_middle(&mut self, [x, y]: Pair) {
        self.set_origin([0.5; 2]);
        let state = &mut self.part.state;
        state.place.position = [x, y, 0.0];
        self.arrange();
    }

    /// The corner of the picture is at this place.
    pub fn set_corner(&mut self, [x, y]: Pair) {
        self.set_origin([0.0; 2]);
        let state = &mut self.part.state;
        state.place.position = [x, y, 0.0];
        self.arrange();
    }

    fn set_origin(&mut self, origin: Pair) {
        self.part.state.place.origin = origin;
    }

    pub fn set_flipped(&mut self, is_flipped: bool) {
        self.part.widget.options.flips_x = is_flipped;
        self.arrange();
    }

    /// To call before it is drawn, or before its size is asked at that time: its texture can be loaded since the last time.
    pub fn arrive(&mut self) {
        let Part { widget, state } = &mut self.part;
        if widget.held.arrive(state) {
            self.fit();
            self.arrange();
        }
    }

    pub fn render(&mut self, parent: &Transform, opacity: u8, canvas: &mut dyn Canvas) {
        self.arrive();
        let Part { widget, state } = &mut self.part;
        if state.place.opacity != opacity {
            state.place.opacity = opacity;
            widget.update_colors(state);
        }
        self.part.render(parent, canvas);
    }
}

/// The frame around a component.
pub struct Border {
    part: Part<Frame>,
    path: Vec<u8>,
    library: Rc<dyn Library>,
}

impl Border {
    pub fn new(library: Rc<dyn Library>, corner: Pair) -> Self {
        let mut frame = Frame::new(0xFFFF_FFFF, 0xFFFF_FFFF);
        frame.corner = corner;
        Self {
            part: Part::new(frame),
            path: Vec::new(),
            library,
        }
    }

    pub fn show(&mut self, path: &[u8], color: u32) {
        self.configure(path, color, color, false);
    }

    /// Shows the path with its colors. `is_now`: the picture is read before this returns.
    pub fn configure(&mut self, path: &[u8], edge: u32, center: u32, is_now: bool) {
        let Part { widget, state } = &mut self.part;
        (widget.edge, widget.center) = (edge, center);
        if self.path != path {
            self.path = path.to_vec();
            let texture = if is_now {
                self.library.picture_now(path, true, None)
            } else {
                self.library.picture(path, true, None)
            };
            widget.set_picture(state, texture, path == b":/frame.png");
        }
    }

    /// Its outside is this part of the component.
    pub fn fit(&mut self, [x, y, width, height]: [f32; 4]) {
        let place = &mut self.part.state.place;
        place.position = [x, y, 0.0];
        place.size = [width, height];
        self.part.state.is_moved = true;
    }

    /// Around something at `position`, with `more` pixels in all.
    pub fn fit_inside(&mut self, size: Pair, position: Pair, more: Pair) {
        let origin = self.part.state.place.origin;
        let area = self.part.widget.around(size, position, more, origin);
        self.fit(area);
    }

    pub fn render(&mut self, parent: &Transform, opacity: u8, canvas: &mut dyn Canvas) {
        let Part { widget, state } = &mut self.part;
        state.place.opacity = opacity;
        widget.arrive(state);
        self.part.render(parent, canvas);
    }
}
