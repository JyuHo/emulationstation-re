//! The components that are written in Rust: C++ updates and draws them as the others.

use crate::component_tree::Node;
use es_utils::component::{Area, Pair};
use es_utils::geometry::Transform;
use es_utils::widget::{Canvas, Widget};
use std::ffi::c_void;

/// `EsCanvas` of `es_rust_widget.h`: the renderer of C++.
#[repr(C)]
pub struct CppCanvas {
    context: *mut c_void,
    screen: extern "C" fn(*mut c_void, &mut Pair),
    shows: extern "C" fn(*mut c_void, &Transform, &Pair) -> bool,
    set_matrix: extern "C" fn(*mut c_void, &Transform),
    rect: extern "C" fn(*mut c_void, &Area, u32),
    round_rect: extern "C" fn(*mut c_void, &Area, f32, u32),
}

impl Canvas for &CppCanvas {
    fn screen(&self) -> Pair {
        let mut size = [0.0; 2];
        (self.screen)(self.context, &mut size);
        size
    }

    fn shows(&self, place: &Transform, size: Pair) -> bool {
        (self.shows)(self.context, place, &size)
    }

    fn set_matrix(&mut self, matrix: &Transform) {
        (self.set_matrix)(self.context, matrix);
    }

    fn rect(&mut self, area: Area, color: u32) {
        (self.rect)(self.context, &area, color);
    }

    fn round_rect(&mut self, area: Area, radius: f32, color: u32) {
        (self.round_rect)(self.context, &area, radius, color);
    }
}

impl Node {
    /// The widget, that was made with this type.
    pub fn widget<T: Widget>(&mut self) -> (&mut T, &mut es_utils::component_state::State) {
        let widget = self.widget.as_mut().and_then(|w| w.as_any().downcast_mut());
        (widget.expect("another kind of widget"), &mut self.state)
    }
}

#[no_mangle]
pub extern "C" fn es_widget_update(node: &mut Node, elapsed: i32) {
    if let Some(widget) = &mut node.widget {
        widget.update(&mut node.state, elapsed);
    }
}

/// `parent`: where the parent is on the screen.
#[no_mangle]
pub extern "C" fn es_widget_render(node: &mut Node, parent: &Transform, canvas: &CppCanvas) {
    let state = &mut node.state;
    if let (Some(widget), true) = (&node.widget, state.place.is_visible) {
        if state.is_moved {
            state.update_transform(state.place.size);
        }
        widget.render(state, &parent.after(&state.transform), &mut { canvas });
    }
}
