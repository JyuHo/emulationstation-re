//! The switches, the sliders and the buttons of the menus.

use crate::component_tree::Node;
use crate::fonts::Font;
use crate::text::{sink, Append, Text};
use crate::texture_store::Store;
use es_utils::button_widget::{self, ButtonWidget};
use es_utils::component::{Area, Pair};
use es_utils::component_state::State;
use es_utils::slider::{Press, Slider, Switch};
use es_utils::slider_widget::SliderWidget;
use es_utils::switch_widget::{self, SwitchWidget};
use std::ffi::c_void;
use std::rc::Rc;

/// `EsSwitchLook`: the pictures are empty if there are none.
#[repr(C)]
pub struct SwitchLook {
    on: Text,
    off: Text,
    auto: Text,
    color: u32,
    height: f32,
    is_mirrored: bool,
}

/// Makes a switch of a component.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_switch_init(
    node: &mut Node,
    textures: &Store,
    look: &SwitchLook,
    switch: Switch,
) {
    // SAFETY: guaranteed by the caller
    let (on, off, auto) = unsafe { (look.on.get(), look.off.get(), look.auto.get()) };
    let look = switch_widget::Look {
        on: on.to_vec(),
        off: off.to_vec(),
        auto: auto.to_vec(),
        color: look.color,
        height: look.height,
        is_mirrored: look.is_mirrored,
    };
    let widget = SwitchWidget::new(Rc::new(textures.clone()), look, switch);
    node.widget = Some(Box::new(widget));
}

fn switch(node: &mut Node) -> &mut SwitchWidget {
    node.widget::<SwitchWidget>().0
}

#[no_mangle]
pub extern "C" fn es_switch_get(node: &mut Node) -> Switch {
    switch(node).switch()
}

#[no_mangle]
pub extern "C" fn es_switch_set(node: &mut Node, now: Switch) {
    switch(node).change(|switch| *switch = now);
}

/// The choice that is already in the settings.
#[no_mangle]
pub extern "C" fn es_switch_start(node: &mut Node, is_on: bool) {
    switch(node).start(is_on);
}

/// False if it is already at the end.
#[no_mangle]
pub extern "C" fn es_switch_press(node: &mut Node, press: Press) -> bool {
    switch(node).press(press)
}

/// Since `es_switch_start`.
#[no_mangle]
pub extern "C" fn es_switch_is_changed(node: &mut Node) -> bool {
    switch(node).is_changed()
}

/// The size of its picture.
#[no_mangle]
pub extern "C" fn es_switch_size(node: &mut Node, out: &mut Pair) {
    *out = switch(node).size();
}

/// When its size changes.
#[no_mangle]
pub extern "C" fn es_switch_fit(node: &mut Node) {
    let (switch, state) = node.widget::<SwitchWidget>();
    switch.fit(state.place.size);
}

#[no_mangle]
pub extern "C" fn es_switch_set_color(node: &mut Node, color: u32) {
    switch(node).set_color(color);
}

/// Makes a slider of a component. `knob`: a picture.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_slider_init(
    node: &mut Node,
    textures: &Store,
    slider: &Slider,
    suffix: Text,
    knob: Text,
    color: u32,
) {
    // SAFETY: guaranteed by the caller
    let (suffix, knob) = unsafe { (suffix.get(), knob.get()) };
    let widget = SliderWidget::new(Rc::new(textures.clone()), *slider, suffix, knob, color);
    node.widget = Some(Box::new(widget));
}

fn slider(node: &mut Node) -> (&mut SliderWidget, &mut State) {
    node.widget::<SliderWidget>()
}

#[no_mangle]
pub extern "C" fn es_slider_value(node: &mut Node) -> f32 {
    slider(node).0.slider.value
}

/// Whether the value is left to the emulator.
#[no_mangle]
pub extern "C" fn es_slider_is_auto(node: &mut Node) -> bool {
    slider(node).0.slider.is_auto()
}

/// When its size changes. `font`: in the new size.
#[no_mangle]
pub extern "C" fn es_slider_fit(node: &mut Node, font: &Font) {
    let (slider, state) = slider(node);
    slider.fit(state.place.size, font.pen());
}

/// Takes the nearest value there is. False if it is the same one.
#[no_mangle]
pub extern "C" fn es_slider_set(node: &mut Node, value: f32) -> bool {
    let (slider, state) = slider(node);
    slider.set(state, value)
}

