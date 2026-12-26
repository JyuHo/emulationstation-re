//! The components that are written in Rust: C++ updates and draws them as the others.

use crate::component_tree::Node;
use crate::text::Text;
use es_utils::component::{Area, Pair};
use es_utils::geometry::{Rect, Transform};
use es_utils::widget::{Blend, Canvas, Look, Property, Vertex, Widget};
use std::ffi::c_void;

/// `EsTextCanvas` of `es_rust_label.h`: what only the texts draw.
#[repr(C)]
pub struct TextCanvas {
    size: extern "C" fn(*mut c_void, &mut [f32; 3]) -> bool,
    draw: extern "C" fn(*mut c_void, &Transform, Option<&[i32; 2]>),
    reflection: extern "C" fn(*mut c_void, &[u32; 2]),
}

/// `EsWidgetCanvas` of `es_rust_widget.h`: the renderer of C++.
#[repr(C)]
pub struct CppCanvas {
    context: *mut c_void,
    screen: extern "C" fn(*mut c_void, &mut Pair),
    shows: extern "C" fn(*mut c_void, &Transform, &Pair) -> bool,
    set_matrix: extern "C" fn(*mut c_void, &Transform),
    rect: extern "C" fn(*mut c_void, &Area, u32),
    round_rect: extern "C" fn(*mut c_void, &Area, f32, u32),
    has_shaders: extern "C" fn(*mut c_void) -> bool,
    bordered_rect: extern "C" fn(*mut c_void, &Area, &[u32; 2], f32, f32),
    bind_texture: extern "C" fn(*mut c_void) -> bool,
    strip: extern "C" fn(*mut c_void, *const Vertex, usize, bool),
    change_behind: extern "C" fn(*mut c_void, &Transform),
    lines: extern "C" fn(*mut c_void, *const Area, usize, u32),
    gradient: extern "C" fn(*mut c_void, &Area, &[u32; 2], bool, Blend),
    push_area: extern "C" fn(*mut c_void, Rect),
    pop_area: extern "C" fn(*mut c_void),
    // Only the pictures and the texts have these ones
    picture: Option<extern "C" fn(*mut c_void, &[Vertex; 4], &Look)>,
    clip: Option<extern "C" fn(*mut c_void, bool)>,
    outline: Option<extern "C" fn(*mut c_void, &Transform, &Area, bool)>,
    text: Option<&'static TextCanvas>,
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

