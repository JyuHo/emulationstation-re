//! The rules of the views and subsets of a theme. C++ keeps the theme, its views and its subsets.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::theme_subset::{self, Choice, View};
use std::ffi::c_void;

/// `EsThemeViewName` of `es_rust_theme_subset.h`.
#[repr(C)]
pub struct ViewName {
    name: Text,
    display_name: Text,
}

/// `EsThemeSubsetInput` of `es_rust_theme_subset.h`.
#[repr(C)]
pub struct SubsetInput {
    subset: Text,
    name: Text,
    applies_to: Texts,
}

fn applies_to(subsets: &[SubsetInput]) -> Vec<Vec<&[u8]>> {
    subsets
        .iter()
        .map(|subset| {
            // SAFETY: the texts of the subsets are valid during the call
            unsafe { subset.applies_to.get() }
        })
        .collect()
}

/// Gives the views that can be chosen, with their display names.
///
/// # Safety
/// The views are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_views_of_theme(
    views: List<ViewName>,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text, Text),
) {
    // SAFETY: guaranteed by the caller
    let views = unsafe { views.get() };
    let parsed: Vec<View<'_>> = views
        .iter()
        .map(|view| {
            // SAFETY: the texts of the views are valid during the call
            let (name, display_name) = unsafe { (view.name.get(), view.display_name.get()) };
            View { name, display_name }
        })
        .collect();
    for view in theme_subset::views(&parsed) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, view.name.into(), view.display_name.into()) };
    }
}

/// Gives the places of the subsets whose name is `subset`.
///
/// # Safety
/// The subsets and the text are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_matches(
    subsets: List<SubsetInput>,
    subset: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, usize),
) {
    // SAFETY: guaranteed by the caller
    let (subsets, subset) = unsafe { (subsets.get(), subset.get()) };
    let applies = applies_to(subsets);
    let choices: Vec<Choice<'_>> = subsets
        .iter()
        .zip(&applies)
        .map(|(item, applies)| {
            // SAFETY: the texts of the subsets are valid during the call
            let (name, display) = unsafe { (item.subset.get(), item.name.get()) };
            Choice {
                subset: name,
                name: display,
                applies_to: applies.as_slice(),
            }
        })
        .collect();
    for place in theme_subset::matching(&choices, subset) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) };
    }
}

/// Gives the names of the subsets that apply to `of_view`.
///
/// # Safety
/// The subsets and the text are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_names(
    subsets: List<SubsetInput>,
    of_view: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text),
) {
    // SAFETY: guaranteed by the caller
    let (subsets, of_view) = unsafe { (subsets.get(), of_view.get()) };
    let applies = applies_to(subsets);
    let choices: Vec<Choice<'_>> = subsets
        .iter()
        .zip(&applies)
        .map(|(item, applies)| {
            // SAFETY: the texts of the subsets are valid during the call
            let (name, display) = unsafe { (item.subset.get(), item.name.get()) };
            Choice {
                subset: name,
                name: display,
                applies_to: applies.as_slice(),
            }
        })
        .collect();
    for name in theme_subset::names(&choices, of_view) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, name.into()) };
    }
}

/// Gives the name of the first subset with this name, or nothing.
///
/// # Safety
/// The subsets and the text are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_default_value(
    subsets: List<SubsetInput>,
    subset_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (subsets, subset_name) = unsafe { (subsets.get(), subset_name.get()) };
    let applies = applies_to(subsets);
    let choices: Vec<Choice<'_>> = subsets
        .iter()
        .zip(&applies)
        .map(|(item, applies)| {
            // SAFETY: the texts of the subsets are valid during the call
            let (name, display) = unsafe { (item.subset.get(), item.name.get()) };
            Choice {
                subset: name,
                name: display,
                applies_to: applies.as_slice(),
            }
        })
        .collect();
    if let Some(value) = theme_subset::default_value(&choices, subset_name) {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(value) };
    }
}