#[no_mangle]
pub extern "C" fn es_slider_set_auto(node: &mut Node, is_auto: bool) {
    let (slider, state) = slider(node);
    slider.set_auto(state, is_auto);
}

#[no_mangle]
pub extern "C" fn es_slider_set_color(node: &mut Node, color: u32) {
    slider(node).0.set_color(color);
}

/// A button is pressed. False if there is nothing on this side.
#[no_mangle]
pub extern "C" fn es_slider_press(node: &mut Node, is_right: bool, is_changed: &mut bool) -> bool {
    let (slider, state) = slider(node);
    let pressed = slider.press(state, is_right);
    *is_changed = pressed == Some(true);
    pressed.is_some()
}

#[no_mangle]
pub extern "C" fn es_slider_release(node: &mut Node) {
    slider(node).0.release();
}

/// Moves the value while a button is kept. It stops at each change and returns true: call it again with 0.
#[no_mangle]
pub extern "C" fn es_slider_elapse(node: &mut Node, elapsed: i32) -> bool {
    let (slider, state) = slider(node);
    slider.elapse(state, elapsed)
}

/// The pointer is at `x`, from the left of the slider. False if the value is the same.
#[no_mangle]
pub extern "C" fn es_slider_drag(node: &mut Node, x: i32) -> bool {
    let (slider, state) = slider(node);
    slider.drag(state, x)
}

/// Where the knob is in the slider. False if there is none.
#[no_mangle]
pub extern "C" fn es_slider_knob(node: &mut Node, out: &mut Area) -> bool {
    let (slider, state) = slider(node);
    let knob = slider.knob(state);
    *out = knob.unwrap_or_default();
    knob.is_some()
}

/// The value as it is shown.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_slider_text(node: &mut Node, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&slider(node).0.text());
}

/// `EsButtonLook`: the usual colors, then those of the button that is selected.
#[repr(C)]
pub struct ButtonLook {
    path: Text,
    filled_path: Text,
    corner: Pair,
    text: [u32; 2],
    back: [u32; 2],
}

/// Makes a button of a component. `is_usable`: it does something.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_button_init(
    node: &mut Node,
    textures: &Store,
    look: &ButtonLook,
    font: &Font,
    is_usable: bool,
) {
    // SAFETY: guaranteed by the caller
    let (path, filled_path) = unsafe { (look.path.get(), look.filled_path.get()) };
    let look = button_widget::Look {
        path: path.to_vec(),
        filled_path: filled_path.to_vec(),
        corner: look.corner,
        text: look.text,
        back: look.back,
    };
    let widget = ButtonWidget::new(Rc::new(textures.clone()), look, font.pen(), is_usable);
    node.widget = Some(Box::new(widget));
}

fn button(node: &mut Node) -> &mut ButtonWidget {
    node.widget::<ButtonWidget>().0
}

/// Gives the size that the button needs.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_button_set_text(node: &mut Node, text: Text, size: &mut Pair) {
    // SAFETY: guaranteed by the caller
    *size = button(node).set_text(unsafe { text.get() });
}

/// When its size or its padding changes.
#[no_mangle]
pub extern "C" fn es_button_fit(node: &mut Node) {
    let (button, state) = node.widget::<ButtonWidget>();
    button.fit(state);
}

#[no_mangle]
pub extern "C" fn es_button_select(node: &mut Node, is_selected: bool) {
    let button = button(node);
    button.is_selected = is_selected;
    button.update();
}

#[no_mangle]
pub extern "C" fn es_button_set_usable(node: &mut Node, is_usable: bool) {
    let button = button(node);
    button.is_usable = is_usable;
    button.update();
}

/// Null: those of the theme.
#[no_mangle]
pub extern "C" fn es_button_set_color(node: &mut Node, color: Option<&u32>) {
    let button = button(node);
    button.color = color.copied();
    button.update();
}

/// `has_frame`: even when it is not selected.
#[no_mangle]
pub extern "C" fn es_button_set_frame(node: &mut Node, has_frame: bool) {
    button(node).has_frame = has_frame;
}

/// By the mouse.
#[no_mangle]
pub extern "C" fn es_button_set_pressed(node: &mut Node, is_pressed: bool) {
    button(node).is_pressed = is_pressed;
}
