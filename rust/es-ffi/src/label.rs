//! The texts of the themes and the menus.

use crate::component_tree::Node;
use es_utils::label::{Font, Label, Options};
use std::ffi::c_void;

/// `EsLabelFont` of `es_rust_label.h`.
#[repr(C)]
pub struct CppFont {
    context: *mut c_void,
    letters: extern "C" fn(*mut c_void) -> f32,
    length: extern "C" fn(*mut c_void, bool) -> f32,
}

impl Font for CppFont {
    fn letters(&self) -> f32 {
        (self.letters)(self.context)
    }

    fn length(&self, has_lines: bool) -> f32 {
        (self.length)(self.context, has_lines)
    }
}

/// Makes a text of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_label_init(node: &mut Node) -> *mut Options {
    node.widget = Some(Box::<Label>::default());
    &mut node.widget::<Label>().0.options
}

/// The text, its font or its place has changed.
#[no_mangle]
pub extern "C" fn es_label_forget_length(node: &mut Node) {
    node.widget::<Label>().0.forget_length();
}

/// Waits again before it moves.
#[no_mangle]
pub extern "C" fn es_label_wait(node: &mut Node, has_text: bool) {
    node.widget::<Label>().0.wait(has_text);
}

/// Goes back to its start.
#[no_mangle]
pub extern "C" fn es_label_restart(node: &mut Node, has_text: bool) {
    node.widget::<Label>().0.restart(has_text);
}

/// Moves it if it is too long. `elapsed`: in milliseconds.
#[no_mangle]
pub extern "C" fn es_label_go_on(node: &mut Node, elapsed: i32, font: &CppFont) {
    let (label, state) = node.widget::<Label>();
    label.go_on(state, elapsed, font);
}
