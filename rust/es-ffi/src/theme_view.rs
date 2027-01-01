//! The rules of the views and elements of the themes. C++ keeps the views, their elements and the
//! components.

use crate::text::{sink, Append, Text};
use es_utils::theme_view::{self, ComponentKind, Lookup};
use std::ffi::c_void;

/// Writes the base type of a view, or nothing when the view does not exist.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_view_base_type(
    exists: bool,
    base_type: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let base_type = unsafe { base_type.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(theme_view::base_type(exists, base_type)) };
}

/// The function, with its context, that translates a view name of the themes.
pub type Translate =
    unsafe extern "C" fn(context: *mut c_void, view: Text, out: *mut c_void, append: Append);

/// Writes the display name of a view, translating the view name when it has none.
///
/// # Safety
/// The texts are valid, `translate` accepts `context` and writes through `append` to `out`, and
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_view_display_name(
    exists: bool,
    view: Text,
    display_name: Text,
    context: *mut c_void,
    translate: Translate,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (view, display_name) = unsafe { (view.get(), display_name.get()) };
    match theme_view::display_name(exists, view, display_name) {
        theme_view::DisplayName::Name(name) | theme_view::DisplayName::Display(name) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(name) };
        }
        theme_view::DisplayName::Translate(name) => {
            // SAFETY: guaranteed by the caller
            unsafe { translate(context, name.into(), out, append) };
        }
    }
}

/// Whether a view exists and is custom.
#[no_mangle]
pub extern "C" fn es_theme_view_is_custom(exists: bool, is_custom: bool) -> bool {
    theme_view::is_custom_view(exists, is_custom)
}

/// What a lookup of an element gives.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_element_lookup(
    found: bool,
    actual_type: Text,
    expected_type: Text,
) -> Lookup {
    // SAFETY: guaranteed by the caller
    let (actual, expected) = unsafe { (actual_type.get(), expected_type.get()) };
    theme_view::element_lookup(found, actual, expected)
}

/// Whether an element has the expected type.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_type_matches(actual_type: Text, expected_type: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (actual, expected) = unsafe { (actual_type.get(), expected_type.get()) };
    theme_view::type_matches(actual, expected)
}

/// The component that an extra element of this type makes.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_component_kind(kind: Text) -> ComponentKind {
    // SAFETY: guaranteed by the caller
    theme_view::component_kind(unsafe { kind.get() })
}

/// Whether an extra element is imported. `has_storyboard` is asked for an activation event only when
/// the flags need it.
///
/// # Safety
/// `has_storyboard` accepts `element`, and `event` is valid for the duration of the call.
#[no_mangle]
pub unsafe extern "C" fn es_theme_extra_included(
    extra: i32,
    import_type: u32,
    element: *const c_void,
    has_storyboard: unsafe extern "C" fn(*const c_void, Text) -> bool,
) -> bool {
    theme_view::extra_included(extra, import_type, |event| {
        // SAFETY: guaranteed by the caller
        unsafe { has_storyboard(element, event.into()) }
    })
}
