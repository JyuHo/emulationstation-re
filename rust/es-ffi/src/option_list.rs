//! The options of a menu.

use crate::text::{Append, Text};
use es_utils::option_list::{self, OptionList, Shown};
use std::ffi::c_void;

/// `EsOptionListWarn` of `es_rust_option_list.h`.
type Warn = extern "C" fn(*mut c_void, Text);
/// `EsOptionListSame` of `es_rust_option_list.h`.
type Same = extern "C" fn(*mut c_void, i32) -> bool;
/// `EsOptionListCountText` of `es_rust_option_list.h`.
type CountText = extern "C" fn(*mut c_void, i32, *mut c_void, Append);

/// `EsOptionListRemoval` of `es_rust_option_list.h`.
#[repr(C)]
pub struct Removal {
    index: i32,
    selected_first: bool,
}

/// `EsOptionListHelp` of `es_rust_option_list.h`.
#[repr(C)]
pub struct Help {
    change: bool,
    select: bool,
}

fn give(bytes: &[u8], out: *mut c_void, append: Append) {
    if !bytes.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { append(out, bytes.as_ptr(), bytes.len()) };
    }
}

fn index_of(index: usize) -> i32 {
    i32::try_from(index).unwrap_or(i32::MAX)
}

fn warn_no_selection(context: *mut c_void, warn: Warn) {
    warn(context, option_list::NO_SELECTION_MESSAGE.into());
}

#[no_mangle]
pub extern "C" fn es_option_list_new(
    multi_select: bool,
    multi_select_show_names: bool,
) -> *mut OptionList {
    Box::into_raw(Box::new(OptionList::new(
        multi_select,
        multi_select_show_names,
    )))
}

/// # Safety
/// `list` comes from `es_option_list_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_free(list: *mut OptionList) {
    if !list.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(list) });
    }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_add_ex(
    list: &mut OptionList,
    name: Text,
    description: Text,
    selected: bool,
    tree_child: bool,
    distinct: bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (name, description) = unsafe { (name.get(), description.get()) };
    list.add_ex(name, description, selected, tree_child, distinct)
        .map_or(-1, index_of)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_add(
    list: &mut OptionList,
    name: Text,
    selected: bool,
    distinct: bool,
    tree_child: bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    list.add(name, selected, distinct, tree_child)
        .map_or(-1, index_of)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_add_group(list: &mut OptionList, name: Text) {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    list.add_group(name);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_remove(list: &mut OptionList, name: Text) -> Removal {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let removal = list.remove(name);
    Removal {
        index: removal.index.map_or(-1, index_of),
        selected_first: removal.selected_first,
    }
}

#[no_mangle]
pub extern "C" fn es_option_list_clear(list: &mut OptionList) {
    list.clear();
}

#[no_mangle]
pub extern "C" fn es_option_list_select_first(list: &mut OptionList) {
    list.select_first_item();
}

#[no_mangle]
pub extern "C" fn es_option_list_finish_range(list: &mut OptionList) -> bool {
    list.finish_range()
}

#[no_mangle]
pub extern "C" fn es_option_list_select_all(list: &mut OptionList) {
    list.select_all();
}

#[no_mangle]
pub extern "C" fn es_option_list_select_none(list: &mut OptionList) {
    list.select_none();
}

#[no_mangle]
pub extern "C" fn es_option_list_has_selection(list: &OptionList) -> bool {
    list.has_selection()
}

#[no_mangle]
pub extern "C" fn es_option_list_size(list: &OptionList) -> i32 {
    index_of(list.size())
}

/// # Safety
/// `list`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_selected_name(
    list: &OptionList,
    out: *mut c_void,
    append: Append,
) {
    give(list.selected_name(), out, append);
}

#[no_mangle]
pub extern "C" fn es_option_list_selected_index(list: &OptionList) -> i32 {
    list.selected_index().map_or(-1, index_of)
}

/// # Safety
/// `list` and `warn` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_selected_id(
    list: &OptionList,
    context: *mut c_void,
    warn: Warn,
) -> i32 {
    let selected = list.selected_id();
    if selected.warned {
        warn_no_selection(context, warn);
    }
    index_of(selected.index)
}

/// # Safety
/// `same` accepts `context` and indexes of `list`.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_changed(
    list: &OptionList,
    context: *mut c_void,
    same: Same,
) -> bool {
    list.changed(|index| same(context, index_of(index)))
}

