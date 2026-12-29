//! The screen shaders of the themes.

use crate::text::{Append, Text};
use es_utils::post_process_shader::{self, Action, PostProcessShader, ThemeProperty};
use std::ffi::c_void;

/// `EsPostProcessShaderProperty` of `es_rust_post_process_shader.h`.
#[repr(C)]
pub struct EsProperty {
    name: Text,
    is_string: bool,
    text: Text,
}

/// `EsPostProcessShaderPlan` of `es_rust_post_process_shader.h`.
#[repr(C)]
pub struct ShaderPlan {
    action: u8,
    draw_debug: bool,
}

fn give(value: &[u8], out: *mut c_void, append: Append) {
    if !value.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { append(out, value.as_ptr(), value.len()) };
    }
}

#[no_mangle]
pub extern "C" fn es_post_process_shader_new() -> *mut PostProcessShader {
    Box::into_raw(Box::new(PostProcessShader::default()))
}

/// # Safety
/// `shader` comes from `es_post_process_shader_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_post_process_shader_free(shader: *mut PostProcessShader) {
    if !shader.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(shader) });
    }
}

/// Applies the properties of an element of a theme.
///
/// # Safety
/// `properties` has `count` valid items, and its texts are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_post_process_shader_apply_theme(
    shader: &mut PostProcessShader,
    properties: *const EsProperty,
    count: usize,
) {
    // SAFETY: guaranteed by the caller
    let properties = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(properties, count) }
    };
    let properties: Vec<ThemeProperty> = properties
        .iter()
        .map(|property| ThemeProperty {
            // SAFETY: guaranteed by the caller
            name: unsafe { property.name.get() },
            is_string: property.is_string,
            // SAFETY: guaranteed by the caller
            text: unsafe { property.text.get() },
        })
        .collect();
    shader.apply_theme(&properties);
}

/// Gives the path of the shader.
///
/// # Safety
/// `shader`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_post_process_shader_path(
    shader: &PostProcessShader,
    out: *mut c_void,
    append: Append,
) {
    give(shader.path(), out, append);
}

/// Gives the parameters of the shader, one by one.
///
/// # Safety
/// `shader` and `add` are valid, and `add` accepts `out` for the texts.
#[no_mangle]
pub unsafe extern "C" fn es_post_process_shader_parameters(
    shader: &PostProcessShader,
    out: *mut c_void,
    add: extern "C" fn(*mut c_void, Text, Text),
) {
    for (name, value) in shader.parameters() {
        add(out, name.into(), value.into());
    }
}

/// Gives the property of the component and returns true, or returns false to use the one of a GuiComponent.
///
/// # Safety
/// `shader`, `name`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_post_process_shader_get_property(
    shader: &PostProcessShader,
    name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(value) = shader.get_property(unsafe { name.get() }) else {
        return false;
    };
    give(value, out, append);
    true
}

/// Stores a property of the component and returns true, or returns false to use the one of a GuiComponent.
///
/// # Safety
/// `shader`, `name` and `value` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_post_process_shader_set_property(
    shader: &mut PostProcessShader,
    name: Text,
    is_string: bool,
    value: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, value) = unsafe { (name.get(), value.get()) };
    shader.set_property(name, is_string, value)
}

/// Whether render() shows the shader: the component is visible and has a path.
#[no_mangle]
pub extern "C" fn es_post_process_shader_should_render(
    shader: &PostProcessShader,
    is_visible: bool,
) -> bool {
    shader.should_render(is_visible)
}

/// What render() has to do once it knows whether the component is on the screen.
#[no_mangle]
pub extern "C" fn es_post_process_shader_plan(
    shader: &PostProcessShader,
    is_on_screen: bool,
    clip_rect: &[f32; 4],
    is_launch_transition_running: bool,
    is_debug_image: bool,
) -> ShaderPlan {
    let plan = shader.plan(
        is_on_screen,
        *clip_rect,
        is_launch_transition_running,
        is_debug_image,
    );
    ShaderPlan {
        action: match plan.action {
            Action::Skip => 0,
            Action::Apply => 1,
            Action::Capture => 2,
        },
        draw_debug: plan.draw_debug,
    }
}

/// Whether the renderer left a texture: the number it was given is not `(unsigned int)-1`.
#[no_mangle]
pub extern "C" fn es_post_process_shader_has_texture(texture_id: u32) -> bool {
    post_process_shader::has_texture(texture_id)
}
