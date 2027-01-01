//! The children of a folder that a view shows, and the walk to the cursor.

use crate::text::{append_to_vec, Append};
use es_utils::folder_display::{self, CursorHost, Host, Rules};
use std::ffi::c_void;

type AddFile = unsafe extern "C" fn(*mut c_void, *mut c_void);

/// `EsFolderDisplayHost` of `es_rust_folder_display.h`.
#[repr(C)]
pub struct HostData {
    context: *mut c_void,
    system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    source: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    view_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    is_game: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_folder: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_virtual_storage: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    hidden: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    kid_game: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    child_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> usize,
    file_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    unique_game: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    system_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    folder_view_mode: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    is_game_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_collection: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_group_child: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    system_show_hidden: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    system_hidden_extensions: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    show_favorites_first: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    show_hidden_files: unsafe extern "C" fn(*mut c_void) -> bool,
    force_disable_filters: unsafe extern "C" fn(*mut c_void) -> bool,
    show_folders_first: unsafe extern "C" fn(*mut c_void) -> bool,
    is_kiosk: unsafe extern "C" fn(*mut c_void) -> bool,
    is_kid: unsafe extern "C" fn(*mut c_void) -> bool,
    items: unsafe extern "C" fn(*mut c_void, *mut c_void, bool, *mut c_void, *mut c_void, AddFile),
    hidden_versions: unsafe extern "C" fn(*mut c_void, *const *const c_void, usize, bool, *mut u8),
    index: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    index_is_filtered: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    index_score: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void) -> i32,
    index_has_relevancy: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    displayed_children: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, AddFile),
    stack_push: unsafe extern "C" fn(*mut c_void, *mut c_void),
    stack_pop: unsafe extern "C" fn(*mut c_void),
    stack_empty: unsafe extern "C" fn(*mut c_void) -> bool,
}

#[repr(C)]
pub struct RulesData {
    use_scores: bool,
    folders_first: bool,
    favorites_first: bool,
}

unsafe extern "C" fn add_node(out: *mut c_void, file: *mut c_void) {
    // SAFETY: `out` is the `Vec<*mut c_void>` of the call that gave this callback.
    unsafe { (*out.cast::<Vec<*mut c_void>>()).push(file) }
}

fn some_handle(handle: *mut c_void) -> Option<*mut c_void> {
    Some(handle).filter(|handle| !handle.is_null())
}

fn collect_text(
    callback: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    context: *mut c_void,
    handle: *mut c_void,
) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before returning and keeps no pointer to it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

struct Callbacks<'a> {
    host: &'a HostData,
}

// SAFETY of the calls: every callback only uses its handles during the call and copies a text into
// the output before returning; the text passed to it is valid during the call.
impl Host for Callbacks<'_> {
    type Node = *mut c_void;

    fn system(&self, folder: *mut c_void) -> Option<*mut c_void> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.system)(self.host.context, folder) })
    }

    fn source(&self, file: *mut c_void) -> Option<*mut c_void> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.source)(self.host.context, file) })
    }

    fn view_system(&self, system: *mut c_void) -> Option<*mut c_void> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.view_system)(self.host.context, system) })
    }

    fn is_game(&self, file: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_game)(self.host.context, file) }
    }

    fn is_folder(&self, file: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_folder)(self.host.context, file) }
    }

    fn is_virtual_storage(&self, folder: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_virtual_storage)(self.host.context, folder) }
    }

    fn hidden(&self, file: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.hidden)(self.host.context, file) }
    }

    fn kid_game(&self, file: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.kid_game)(self.host.context, file) }
    }

    fn child_count(&self, folder: *mut c_void) -> usize {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.child_count)(self.host.context, folder) }
    }

    fn file_name(&self, file: *mut c_void) -> Vec<u8> {
        collect_text(self.host.file_name, self.host.context, file)
    }

    fn unique_game(&self, folder: *mut c_void) -> Option<*mut c_void> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.unique_game)(self.host.context, folder) })
    }

    fn system_name(&self, system: *mut c_void) -> Vec<u8> {
        collect_text(self.host.system_name, self.host.context, system)
    }

    fn folder_view_mode(&self, system: *mut c_void) -> Vec<u8> {
        collect_text(self.host.folder_view_mode, self.host.context, system)
    }

    fn is_game_system(&self, system: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_game_system)(self.host.context, system) }
    }

    fn is_collection(&self, system: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_collection)(self.host.context, system) }
    }

    fn is_group_child(&self, system: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_group_child)(self.host.context, system) }
    }

    fn system_show_hidden(&self, system: *mut c_void) -> Vec<u8> {
        collect_text(self.host.system_show_hidden, self.host.context, system)
    }

    fn system_hidden_extensions(&self, system: *mut c_void) -> Vec<u8> {
        collect_text(
            self.host.system_hidden_extensions,
            self.host.context,
            system,
        )
    }

    fn show_favorites_first(&self, system: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.show_favorites_first)(self.host.context, system) }
    }

    fn show_hidden_files(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.show_hidden_files)(self.host.context) }
    }

    fn force_disable_filters(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.force_disable_filters)(self.host.context) }
    }

    fn show_folders_first(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.show_folders_first)(self.host.context) }
    }

    fn is_kiosk(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_kiosk)(self.host.context) }
    }

    fn is_kid(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_kid)(self.host.context) }
    }

    fn items(
        &self,
        folder: *mut c_void,
        flat: bool,
        view_system: Option<*mut c_void>,
    ) -> Vec<*mut c_void> {
        let mut out = Vec::new();
        let view_system = view_system.unwrap_or(std::ptr::null_mut());
        // SAFETY: the callback adds handles to `out` and keeps no pointer to it.
        unsafe {
            (self.host.items)(
                self.host.context,
                folder,
                flat,
                view_system,
                (&raw mut out).cast(),
                add_node,
            );
        }
        out
    }

    fn hidden_versions(&self, items: &[*mut c_void], is_collection: bool) -> Vec<bool> {
        let mut flags = vec![0u8; items.len()];
        let pointers: Vec<*const c_void> =
            items.iter().map(|item| *item as *const c_void).collect();
        let pointer = if pointers.is_empty() {
            std::ptr::null()
        } else {
            pointers.as_ptr()
        };
        // SAFETY: the callback writes one byte for each of the `count` items and keeps no pointer.
        unsafe {
            (self.host.hidden_versions)(
                self.host.context,
                pointer,
                items.len(),
                is_collection,
                flags.as_mut_ptr(),
            );
        }
        flags.into_iter().map(|flag| flag != 0).collect()
    }

    fn index(&self, system: *mut c_void) -> Option<*mut c_void> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.index)(self.host.context, system) })
    }

    fn index_is_filtered(&self, index: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.index_is_filtered)(self.host.context, index) }
    }

    fn index_score(&self, index: *mut c_void, file: *mut c_void) -> i32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.index_score)(self.host.context, index, file) }
    }

    fn index_has_relevancy(&self, index: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.index_has_relevancy)(self.host.context, index) }
    }
}

