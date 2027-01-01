//! The rules of the custom shaders of the themes. C++ gives the children and properties of the
//! element and assigns the shader.

use crate::text::{Append, Text};
use es_utils::theme_shader::{self, Child, Property};
use std::ffi::c_void;

/// `EsThemeShaderProperty` of `es_rust_theme_shader.h`.
#[repr(C)]
pub struct ShaderProperty {
    name: Text,
    kind: u8,
    text: Text,
}

/// `EsThemeShaderChild` of `es_rust_theme_shader.h`.
#[repr(C)]
pub struct ShaderChild {
    kind: Text,
    first_property: usize,
    property_count: usize,
}

/// `EsThemeShaderInput` of `es_rust_theme_shader.h`.
#[repr(C)]
pub struct ShaderInput {
    children: *const ShaderChild,
    child_count: usize,
    properties: *const ShaderProperty,
    property_count: usize,
}

/// # Safety
/// `items` points to `count` valid items that nobody changes during `'a`, unless `count` is 0.
unsafe fn slice<'a, T>(items: *const T, count: usize) -> &'a [T] {
    if count == 0 {
        return &[];
    }
    // SAFETY: guaranteed by the caller
    unsafe { std::slice::from_raw_parts(items, count) }
}

/// Gives the path of the shader to `append_path` and its parameters, in map order, to `add_parameter`.
///
/// # Safety
/// The input arrays are valid, `type` is valid, the callbacks accept their output pointers, and
/// the callback `add_parameter` accepts `parameters_out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_shader_parse(
    input: &ShaderInput,
    shader_type: Text,
    path_out: *mut c_void,
    append_path: Append,
    parameters_out: *mut c_void,
    add_parameter: unsafe extern "C" fn(*mut c_void, Text, Text),
) -> bool {
    // SAFETY: guaranteed by the caller
    let (children, properties, shader_type) = unsafe {
        (
            slice(input.children, input.child_count),
            slice(input.properties, input.property_count),
            shader_type.get(),
        )
    };

    let child_properties: Vec<Vec<Property<'_>>> = children
        .iter()
        .map(|child| {
            let count = child.property_count;
            let start = child.first_property;
            let items = if count == 0 {
                &[][..]
            } else {
                properties
                    .get(start..start.saturating_add(count))
                    .unwrap_or(&[])
            };
            items
                .iter()
                .map(|property| {
                    // SAFETY: the texts of the properties are valid during the call
                    let (name, text) = unsafe { (property.name.get(), property.text.get()) };
                    Property {
                        name,
                        kind: property.kind,
                        text,
                    }
                })
                .collect()
        })
        .collect();

    let parsed_children: Vec<Child<'_>> = children
        .iter()
        .zip(&child_properties)
        .map(|(child, properties)| {
            // SAFETY: the type of the child is valid during the call
            let kind = unsafe { child.kind.get() };
            Child {
                kind,
                properties: properties.as_slice(),
            }
        })
        .collect();

    let shader = theme_shader::parse(&parsed_children, shader_type);
    if !shader.path.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { append_path(path_out, shader.path.as_ptr(), shader.path.len()) };
    }
    for (name, value) in &shader.parameters {
        // SAFETY: guaranteed by the caller
        unsafe {
            add_parameter(
                parameters_out,
                name.as_slice().into(),
                value.as_slice().into(),
            );
        }
    }
    !shader.path.is_empty()
}
