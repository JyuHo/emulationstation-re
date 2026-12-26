//! The effects of the themes.

use crate::text::{sink, Append, Text};
use es_utils::shaders::{self, Area};
use std::ffi::c_void;

/// The code of a shader for the driver, with the `part` of the file that it is.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_shader_code(
    file: Text,
    part: Text,
    version: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&shaders::code(file.get(), part.get(), version.get())) };
}

/// Reads a `.glslp` file: the paths of its shaders, then its parameters.
///
/// # Safety
/// The text is valid, and the functions accept `out`.
#[no_mangle]
pub unsafe extern "C" fn es_shader_preset(
    file: Text,
    out: *mut c_void,
    add_shader: Append,
    add_parameter: unsafe extern "C" fn(out: *mut c_void, name: Text, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let preset = shaders::preset(unsafe { file.get() });
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add_shader) };
    for shader in &preset.shaders {
        add(shader);
    }
    for (name, value) in &preset.parameters {
        // SAFETY: guaranteed by the caller
        unsafe { add_parameter(out, name.as_slice().into(), value.as_slice().into()) };
    }
}

/// The four numbers that a theme gives to a shader.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_shader_four_numbers(value: Text, numbers: &mut [f32; 4]) {
    // SAFETY: guaranteed by the caller
    *numbers = shaders::four_numbers(unsafe { value.get() });
}

/// Returns whether the effect is on the screen.
#[no_mangle]
pub extern "C" fn es_effect_area(place: &[f32; 4], smaller: f32, area: &mut Area) -> bool {
    let found = shaders::area(*place, smaller);
    *area = found.unwrap_or_default();
    found.is_some()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_effect_smaller_for_blur(blur: Text) -> f32 {
    // SAFETY: guaranteed by the caller
    shaders::smaller_for_blur(unsafe { blur.get() })
}

#[no_mangle]
pub extern "C" fn es_effect_corners(area: &Area, is_turned: bool, corners: &mut [[f32; 4]; 4]) {
    *corners = shaders::corners(area, is_turned);
}