impl CursorHost for Callbacks<'_> {
    type Node = *mut c_void;

    fn is_folder(&self, file: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_folder)(self.host.context, file) }
    }

    fn displayed_children(&self, folder: *mut c_void) -> Vec<*mut c_void> {
        let mut out = Vec::new();
        // SAFETY: the callback adds handles to `out` and keeps no pointer to it.
        unsafe {
            (self.host.displayed_children)(
                self.host.context,
                folder,
                (&raw mut out).cast(),
                add_node,
            );
        }
        out
    }

    fn stack_push(&self, folder: *mut c_void) {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.stack_push)(self.host.context, folder) }
    }

    fn stack_pop(&self) {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.stack_pop)(self.host.context) }
    }

    fn stack_empty(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.stack_empty)(self.host.context) }
    }
}

/// The items of a folder after filtering, the scores and the rules of the sort.
///
/// # Safety
/// The host is valid, its callbacks accept the paths and outputs of the header, and `append` accepts
/// `out`.
#[no_mangle]
pub unsafe extern "C" fn es_folder_display_list(
    host: &HostData,
    folder: *mut c_void,
    items_out: *mut c_void,
    add_item: AddFile,
    scores_out: *mut c_void,
    add_score: unsafe extern "C" fn(*mut c_void, *mut c_void, i32),
    rules: *mut RulesData,
) {
    let callbacks = Callbacks { host };
    let listed = folder_display::display(&callbacks, folder);
    for item in listed.items {
        // SAFETY: guaranteed by the caller
        unsafe { add_item(items_out, item) };
    }
    for (item, score) in listed.scores {
        // SAFETY: guaranteed by the caller
        unsafe { add_score(scores_out, item, score) };
    }
    if !rules.is_null() {
        let Rules {
            use_scores,
            folders_first,
            favorites_first,
        } = listed.rules;
        // SAFETY: guaranteed by the caller
        unsafe {
            *rules = RulesData {
                use_scores,
                folders_first,
                favorites_first,
            }
        };
    }
}

/// The list of the folder that holds the cursor, or null.
///
/// # Safety
/// The host is valid, its callbacks accept the handles and stack of the header, and `addResult`
/// accepts `resultOut`.
#[no_mangle]
pub unsafe extern "C" fn es_folder_find_at_cursor(
    host: &HostData,
    folder: *mut c_void,
    to_find: *mut c_void,
    result_out: *mut c_void,
    add_result: AddFile,
) -> bool {
    let callbacks = Callbacks { host };
    let Some(items) = folder_display::find_at_cursor(&callbacks, folder, to_find) else {
        return false;
    };
    for item in items {
        // SAFETY: guaranteed by the caller
        unsafe { add_result(result_out, item) };
    }
    true
}
