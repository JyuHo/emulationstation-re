//! The decisions of the save states.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::save_state::{self, Host};
use std::ffi::c_void;

/// `EsSaveStateHost` of `es_rust_save_state.h`.
#[repr(C)]
pub struct HostData {
    context: *mut c_void,
    has_config: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    config_incremental: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    config_is_active: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void) -> bool,
    config_emulator: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    config_core: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    slot: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i32,
    ra_commands: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    file_name: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    screenshot: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    new_slot_file: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    new_slot_checksum: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    auto_file_backup: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    auto_image_backup: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    set_new_slot_file: unsafe extern "C" fn(*mut c_void, *mut c_void, Text),
    set_new_slot_checksum: unsafe extern "C" fn(*mut c_void, *mut c_void, Text),
    set_auto_file_backup: unsafe extern "C" fn(*mut c_void, *mut c_void, Text),
    set_auto_image_backup: unsafe extern "C" fn(*mut c_void, *mut c_void, Text),
    repository_supports_incremental: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    next_free_slot: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void) -> i32,
    increments: unsafe extern "C" fn(*mut c_void) -> bool,
    uses_current_slot: unsafe extern "C" fn(*mut c_void) -> bool,
    renumber_slots: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void),
    state_filename:
        unsafe extern "C" fn(*mut c_void, *mut c_void, i32, bool, bool, *mut c_void, Append),
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    remove_file: unsafe extern "C" fn(*mut c_void, Text),
    rename_file: unsafe extern "C" fn(*mut c_void, Text, Text),
    copy_file: unsafe extern "C" fn(*mut c_void, Text, Text) -> bool,
    md5: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
}

fn collect(
    callback: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    context: *mut c_void,
    state: *mut c_void,
) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before returning and keeps no pointer to it.
    unsafe { callback(context, state, (&raw mut out).cast(), append_to_vec) };
    out
}

struct Callbacks<'a> {
    host: &'a HostData,
}

// SAFETY of the calls: every callback only uses its handles during the call and copies a text into
// the output before returning; a text passed to it is valid during the call.
impl Host for Callbacks<'_> {
    type Node = *mut c_void;

    fn has_config(&self, state: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.has_config)(self.host.context, state) }
    }

    fn config_incremental(&self, state: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.config_incremental)(self.host.context, state) }
    }

    fn config_is_active(&self, state: *mut c_void, game: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.config_is_active)(self.host.context, state, game) }
    }

    fn config_emulator(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.config_emulator, self.host.context, state)
    }

    fn config_core(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.config_core, self.host.context, state)
    }

    fn slot(&self, state: *mut c_void) -> i32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.slot)(self.host.context, state) }
    }

    fn ra_commands(&self, state: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.ra_commands)(self.host.context, state) }
    }

    fn file_name(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.file_name, self.host.context, state)
    }

    fn screenshot(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.screenshot, self.host.context, state)
    }

    fn new_slot_file(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.new_slot_file, self.host.context, state)
    }

    fn new_slot_checksum(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.new_slot_checksum, self.host.context, state)
    }

    fn auto_file_backup(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.auto_file_backup, self.host.context, state)
    }

    fn auto_image_backup(&self, state: *mut c_void) -> Vec<u8> {
        collect(self.host.auto_image_backup, self.host.context, state)
    }

    fn set_new_slot_file(&self, state: *mut c_void, path: &[u8]) {
        // SAFETY: guaranteed by the host; `path` is valid during the call
        unsafe {
            (self.host.set_new_slot_file)(self.host.context, state, path.into());
        }
    }

    fn set_new_slot_checksum(&self, state: *mut c_void, checksum: &[u8]) {
        // SAFETY: guaranteed by the host; `checksum` is valid during the call
        unsafe {
            (self.host.set_new_slot_checksum)(self.host.context, state, checksum.into());
        }
    }

    fn set_auto_file_backup(&self, state: *mut c_void, path: &[u8]) {
        // SAFETY: guaranteed by the host; `path` is valid during the call
        unsafe {
            (self.host.set_auto_file_backup)(self.host.context, state, path.into());
        }
    }

    fn set_auto_image_backup(&self, state: *mut c_void, path: &[u8]) {
        // SAFETY: guaranteed by the host; `path` is valid during the call
        unsafe {
            (self.host.set_auto_image_backup)(self.host.context, state, path.into());
        }
    }

    fn repository_supports_incremental(&self, game: *mut c_void) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.repository_supports_incremental)(self.host.context, game) }
    }

    fn next_free_slot(&self, state: *mut c_void, game: *mut c_void) -> i32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.next_free_slot)(self.host.context, state, game) }
    }

    fn increments(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.increments)(self.host.context) }
    }

    fn uses_current_slot(&self) -> bool {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.uses_current_slot)(self.host.context) }
    }

    fn renumber_slots(&self, game: *mut c_void, state: *mut c_void) {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.renumber_slots)(self.host.context, game, state) }
    }

    fn state_filename(
        &self,
        state: *mut c_void,
        slot: i32,
        full_path: bool,
        image: bool,
    ) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before returning and keeps no pointer to it.
        unsafe {
            (self.host.state_filename)(
                self.host.context,
                state,
                slot,
                full_path,
                image,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: guaranteed by the host; `path` is valid during the call
        unsafe { (self.host.exists)(self.host.context, path.into()) }
    }

    fn remove_file(&self, path: &[u8]) {
        // SAFETY: guaranteed by the host; `path` is valid during the call
        unsafe { (self.host.remove_file)(self.host.context, path.into()) }
    }

    fn rename_file(&self, from: &[u8], to: &[u8]) {
        // SAFETY: guaranteed by the host; the texts are valid during the call
        unsafe {
            (self.host.rename_file)(self.host.context, from.into(), to.into());
        }
    }

    fn copy_file(&self, from: &[u8], to: &[u8]) -> bool {
        // SAFETY: guaranteed by the host; the texts are valid during the call
        unsafe { (self.host.copy_file)(self.host.context, from.into(), to.into()) }
    }

    fn md5(&self, path: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before returning and keeps no pointer to it.
        unsafe {
            (self.host.md5)(
                self.host.context,
                path.into(),
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }
}

/// setupSaveState.
///
/// # Safety
/// The host is valid, its callbacks accept the handles of the header, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_save_state_setup(
    host: &HostData,
    state: *mut c_void,
    game: *mut c_void,
    command: Text,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    let game = Some(game).filter(|game| !game.is_null());
    // SAFETY: guaranteed by the caller
    let command = unsafe { command.get() };
    let result = save_state::setup(&callbacks, state, game, command);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&result) }
}

/// onGameEnded.
///
/// # Safety
/// The host is valid and its callbacks accept the handles of the header.
#[no_mangle]
pub unsafe extern "C" fn es_save_state_ended(
    host: &HostData,
    state: *mut c_void,
    game: *mut c_void,
) {
    let callbacks = Callbacks { host };
    save_state::ended(&callbacks, state, game);
}

/// copyToSlot.
///
/// # Safety
/// The host is valid and its callbacks accept the handles of the header.
#[no_mangle]
pub unsafe extern "C" fn es_save_state_copy_to_slot(
    host: &HostData,
    state: *mut c_void,
    slot: i32,
    move_it: bool,
) -> bool {
    let callbacks = Callbacks { host };
    save_state::copy_to_slot(&callbacks, state, slot, move_it)
}