    fn change_behind(&mut self, place: &Transform) {
        (self.change_behind)(self.context, place);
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

    fn has_shaders(&self) -> bool {
        (self.has_shaders)(self.context)
    }

    fn bordered_rect(&mut self, area: Area, colors: [u32; 2], border: f32, radius: f32) {
        (self.bordered_rect)(self.context, &area, &colors, border, radius);
    }

    fn bind_texture(&mut self) -> bool {
        (self.bind_texture)(self.context)
    }

    fn strip(&mut self, vertices: &[Vertex], with_shader: bool) {
        (self.strip)(self.context, vertices.as_ptr(), vertices.len(), with_shader);
    }

    fn lines(&mut self, lines: &[Area], color: u32) {
        (self.lines)(self.context, lines.as_ptr(), lines.len(), color);
    }

    fn gradient(&mut self, area: Area, colors: [u32; 2], is_horizontal: bool, blend: Blend) {
        (self.gradient)(self.context, &area, &colors, is_horizontal, blend);
    }

    fn picture(&mut self, vertices: &[Vertex; 4], look: &Look) {
        if let Some(picture) = self.picture {
            picture(self.context, vertices, look);
        }
    }

    fn clip(&mut self, is_on: bool) {
        if let Some(clip) = self.clip {
            clip(self.context, is_on);
        }
    }

    fn outline(&mut self, place: &Transform, area: Area, is_target: bool) {
        if let Some(outline) = self.outline {
            outline(self.context, place, &area, is_target);
        }
    }

    fn text_size(&mut self) -> Option<[f32; 3]> {
        let mut size = [0.0; 3];
        (self.text?.size)(self.context, &mut size).then_some(size)
    }

    fn text(&mut self, place: &Transform, scroll: Option<[i32; 2]>) {
        if let Some(text) = self.text {
            (text.draw)(self.context, place, scroll.as_ref());
        }
    }

    fn text_reflection(&mut self, colors: [u32; 2]) {
        if let Some(text) = self.text {
            (text.reflection)(self.context, &colors);
        }
    }

    fn push_area(&mut self, area: Rect) {
        (self.push_area)(self.context, area);
    }

    fn pop_area(&mut self) {
        (self.pop_area)(self.context);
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

/// `parent`: where the parent is on the screen. `place` receives where the component is. False if its children are not
/// drawn.
#[no_mangle]
pub extern "C" fn es_widget_render(
    node: &mut Node,
    parent: &Transform,
    canvas: &CppCanvas,
    place: &mut Transform,
) -> bool {
    let state = &mut node.state;
    let (Some(widget), true) = (&mut node.widget, state.place.is_visible) else {
        return false;
    };
    if state.is_moved {
        state.update_transform(state.place.size);
    }
    *place = parent.after(&state.transform);
    widget.render(state, place, &mut { canvas })
}

/// Once the children are drawn.
#[no_mangle]
pub extern "C" fn es_widget_render_over(node: &mut Node, place: &Transform, canvas: &CppCanvas) {
    if let Some(widget) = &mut node.widget {
        widget.render_over(&node.state, place, &mut { canvas });
    }
}

#[repr(u8)]
#[derive(Clone, Copy)]
pub enum PropertyKind {
    None,
    Color,
    Number,
    Pair,
    Area,
    Bool,
    Text,
}

/// `EsWidgetProperty` of `es_rust_widget.h`.
#[repr(C)]
pub struct WidgetProperty {
    kind: PropertyKind,
    is_true: bool,
    color: u32,
    numbers: [f32; 4],
    text: Text,
}

impl WidgetProperty {
    /// # Safety
    /// The text is valid as long as the result.
    unsafe fn get(&self) -> Option<Property<'_>> {
        let [a, b, ..] = self.numbers;
        Some(match self.kind {
            PropertyKind::None => return None,
            PropertyKind::Color => Property::Color(self.color),
            PropertyKind::Number => Property::Number(a),
            PropertyKind::Pair => Property::Pair([a, b]),
            PropertyKind::Area => Property::Area(self.numbers),
            PropertyKind::Bool => Property::Bool(self.is_true),
            // SAFETY: guaranteed by the caller
            PropertyKind::Text => Property::Text(unsafe { self.text.get() }.into()),
        })
    }
}

/// Gives the property to `take`, if this kind of component has it.
///
/// # Safety
/// The name is valid, and so is `take` with `out`.
#[no_mangle]
pub unsafe extern "C" fn es_widget_property(
    node: &Node,
    name: Text,
    out: *mut c_void,
    take: extern "C" fn(*mut c_void, &WidgetProperty),
) {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let Some(property) = node.widget.as_ref().and_then(|w| w.property(name)) else {
        return;
    };
    let mut result = WidgetProperty {
        kind: PropertyKind::None,
        is_true: false,
        color: 0,
        numbers: [0.0; 4],
        text: b""[..].into(),
    };
    result.kind = match &property {
        Property::Color(color) => {
            result.color = *color;
            PropertyKind::Color
        }
        Property::Number(number) => {
            result.numbers[0] = *number;
            PropertyKind::Number
        }
        Property::Pair(pair) => {
            result.numbers[..2].copy_from_slice(pair);
            PropertyKind::Pair
        }
        Property::Area(area) => {
            result.numbers = *area;
            PropertyKind::Area
        }
        Property::Bool(is_true) => {
            result.is_true = *is_true;
            PropertyKind::Bool
        }
        Property::Text(text) => {
            result.text = text[..].into();
            PropertyKind::Text
        }
    };
    take(out, &result);
}

/// False if this kind of component does not have the property.
///
/// # Safety
/// The name and the text of the value are valid.
#[no_mangle]
pub unsafe extern "C" fn es_widget_set_property(
    node: &mut Node,
    name: Text,
    value: &WidgetProperty,
    is_from_theme: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, value) = unsafe { (name.get(), value.get()) };
    let (Some(widget), Some(value)) = (&mut node.widget, value) else {
        return false;
    };
    if is_from_theme {
        widget.set_from_theme(name, &value);
        return true;
    }
    widget.set_property(name, &value)
}

/// Gives the names and the values that the shader needs, one after the other.
#[no_mangle]
pub extern "C" fn es_widget_shader(
    node: &Node,
    out: *mut c_void,
    add: extern "C" fn(*mut c_void, Text, Text),
) {
    for (name, value) in node.widget.iter().flat_map(|w| w.shader_parameters()) {
        add(out, name.as_bytes().into(), value.as_bytes().into());
    }
}
