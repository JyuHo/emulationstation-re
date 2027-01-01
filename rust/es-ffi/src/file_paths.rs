//! The paths, breadcrumbs and names of files.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::file_paths;
use std::ffi::c_void;

/// `EsFilePathsHost` of `es_rust_file_paths.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    parent: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    source_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    root_folder: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    parent_group: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    path: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    own_path: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    start_path: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    system_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    collection_bundle_name: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    metadata_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    display_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    mame_real_name: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    is_game: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_collection: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_group_child: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_arcade_or_neogeo: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    show_filenames: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
}

type TextCallback = unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append);

fn collect_text(callback: TextCallback, context: *mut c_void, handle: *mut c_void) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

fn some_handle(handle: *mut c_void) -> Option<*mut c_void> {
    Some(handle).filter(|handle| !handle.is_null())
}

struct Callbacks<'a> {
    host: &'a Host,
}

// SAFETY of the calls: every callback only uses its handles during the call, copies the text into its
// output during the call, and the text that is passed to it is valid during the call.
impl file_paths::Host for Callbacks<'_> {
    type Node = *mut c_void;

    fn parent(&self, file: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.parent)(self.host.context, file) })
    }

    fn system(&self, file: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.system)(self.host.context, file) })
    }

    fn source_system(&self, file: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.source_system)(self.host.context, file) })
    }

    fn root_folder(&self, system: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.root_folder)(self.host.context, system) })
    }

    fn parent_group(&self, system: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        some_handle(unsafe { (self.host.parent_group)(self.host.context, system) })
    }

    fn name(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.name, self.host.context, file)
    }

    fn path(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.path, self.host.context, file)
    }

    fn own_path(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.own_path, self.host.context, file)
    }

    fn start_path(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.start_path, self.host.context, file)
    }

    fn system_name(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.system_name, self.host.context, system)
    }

    fn collection_bundle_name(&self) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        unsafe {
            (self.host.collection_bundle_name)(
                self.host.context,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn metadata_name(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.metadata_name, self.host.context, file)
    }

    fn display_name(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.display_name, self.host.context, file)
    }

    fn mame_real_name(&self, stem: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `stem` and `out` are valid during the call, and the callback appends to `out`.
        unsafe {
            (self.host.mame_real_name)(
                self.host.context,
                stem.into(),
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn is_game(&self, file: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_game)(self.host.context, file) }
    }

    fn is_collection(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_collection)(self.host.context, system) }
    }

    fn is_group_child(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_group_child)(self.host.context, system) }
    }

    fn is_arcade_or_neogeo(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_arcade_or_neogeo)(self.host.context, system) }
    }

    fn show_filenames(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.show_filenames)(self.host.context, system) }
    }
}

/// The breadcrumb of a file.
///
/// # Safety
/// The texts of `host` are valid, `file` is one of its handles, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_breadcrumb_path(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    let path = file_paths::breadcrumb(&callbacks, file);
    // SAFETY: `append` copies the text into `out` during the call.
    unsafe { sink(out, append)(&path) }
}

/// The name of a file in the settings.
///
/// # Safety
/// The texts of `host` are valid, `file` is one of its handles, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_configuration_name(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    let name = file_paths::configuration_name(&callbacks, file);
    // SAFETY: `append` copies the text into `out` during the call.
    unsafe { sink(out, append)(&name) }
}

/// The path of a file, or the start path of its system.
///
/// # Safety
/// The texts of `host` are valid, `file` is one of its handles, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_path(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    let path = file_paths::path(&callbacks, file);
    // SAFETY: `append` copies the text into `out` during the call.
    unsafe { sink(out, append)(&path) }
}

/// The display name that is cached for a file.
///
/// # Safety
/// The texts of `host` are valid, `file` is one of its handles, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_display_name(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    let name = file_paths::display_name(&callbacks, file);
    // SAFETY: `append` copies the text into `out` during the call.
    unsafe { sink(out, append)(&name) }
}

/// The name that `getName()` gives.
///
/// # Safety
/// The texts of `host` are valid, `file` is one of its handles, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_name(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    let name = file_paths::name(&callbacks, file);
    // SAFETY: `append` copies the text into `out` during the call.
    unsafe { sink(out, append)(&name) }
}
