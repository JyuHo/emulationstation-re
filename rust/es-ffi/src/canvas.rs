//! What the components that are written in Rust draw on: the screen, or what the parity tests write down.

use crate::gl::{read_shader, Context, Custom};
use crate::texture_store::Texture;
use es_utils::component::{Area, Pair};
use es_utils::frame_probe;
use es_utils::geometry::{Rect, Screen, Transform};
use es_utils::gl;
use es_utils::shown::Shown;
use es_utils::widget::{Blend, Canvas, Look, Vertex};
use std::ffi::c_void;
use std::ptr::{null, NonNull};
use std::sync::Arc;

/// `EsTextCanvas` of `es_rust_label.h`: what only the texts draw.
#[repr(C)]
pub struct TextCanvas {
    size: extern "C" fn(*mut c_void, &mut [f32; 3]) -> bool,
    draw: extern "C" fn(*mut c_void, &Transform, Option<&[i32; 2]>),
    reflection: extern "C" fn(*mut c_void, &[u32; 2]),
}

/// `EsWidgetCanvas` of `es_rust_widget.h`: the screen, and what a component of C++ still does.
#[repr(C)]
pub struct CppCanvas {
    context: *mut c_void,
    gl: *mut Context,
    screen: *const Screen,
    /// Calls the function once, with the shader of the component if it has one.
    shader: extern "C" fn(*mut c_void, *mut c_void, extern "C" fn(*mut c_void, Option<&Custom>)),
    change_behind: extern "C" fn(*mut c_void, &Transform, &Pair),
    outline: extern "C" fn(*mut c_void, &Transform, &Area, bool),
    // Only the pictures and the texts have these ones
    clip: Option<extern "C" fn(*mut c_void, bool)>,
    text: Option<&'static TextCanvas>,
    /// None for the screen.
    drawing: Option<&'static Drawing>,
}

/// `EsWidgetDrawing` of `es_rust_widget.h`.
#[repr(C)]
pub struct Drawing {
    bind: extern "C" fn(&CppCanvas, &Texture) -> bool,
    screen: extern "C" fn(&CppCanvas, &mut Pair),
    shows: extern "C" fn(&CppCanvas, &Transform, &Pair) -> bool,
    set_matrix: extern "C" fn(&CppCanvas, &Transform),
    rect: extern "C" fn(&CppCanvas, &Area, u32),
    round_rect: extern "C" fn(&CppCanvas, &Area, f32, u32),
    bordered_rect: extern "C" fn(&CppCanvas, &Area, &[u32; 2], f32, f32),
    strip: extern "C" fn(&CppCanvas, *const Vertex, usize, bool),
    lines: extern "C" fn(&CppCanvas, *const Area, usize, u32),
    gradient: extern "C" fn(&CppCanvas, &Area, &[u32; 2], bool, Blend),
    picture: extern "C" fn(&CppCanvas, &[Vertex; 4], &Look),
    push_area: extern "C" fn(&CppCanvas, Rect),
    pop_area: extern "C" fn(&CppCanvas),
}

/// The drawing on the screen, with OpenGL.
static ON_SCREEN: Drawing = Drawing {
    bind,
    screen,
    shows,
    set_matrix,
    rect,
    round_rect,
    bordered_rect,
    strip,
    lines,
    gradient,
    picture,
    push_area,
    pop_area,
};

impl CppCanvas {
    fn drawing(&self) -> &'static Drawing {
        self.drawing.unwrap_or(&ON_SCREEN)
    }

    /// Only for one call: C++ also draws, between two of them.
    #[allow(clippy::mut_from_ref)]
    fn gl(&self) -> &mut Context {
        // SAFETY: C++ gives the drawing of the program to the canvas of the screen. Only this thread uses it, and nothing
        // keeps this reference
        unsafe { &mut *self.gl }
    }

    fn place(&self) -> &Screen {
        // SAFETY: C++ gives the screen of the program to the canvas of the screen, and does not change it meanwhile
        unsafe { &*self.screen }
    }

    /// With the shader of the component if it is asked and if there is one.
    fn draw_strip(&self, vertices: &mut [frame_probe::Vertex], with_shader: bool) {
        let mut strip = Strip {
            canvas: self,
            vertices,
        };
        let out = (&raw mut strip).cast();
        if with_shader {
            (self.shader)(self.context, out, draw_strip);
        } else {
            draw_strip(out, None);
        }
    }
}