/// # Safety
/// `same` accepts `context` and indexes of `list`; `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_item_display_name(
    list: &OptionList,
    context: *mut c_void,
    same: Same,
    out: *mut c_void,
    append: Append,
) -> bool {
    let Some(name) = list.item_display_name(|index| same(context, index_of(index))) else {
        return false;
    };
    give(name, out, append);
    true
}

/// # Safety
/// `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_entry_name(
    list: &OptionList,
    index: i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    let Some(entry) = list.entry(index) else {
        return false;
    };
    give(&entry.name, out, append);
    true
}

/// # Safety
/// `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_entry_description(
    list: &OptionList,
    index: i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    let Some(entry) = list.entry(index) else {
        return false;
    };
    give(&entry.description, out, append);
    true
}

/// # Safety
/// `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_entry_group(
    list: &OptionList,
    index: i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    let Some(entry) = list.entry(index) else {
        return false;
    };
    give(&entry.group, out, append);
    true
}

#[no_mangle]
pub extern "C" fn es_option_list_entry_selected(list: &OptionList, index: i32) -> bool {
    list.entry(index).is_some_and(|entry| entry.selected)
}

#[no_mangle]
pub extern "C" fn es_option_list_entry_tree_child(list: &OptionList, index: i32) -> bool {
    list.entry(index).is_some_and(|entry| entry.tree_child)
}

#[no_mangle]
pub extern "C" fn es_option_list_toggle(list: &mut OptionList, index: i32) -> bool {
    usize::try_from(index)
        .ok()
        .and_then(|index| list.toggle(index))
        .unwrap_or(false)
}

/// # Safety
/// `warn` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_choose(
    list: &mut OptionList,
    index: i32,
    context: *mut c_void,
    warn: Warn,
) -> bool {
    let Some(index) = usize::try_from(index).ok() else {
        return false;
    };
    let Some(warned) = list.choose(index) else {
        return false;
    };
    if warned {
        warn_no_selection(context, warn);
    }
    true
}

/// # Safety
/// `warn` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_move(
    list: &mut OptionList,
    right: bool,
    context: *mut c_void,
    warn: Warn,
) -> bool {
    let moved = list.move_selection(right);
    if moved.warned {
        warn_no_selection(context, warn);
    }
    moved.moved
}

/// # Safety
/// `same` accepts `context` and indexes of `list`.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_refill_finish(
    list: &mut OptionList,
    current_differs_from_initial: bool,
    context: *mut c_void,
    same: Same,
) -> bool {
    list.refill_finish(current_differs_from_initial, |index| {
        same(context, index_of(index))
    })
}

/// # Safety
/// `list`, `count_text`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_option_list_shown(
    list: &OptionList,
    context: *mut c_void,
    count_text: CountText,
    out: *mut c_void,
    append: Append,
) -> u8 {
    match list.shown() {
        Shown::Nothing => 0,
        Shown::Single(text) => {
            give(&text, out, append);
            1
        }
        Shown::Names(text) => {
            give(&text, out, append);
            2
        }
        Shown::Count(count) => {
            count_text(context, index_of(count), out, append);
            3
        }
    }
}

#[no_mangle]
pub extern "C" fn es_option_list_help(list: &OptionList) -> Help {
    let help = list.help();
    Help {
        change: help.change,
        select: help.select,
    }
}

#[no_mangle]
pub extern "C" fn es_option_list_popup_opened(list: &mut OptionList) {
    list.popup_opened();
}

#[no_mangle]
pub extern "C" fn es_option_list_popup_closed(list: &mut OptionList) -> bool {
    list.popup_closed()
}

#[no_mangle]
pub extern "C" fn es_option_list_request_fill(list: &mut OptionList) -> bool {
    list.request_fill()
}

#[no_mangle]
pub extern "C" fn es_option_list_can_apply_fill(list: &OptionList) -> bool {
    list.can_apply_fill()
}

#[no_mangle]
pub extern "C" fn es_option_list_take_fill(list: &mut OptionList) -> bool {
    list.take_fill()
}

#[no_mangle]
pub extern "C" fn es_option_list_popup_open(list: &OptionList) -> bool {
    list.popup_open()
}

#[no_mangle]
pub extern "C" fn es_option_list_has_pending_fill(list: &OptionList) -> bool {
    list.has_pending_fill()
}
