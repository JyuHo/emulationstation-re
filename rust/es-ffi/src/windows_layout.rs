//! The moves of the Windows portable layout.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::windows_layout::{self, Counts, DefaultsHost};
use std::ffi::c_void;

#[repr(C)]
pub struct MoveCounts {
    moved: u64,
    kept: u64,
    failed: u64,
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_windows_layout_merge(source: Text, destination: Text) -> MoveCounts {
    // SAFETY: guaranteed by the caller
    let source = unsafe { source.get() };
    // SAFETY: guaranteed by the caller
    let destination = unsafe { destination.get() };
    let counts = windows_layout::merge(source, destination);
    MoveCounts {
        moved: counts.moved,
        kept: counts.kept,
        failed: counts.failed,
    }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_windows_layout_is_portable(
    home: Text,
    data: Text,
    media: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (home, data, media) = unsafe { (home.get(), data.get(), media.get()) };
    windows_layout::is_portable_layout(home, data, media)
}

type MoveAdd = unsafe extern "C" fn(out: *mut c_void, shown: Text, source: Text, destination: Text);

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_layout_fixed_moves(
    home: Text,
    library: Text,
    media: Text,
    cores: Text,
    out: *mut c_void,
    add: MoveAdd,
) {
    // SAFETY: guaranteed by the caller
    let (home, library, media, cores) =
        unsafe { (home.get(), library.get(), media.get(), cores.get()) };
    for item in windows_layout::fixed_moves(home, library, media, cores) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe {
            add(
                out,
                item.shown.as_slice().into(),
                item.source.as_slice().into(),
                item.destination.as_slice().into(),
            )
        }
    }
}

type EmulatorMoveAdd = unsafe extern "C" fn(out: *mut c_void, shown: Text, destination: Text);

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_layout_emulator_move(
    name: Text,
    standalone: Text,
    out: *mut c_void,
    add: EmulatorMoveAdd,
) {
    // SAFETY: guaranteed by the caller
    let (name, standalone) = unsafe { (name.get(), standalone.get()) };
    if let Some(item) = windows_layout::emulator_move(name, standalone) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe {
            add(
                out,
                item.shown.as_slice().into(),
                item.destination.as_slice().into(),
            )
        }
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_layout_move_log(
    home: Text,
    shown: Text,
    destination: Text,
    moved: u64,
    kept: u64,
    failed: u64,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (home, shown, destination) = unsafe { (home.get(), shown.get(), destination.get()) };
    let counts = Counts {
        moved,
        kept,
        failed,
    };
    match windows_layout::move_log(home, shown, destination, counts) {
        Some(line) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&line) };
            true
        }
        None => false,
    }
}

/// `EsWindowsLayoutDefaultsHost` of `es_rust_windows_layout.h`.
#[repr(C)]
pub struct DefaultsHostCallbacks {
    context: *mut c_void,
    get: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    resolve: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    set: unsafe extern "C" fn(*mut c_void, Text, Text),
    save: unsafe extern "C" fn(*mut c_void),
}

struct Defaults<'a>(&'a DefaultsHostCallbacks);

impl DefaultsHost for Defaults<'_> {
    fn get(&self, setting: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before returning
        unsafe {
            (self.0.get)(
                self.0.context,
                setting.into(),
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }

    fn resolve(&self, written: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before returning
        unsafe {
            (self.0.resolve)(
                self.0.context,
                written.into(),
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }

    fn set(&mut self, setting: &[u8], value: &[u8]) {
        // SAFETY: the callback copies the texts during the call
        unsafe { (self.0.set)(self.0.context, setting.into(), value.into()) }
    }

    fn save(&mut self) {
        // SAFETY: guaranteed by the caller
        unsafe { (self.0.save)(self.0.context) }
    }
}

type LogAdd = unsafe extern "C" fn(out: *mut c_void, line: Text);

/// # Safety
/// The callbacks of `host` accept its context, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_layout_forget_defaults(
    host: &DefaultsHostCallbacks,
    home: Text,
    out: *mut c_void,
    add: LogAdd,
) {
    // SAFETY: guaranteed by the caller
    let home = unsafe { home.get() };
    let mut callbacks = Defaults(host);
    for line in windows_layout::forget_chosen_defaults(&mut callbacks, home) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, line.as_slice().into()) }
    }
}