struct Strip<'a> {
    canvas: &'a CppCanvas,
    vertices: &'a mut [frame_probe::Vertex],
}

extern "C" fn draw_strip(strip: *mut c_void, shader: Option<&Custom>) {
    // SAFETY: `CppCanvas::draw_strip` gives it, and waits
    let strip = unsafe { &mut *strip.cast::<Strip>() };
    // SAFETY: C++ keeps its texts during the call
    let shader = shader.map(|shader| unsafe { read_shader(shader) });
    if let (Some(first), true) = (strip.vertices.first_mut(), shader.is_some()) {
        // It is not drawn with the pictures around it
        first.shader = NonNull::dangling().as_ptr();
    }
    let gl = &mut strip.canvas.gl().0;
    gl.draw_strip(strip.vertices, gl::Blend::ALPHA, true, shader.as_ref());
}

fn vertex([x, y]: Pair, [u, v]: Pair, color: u32) -> frame_probe::Vertex {
    frame_probe::Vertex {
        place: [x, y, u, v],
        // OpenGL reads its bytes from the other side
        color: color.swap_bytes(),
        saturation: 1.0,
        corner_radius: 0.0,
        shader: null(),
    }
}

fn corner(vertex_: &Vertex) -> frame_probe::Vertex {
    vertex(vertex_.corner.place, vertex_.corner.texture, vertex_.color)
}

extern "C" fn bind(_canvas: &CppCanvas, texture: &Texture) -> bool {
    texture.0.bind()
}

extern "C" fn screen(canvas: &CppCanvas, out: &mut Pair) {
    let screen = canvas.place();
    *out = [screen.width as f32, screen.height as f32];
}

extern "C" fn shows(canvas: &CppCanvas, place: &Transform, size: &Pair) -> bool {
    let area = Rect::of_component(place, size[0], size[1]);
    let area = [area.x, area.y, area.width, area.height].map(|side| side as f32);
    canvas.gl().0.is_visible(area, canvas.place())
}

extern "C" fn set_matrix(canvas: &CppCanvas, matrix: &Transform) {
    canvas.gl().0.set_matrix(matrix);
}

extern "C" fn rect(canvas: &CppCanvas, area: &Area, color: u32) {
    let gl = &mut canvas.gl().0;
    gl.draw_plain(*area, [color; 2], true, gl::Blend::ALPHA);
}

extern "C" fn round_rect(canvas: &CppCanvas, area: &Area, radius: f32, color: u32) {
    let gl = &mut canvas.gl().0;
    gl.draw_round(*area, radius, color, gl::Blend::ALPHA);
}

extern "C" fn bordered_rect(
    canvas: &CppCanvas,
    area: &Area,
    colors: &[u32; 2],
    border: f32,
    radius: f32,
) {
    let gl = &mut canvas.gl().0;
    gl.draw_rectangle(*area, *colors, border, radius);
}

extern "C" fn strip(canvas: &CppCanvas, vertices: *const Vertex, count: usize, with_shader: bool) {
    // SAFETY: only `Canvas::strip` calls it, with a slice
    let vertices = unsafe { std::slice::from_raw_parts(vertices, count) };
    let mut corners: Vec<_> = vertices.iter().map(corner).collect();
    canvas.draw_strip(&mut corners, with_shader);
}

