//! The folders of the resources and the files of ES.

use crate::bytes;
use crate::text::{append_to_vec, Append, Text};
use es_utils::resource_manager::{Host, Level, ResourceManager};
use std::ffi::c_void;

/// `EsResourceHost` of `es_rust_resource_manager.h`.
#[repr(C)]
pub struct ResourceHost {
    context: *mut c_void,
    theme_set: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    user_themes_path: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    themes_path: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    data_path: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    emulation_station_path: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    exe_path: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    system_data_paths: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    cwd_path: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    is_directory: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    canonical_path: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    read_file:
        unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append, *mut c_void, Append) -> bool,
    log: unsafe extern "C" fn(*mut c_void, Level, Text),
}

struct Callbacks<'a> {
    functions: &'a ResourceHost,
}

/// What C++ writes with an `Append`.
fn written(write: impl FnOnce(*mut c_void)) -> Vec<u8> {
    let mut out: Vec<u8> = Vec::new();
    write(std::ptr::from_mut(&mut out).cast());
    out
}

/// # Safety
/// `out` is a `Vec<Vec<u8>>`, and `data` points to `length` bytes.
unsafe extern "C" fn add_path(out: *mut c_void, data: *const u8, length: usize) {
    // SAFETY: guaranteed by the caller
    let paths = unsafe { &mut *out.cast::<Vec<Vec<u8>>>() };
    // SAFETY: guaranteed by the caller
    paths.push(unsafe { bytes(data, length) }.to_vec());
}

// SAFETY of the calls: the functions accept any text, and only use it before they return
impl Host for Callbacks<'_> {
    fn theme_set(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.theme_set)(functions.context, out, append_to_vec) })
    }

    fn user_themes_path(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe {
            (functions.user_themes_path)(functions.context, out, append_to_vec)
        })
    }

    fn themes_path(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.themes_path)(functions.context, out, append_to_vec) })
    }

    fn data_path(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.data_path)(functions.context, out, append_to_vec) })
    }

    fn emulation_station_path(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe {
            (functions.emulation_station_path)(functions.context, out, append_to_vec)
        })
    }

    fn exe_path(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.exe_path)(functions.context, out, append_to_vec) })
    }

    fn system_data_paths(&self) -> Vec<Vec<u8>> {
        let functions = self.functions;
        let mut paths = Vec::new();
        // SAFETY: see above; `add_path` stores the texts in `paths`
        unsafe {
            (functions.system_data_paths)(
                functions.context,
                std::ptr::from_mut(&mut paths).cast(),
                add_path,
            );
        }
        paths
    }

    fn cwd_path(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.cwd_path)(functions.context, out, append_to_vec) })
    }

    fn is_directory(&self, path: &[u8]) -> bool {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.is_directory)(functions.context, path.into()) }
    }

    fn exists(&self, path: &[u8]) -> bool {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.exists)(functions.context, path.into()) }
    }

    fn canonical_path(&self, path: &[u8]) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe {
            (functions.canonical_path)(functions.context, path.into(), out, append_to_vec)
        })
    }

    fn read_file(&self, path: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
        let functions = self.functions;
        let mut data = Vec::new();
        let mut error = Vec::new();
        // SAFETY: see above; `data` and `error` are `Vec<u8>`
        let is_ok = unsafe {
            (functions.read_file)(
                functions.context,
                path.into(),
                std::ptr::from_mut(&mut data).cast(),
                append_to_vec,
                std::ptr::from_mut(&mut error).cast(),
                append_to_vec,
            )
        };
        if is_ok {
            Ok(data)
        } else {
            Err(error)
        }
    }

    fn log(&self, level: Level, text: &[u8]) {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.log)(functions.context, level, text.into()) }
    }
}

#[no_mangle]
pub extern "C" fn es_resource_manager_new() -> *mut ResourceManager {
    Box::into_raw(Box::new(ResourceManager::new()))
}

/// # Safety
/// `manager` comes from `es_resource_manager_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_resource_manager_free(manager: *mut ResourceManager) {
    if !manager.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(manager) });
    }
}

/// Gives the folders where the resources are looked for, in order.
///
/// # Safety
/// `manager` and `host` are valid, the functions of `host` accept its context, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_resource_manager_paths(
    manager: &ResourceManager,
    host: &ResourceHost,
    out: *mut c_void,
    add: Append,
) {
    let callbacks = Callbacks { functions: host };
    for folder in manager.resource_paths(&callbacks) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, folder.as_ptr(), folder.len()) }
    }
}

/// Gives the file of a `:/` path, or the path unchanged when it is not a resource or is not found.
///
/// # Safety
/// `manager`, `host` and `path` are valid, the functions of `host` accept its context, and `append`
/// accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_resource_manager_path(
    manager: &ResourceManager,
    host: &ResourceHost,
    path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let callbacks = Callbacks { functions: host };
    let resolved = manager.resource_path(path, &callbacks);
    if !resolved.is_empty() {
        // SAFETY: guaranteed by the caller; `append` copies the text
        unsafe { append(out, resolved.as_ptr(), resolved.len()) }
    }
}

/// Whether a file or a resource exists.
///
/// # Safety
/// `manager`, `host` and `path` are valid, and the functions of `host` accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_resource_manager_file_exists(
    manager: &ResourceManager,
    host: &ResourceHost,
    path: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let callbacks = Callbacks { functions: host };
    manager.file_exists(path, &callbacks)
}

/// Gives the content of a file or of a resource. False when it is not there or cannot be opened.
///
/// # Safety
/// `manager`, `host` and `path` are valid, the functions of `host` accept its context, and `append`
/// accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_resource_manager_file_data(
    manager: &ResourceManager,
    host: &ResourceHost,
    path: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let callbacks = Callbacks { functions: host };
    let Some(data) = manager.file_data(path, &callbacks) else {
        return false;
    };
    if !data.is_empty() {
        // SAFETY: guaranteed by the caller; `append` copies the data
        unsafe { append(out, data.as_ptr(), data.len()) }
    }
    true
}
