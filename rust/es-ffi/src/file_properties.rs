//! The properties of games and folders and their bindable parent.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::file_properties::{self, DisplayName, Flag, Media, Property};
use std::ffi::c_void;

/// `EsFilePropertiesHost` of `es_rust_file_properties.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    path: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    genre: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    media_path: unsafe extern "C" fn(*mut c_void, *mut c_void, u8, *mut c_void, Append),
    display_name: unsafe extern "C" fn(*mut c_void, *mut c_void, u8, *mut c_void, Append),
    system_full_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    flag: unsafe extern "C" fn(*mut c_void, *mut c_void, u8) -> bool,
    metadata_exists: unsafe extern "C" fn(*mut c_void, *mut c_void, Text) -> bool,
    metadata_value: unsafe extern "C" fn(*mut c_void, *mut c_void, Text, *mut c_void, Append),
    metadata_type: unsafe extern "C" fn(*mut c_void, *mut c_void, Text) -> u8,
    preload_medias: unsafe extern "C" fn(*mut c_void) -> bool,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    to_time: unsafe extern "C" fn(*mut c_void, Text) -> i64,
    format_time: unsafe extern "C" fn(*mut c_void, i64, Text, *mut c_void, Append),
    save_state_enabled: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    save_state_exists: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    file_type: unsafe extern "C" fn(*mut c_void, *mut c_void) -> u8,
    parent: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    source_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    is_collection: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_group_child: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_group: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    parent_group: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    folder_view_mode: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    root_folder: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    system_bindable: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    folder_child_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> usize,
    folder_children: unsafe extern "C" fn(
        *mut c_void,
        *mut c_void,
        *mut c_void,
        unsafe extern "C" fn(*mut c_void, *mut c_void),
    ),
    folder_unique_game: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    folder_virtual_display: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    breadcrumb: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
}

type TextCallback = unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append);
type IndexedTextCallback = unsafe extern "C" fn(*mut c_void, *mut c_void, u8, *mut c_void, Append);

fn collect_text(callback: TextCallback, context: *mut c_void, handle: *mut c_void) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

fn collect_indexed_text(
    callback: IndexedTextCallback,
    context: *mut c_void,
    handle: *mut c_void,
    index: u8,
) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, index, (&raw mut out).cast(), append_to_vec);
    }
    out
}

unsafe extern "C" fn add_child(out: *mut c_void, child: *mut c_void) {
    // SAFETY: `out` is the vector of children that `folder_children` keeps during the callback.
    unsafe {
        (*out.cast::<Vec<*mut c_void>>()).push(child);
    }
}

struct Callbacks<'a> {
    host: &'a Host,
}

// SAFETY of the calls: every callback only uses its handles during the call, copies the text into its
// output during the call, and the text that is passed to it is valid during the call.
impl file_properties::Host for Callbacks<'_> {
    type Node = *mut c_void;

    fn name(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.name, self.host.context, file)
    }

    fn path(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.path, self.host.context, file)
    }

    fn genre(&self, file: Self::Node) -> Vec<u8> {
        collect_text(self.host.genre, self.host.context, file)
    }

    fn media_path(&self, file: Self::Node, media: Media) -> Vec<u8> {
        collect_indexed_text(self.host.media_path, self.host.context, file, media as u8)
    }

    fn display_name(&self, file: Self::Node, name: DisplayName) -> Vec<u8> {
        collect_indexed_text(self.host.display_name, self.host.context, file, name as u8)
    }

    fn system_full_name(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.system_full_name, self.host.context, system)
    }

    fn flag(&self, file: Self::Node, flag: Flag) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.flag)(self.host.context, file, flag as u8) }
    }

    fn metadata_exists(&self, file: Self::Node, key: &[u8]) -> bool {
        // SAFETY: `key` is valid during the call
        unsafe { (self.host.metadata_exists)(self.host.context, file, key.into()) }
    }

    fn metadata_value(&self, file: Self::Node, key: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `key` and `out` are valid during the call, and the callback appends to `out`
        unsafe {
            (self.host.metadata_value)(
                self.host.context,
                file,
                key.into(),
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn metadata_type(&self, file: Self::Node, key: &[u8]) -> u8 {
        // SAFETY: `key` is valid during the call
        unsafe { (self.host.metadata_type)(self.host.context, file, key.into()) }
    }

    fn preload_medias(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.preload_medias)(self.host.context) }
    }

    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: `path` is valid during the call
        unsafe { (self.host.exists)(self.host.context, path.into()) }
    }

    fn to_time(&self, text: &[u8]) -> i64 {
        // SAFETY: `text` is valid during the call
        unsafe { (self.host.to_time)(self.host.context, text.into()) }
    }

    fn format_time(&self, time: i64, format: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `format` and `out` are valid during the call, and the callback appends to `out`
        unsafe {
            (self.host.format_time)(
                self.host.context,
                time,
                format.into(),
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn save_state_enabled(&self, file: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.save_state_enabled)(self.host.context, file) }
    }

    fn save_state_exists(&self, file: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.save_state_exists)(self.host.context, file) }
    }

    fn file_type(&self, file: Self::Node) -> u8 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.file_type)(self.host.context, file) }
    }

    fn parent(&self, file: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        let parent = unsafe { (self.host.parent)(self.host.context, file) };
        Some(parent).filter(|parent| !parent.is_null())
    }

    fn system(&self, file: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        let system = unsafe { (self.host.system)(self.host.context, file) };
        Some(system).filter(|system| !system.is_null())
    }

    fn source_system(&self, file: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        let system = unsafe { (self.host.source_system)(self.host.context, file) };
        Some(system).filter(|system| !system.is_null())
    }

    fn is_collection(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_collection)(self.host.context, system) }
    }

    fn is_group_child(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_group_child)(self.host.context, system) }
    }

    fn is_group(&self, system: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.is_group)(self.host.context, system) }
    }

    fn parent_group(&self, system: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        let group = unsafe { (self.host.parent_group)(self.host.context, system) };
        Some(group).filter(|group| !group.is_null())
    }

    fn folder_view_mode(&self, system: Self::Node) -> Vec<u8> {
        collect_text(self.host.folder_view_mode, self.host.context, system)
    }

    fn root_folder(&self, system: Self::Node) -> Option<Self::Node> {
        // SAFETY: guaranteed by the host
        let folder = unsafe { (self.host.root_folder)(self.host.context, system) };
        Some(folder).filter(|folder| !folder.is_null())
    }

    fn folder_child_count(&self, folder: Self::Node) -> usize {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.folder_child_count)(self.host.context, folder) }
    }

    fn folder_children(&self, folder: Self::Node) -> Vec<Self::Node> {
        let mut children: Vec<Self::Node> = Vec::new();
        // SAFETY: `children` is valid during the call, and the callback adds handles to it
        unsafe {
            (self.host.folder_children)(
                self.host.context,
                folder,
                (&raw mut children).cast(),
                add_child,
            );
        }
        children
    }

    fn folder_unique_game(&self, folder: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.folder_unique_game)(self.host.context, folder) }
    }

    fn folder_virtual_display(&self, folder: Self::Node) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.folder_virtual_display)(self.host.context, folder) }
    }

    fn breadcrumb(&self, folder: Self::Node) -> Vec<u8> {
        collect_text(self.host.breadcrumb, self.host.context, folder)
    }
}

