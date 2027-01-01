//! The rules of the lists of games.

use crate::list::List;
use crate::text::{sink, Append, ByValue, Text};
use es_utils::game_list_view::{
    self, EntryKind, ListKind, MediaTarget, QuickButtons, SelectedAction,
};
use es_utils::list_actions::Action;
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_game_list_selected_action(
    has_stack: bool,
    ByValue(kind): ByValue<EntryKind>,
    is_parent: bool,
) -> SelectedAction {
    game_list_view::selected_action(has_stack, kind, is_parent)
}

#[no_mangle]
pub extern "C" fn es_game_list_quick_buttons(
    ByValue(kind): ByValue<ListKind>,
    horizontal_carousel: bool,
) -> QuickButtons {
    game_list_view::quick_buttons(kind, horizontal_carousel)
}

#[no_mangle]
pub extern "C" fn es_game_list_starts_on_parent(
    show_parent_folder: bool,
    has_stack: bool,
    count: usize,
    cursor: usize,
) -> bool {
    game_list_view::starts_on_parent(show_parent_folder, has_stack, count, cursor)
}

/// `EsParentFolderChild` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct ParentFolderChild {
    path: Text,
    image: Text,
}

/// Gives the picture of the parent folder `..` in a grid.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_parent_folder_image(
    stack_size: usize,
    is_group_child: bool,
    theme_logo: Text,
    start_path: Text,
    children: List<ParentFolderChild>,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (theme_logo, start_path) = unsafe { (theme_logo.get(), start_path.get()) };
    // SAFETY: guaranteed by the caller
    let children = unsafe { children.get() };
    let children: Vec<(&[u8], &[u8])> = children
        .iter()
        .map(|child| {
            // SAFETY: guaranteed by the caller
            let (path, image) = unsafe { (child.path.get(), child.image.get()) };
            (path, image)
        })
        .collect();
    let image = game_list_view::parent_folder_image(
        stack_size,
        is_group_child,
        theme_logo,
        start_path,
        &children,
    );
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    append(image);
}

#[no_mangle]
pub extern "C" fn es_game_list_media_target(ByValue(action): ByValue<Action>) -> MediaTarget {
    game_list_view::media_target(action)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_cheevo_id(value: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    game_list_view::cheevo_id(unsafe { value.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_is_pdf(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_list_view::is_pdf(unsafe { path.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_binding_is_game_media(binding: Text) -> bool {
    // SAFETY: guaranteed by the caller
    game_list_view::binding_is_game_media(unsafe { binding.get() })
}

/// # Safety
/// The text is valid and `has_media` tells whether the component has its media.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_shows_game_media(binding: Text, has_media: bool) -> bool {
    // SAFETY: guaranteed by the caller
    game_list_view::shows_game_media(unsafe { binding.get() }, has_media)
}