extern "C" fn lines(canvas: &CppCanvas, lines: *const Area, count: usize, color: u32) {
    // SAFETY: only `Canvas::lines` calls it, with a slice
    let lines = unsafe { std::slice::from_raw_parts(lines, count) };
    let end = |x, y| vertex([x, y], [0.0; 2], color);
    let ends: Vec<_> = lines
        .iter()
        .flat_map(|&[x, y, to_x, to_y]| [end(x, y), end(to_x, to_y)])
        .collect();
    let gl = &mut canvas.gl().0;
    gl.bind(0);
    gl.draw_lines(&ends, gl::Blend::ALPHA);
}

extern "C" fn gradient(
    canvas: &CppCanvas,
    area: &Area,
    colors: &[u32; 2],
    is_horizontal: bool,
    blend: Blend,
) {
    let blend = match blend {
        Blend::Normal => gl::Blend::ALPHA,
        Blend::Erase => gl::Blend::ERASE,
        Blend::Add => gl::Blend::ADD,
    };
    let gl = &mut canvas.gl().0;
    gl.draw_plain(*area, *colors, is_horizontal, blend);
}

extern "C" fn picture(canvas: &CppCanvas, vertices: &[Vertex; 4], look: &Look) {
    let mut corners = [0, 1, 2, 3].map(|i| corner(&vertices[i]));
    corners[0].saturation = look.saturation;
    corners[0].corner_radius = look.radius;
    if look.is_cut {
        let gl = &mut canvas.gl().0;
        gl.cut_round(look.cut.area, look.cut.radius);
    }
    canvas.draw_strip(&mut corners, look.has_shader);
    if look.is_cut {
        canvas.gl().0.disable_stencil();
    }
}

extern "C" fn push_area(canvas: &CppCanvas, area: Rect) {
    canvas.gl().0.push_clip(area, canvas.place());
}

extern "C" fn pop_area(canvas: &CppCanvas) {
    canvas.gl().0.pop_clip(canvas.place());
}

impl Canvas for &CppCanvas {
    fn screen(&self) -> Pair {
        let mut size = [0.0; 2];
        (self.drawing().screen)(self, &mut size);
        size
    }

    fn shows(&self, place: &Transform, size: Pair) -> bool {
        (self.drawing().shows)(self, place, &size)
    }

    fn change_behind(&mut self, place: &Transform, size: Pair) {
        (self.change_behind)(self.context, place, &size);
    }

    fn set_matrix(&mut self, matrix: &Transform) {
        (self.drawing().set_matrix)(self, matrix);
    }

    fn rect(&mut self, area: Area, color: u32) {
        (self.drawing().rect)(self, &area, color);
    }

    fn round_rect(&mut self, area: Area, radius: f32, color: u32) {
        (self.drawing().round_rect)(self, &area, radius, color);
    }

    fn bordered_rect(&mut self, area: Area, colors: [u32; 2], border: f32, radius: f32) {
        (self.drawing().bordered_rect)(self, &area, &colors, border, radius);
    }

    fn bind(&mut self, texture: &Shown) -> bool {
        (self.drawing().bind)(self, &Texture(Arc::clone(texture)))
    }

    fn strip(&mut self, vertices: &[Vertex], with_shader: bool) {
        (self.drawing().strip)(self, vertices.as_ptr(), vertices.len(), with_shader);
    }

    fn lines(&mut self, lines: &[Area], color: u32) {
        (self.drawing().lines)(self, lines.as_ptr(), lines.len(), color);
    }

    fn gradient(&mut self, area: Area, colors: [u32; 2], is_horizontal: bool, blend: Blend) {
        (self.drawing().gradient)(self, &area, &colors, is_horizontal, blend);
    }

    fn picture(&mut self, vertices: &[Vertex; 4], look: &Look) {
        (self.drawing().picture)(self, vertices, look);
    }

    fn clip(&mut self, is_on: bool) {
        if let Some(clip) = self.clip {
            clip(self.context, is_on);
        }
    }

    fn outline(&mut self, place: &Transform, area: Area, is_target: bool) {
        (self.outline)(self.context, place, &area, is_target);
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
        (self.drawing().push_area)(self, area);
    }

    fn pop_area(&mut self) {
        (self.drawing().pop_area)(self);
    }
}
