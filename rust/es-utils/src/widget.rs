//! A component of the interface that is written in Rust only. What all the components have is in its [`State`].

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::{Rect, Transform};
use crate::image_layout::Corner;
use crate::shown::Shown;
use std::any::Any;
use std::borrow::Cow;

/// What the themes and their animations read and change.
#[derive(Clone, Debug, PartialEq)]
pub enum Property<'a> {
    /// Written 0xRRGGBBAA.
    Color(u32),
    Number(f32),
    Pair(Pair),
    Area(Area),
    Bool(bool),
    Text(Cow<'a, [u8]>),
}

pub trait Widget: Any {
    /// `elapsed`: the milliseconds since the last time.
    fn update(&mut self, _state: &mut State, _elapsed: i32) {}

    /// Only called when it is visible. `place` is where its corner is on the screen. False if it is out of the
    /// screen: its children are not drawn. They are drawn from `place`, that it can move.
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool;

    /// What is over the children.
    fn render_over(&mut self, _state: &State, _place: &Transform, _canvas: &mut dyn Canvas) {}

    /// A property that only this kind of component has.
    fn property(&self, _name: &[u8]) -> Option<Property<'_>> {
        None
    }

    /// False if it does not have it, or not of this kind.
    fn set_property(&mut self, _name: &[u8], _value: &Property) -> bool {
        false
    }

    /// The same when the theme is read.
    fn set_from_theme(&mut self, name: &[u8], value: &Property) {
        self.set_property(name, value);
    }

    /// What its shader needs to know, if it has one.
    fn shader_parameters(&self) -> Vec<(&'static str, String)> {
        Vec::new()
    }

    /// To find its own type again.
    fn as_any(&mut self) -> &mut dyn Any;
}

/// A corner of what is drawn with a texture.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Vertex {
    pub corner: Corner,
    pub color: u32,
}

/// How a picture is drawn, besides its corners.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Look {
    pub saturation: f32,
    /// The radius of the corners, for the shaders that can make them round.
    pub radius: f32,
    /// What is seen, when the shader cannot do it.
    pub cut: RoundArea,
    pub is_cut: bool,
    pub has_shader: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct RoundArea {
    pub area: Area,
    pub radius: f32,
}

/// How a color is mixed with what is behind it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Blend {
    /// With its opacity.
    Normal,
    /// Takes its color away.
    Erase,
    Add,
}

/// What a widget draws on. The colors are written 0xRRGGBBAA, and the areas start from the last matrix.
pub trait Canvas {
    /// The width and the height, in pixels.
    fn screen(&self) -> Pair;
    /// Whether a part of what is at this place is on the screen, and not cut.
    fn shows(&self, place: &Transform, size: Pair) -> bool;
    /// Changes what is already drawn behind the component, if its theme asks for it (a blur, for instance).
    fn change_behind(&mut self, place: &Transform, size: Pair);
    fn set_matrix(&mut self, matrix: &Transform);
    fn rect(&mut self, area: Area, color: u32);
    fn round_rect(&mut self, area: Area, radius: f32, color: u32);
    /// With a border inside. A color that is 0 is not drawn.
    fn bordered_rect(&mut self, area: Area, colors: [u32; 2], border: f32, radius: f32);
    /// Takes this picture for what follows. False if it is not read yet: it is asked.
    fn bind(&mut self, texture: &Shown) -> bool;
    fn strip(&mut self, vertices: &[Vertex], with_shader: bool);
    /// From the first two numbers of each one to the last two, without a texture.
    fn lines(&mut self, lines: &[Area], color: u32);
    /// From a color to another one, to the side or down.
    fn gradient(&mut self, area: Area, colors: [u32; 2], is_horizontal: bool, blend: Blend);
    fn picture(&mut self, vertices: &[Vertex; 4], look: &Look);
    /// Keeps what follows in the area that the component was given, or stops it.
    fn clip(&mut self, is_on: bool);
    /// Shows where the component is, and what it could fill, if this is asked in the settings.
    fn outline(&mut self, place: &Transform, area: Area, is_target: bool);
    /// The width and the height of the text, then the height of a line. None if there is no text.
    fn text_size(&mut self) -> Option<[f32; 3]>;
    /// `scroll`: how far it has gone down, and the height of its place. Its ends are blurred.
    fn text(&mut self, place: &Transform, scroll: Option<[i32; 2]>);
    /// The text with a color at its top and at its bottom, from the last matrix.
    fn text_reflection(&mut self, colors: [u32; 2]);
    /// Keeps what follows in a part of the screen, until `pop_area`.
    fn push_area(&mut self, area: Rect);
    fn pop_area(&mut self);
}

/// Whether nothing of the component is seen. When something is turned, this is left to the graphics card.
pub fn is_out(state: &State, place: &Transform, canvas: &dyn Canvas) -> bool {
    let is_straight = state.place.rotation == 0.0 && place.0[1] == 0.0;
    is_straight && !canvas.shows(place, state.place.size)
}