const KIND_STRING: u8 = 0;
const KIND_PATH: u8 = 1;
const KIND_INT: u8 = 2;
const KIND_FLOAT: u8 = 3;
const KIND_BOOL: u8 = 4;
const KIND_BINDABLE: u8 = 5;
const KIND_NULL: u8 = 6;

/// `EsFileProperty` of `es_rust_file_properties.h`.
#[repr(C)]
pub struct FileProperty {
    kind: u8,
    integer: i32,
    number: f64,
    boolean: bool,
    bindable: *mut c_void,
}

/// The value of a property. Texts and paths are given to `append`.
///
/// # Safety
/// The texts of `host` are valid, `file` is one of its handles, `name` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_property(
    host: &Host,
    file: *mut c_void,
    name: Text,
    out: *mut c_void,
    append: Append,
) -> FileProperty {
    // SAFETY: the text of `name` is valid during the call.
    let name = unsafe { name.get() };
    let callbacks = Callbacks { host };
    let value = file_properties::property(&callbacks, file, name);
    let mut result = FileProperty {
        kind: KIND_NULL,
        integer: 0,
        number: 0.0,
        boolean: false,
        bindable: std::ptr::null_mut(),
    };
    match value {
        Property::String(text) => {
            result.kind = KIND_STRING;
            // SAFETY: `append` copies the text into `out` during the call.
            unsafe { sink(out, append)(&text) };
        }
        Property::Path(path) => {
            result.kind = KIND_PATH;
            // SAFETY: `append` copies the path into `out` during the call.
            unsafe { sink(out, append)(&path) };
        }
        Property::Int(integer) => {
            result.kind = KIND_INT;
            result.integer = integer;
        }
        Property::Float(number) => {
            result.kind = KIND_FLOAT;
            result.number = number;
        }
        Property::Bool(boolean) => {
            result.kind = KIND_BOOL;
            result.boolean = boolean;
        }
        Property::Bindable(node) => {
            result.kind = KIND_BINDABLE;
            if let Some(node) = node {
                // SAFETY: `node` is one of the systems of `host`.
                result.bindable = unsafe { (host.system_bindable)(host.context, node) };
            }
        }
        Property::Null => {}
    }
    result
}

/// The parent that bindings follow, as an `IBindable*`, or null.
///
/// # Safety
/// The texts of `host` are valid and `file` is one of its handles.
#[no_mangle]
pub unsafe extern "C" fn es_file_bindable_parent(host: &Host, file: *mut c_void) -> *mut c_void {
    let callbacks = Callbacks { host };
    match file_properties::bindable_parent(&callbacks, file) {
        Some(system) => {
            // SAFETY: `system` is one of the systems of `host`.
            unsafe { (host.system_bindable)(host.context, system) }
        }
        None => std::ptr::null_mut(),
    }
}
