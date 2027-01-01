//! The feature checks of a system: its options, NetPlay and achievements.

use crate::text::{append_to_vec, Append, Text};
use es_utils::system_feature_checks;
use std::ffi::c_void;

type FeatureAdd = unsafe extern "C" fn(out: *mut c_void, feature: *const c_void);
type TextOut = unsafe extern "C" fn(
    context: *mut c_void,
    handle: *mut c_void,
    out: *mut c_void,
    append: Append,
);
type EmulatorTextOut = unsafe extern "C" fn(
    context: *mut c_void,
    system: *mut c_void,
    emulator: usize,
    out: *mut c_void,
    append: Append,
);
type CoreTextOut = unsafe extern "C" fn(
    context: *mut c_void,
    system: *mut c_void,
    emulator: usize,
    core: usize,
    out: *mut c_void,
    append: Append,
);
type EmulatorCustoms =
    unsafe extern "C" fn(*mut c_void, *mut c_void, usize, *mut c_void, FeatureAdd);
type CoreCustoms =
    unsafe extern "C" fn(*mut c_void, *mut c_void, usize, usize, *mut c_void, FeatureAdd);

/// `EsSystemFeatureChecksHost` of `es_rust_system_feature_checks.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    is_collection: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    has_platform_ignore: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_game_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_group_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    features_loaded: unsafe extern "C" fn(*mut c_void) -> bool,
    name: TextOut,
    group: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append) -> bool,
    resolved_emulator: TextOut,
    resolved_core: TextOut,
    launch_command: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append) -> bool,
    emulator_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> usize,
    emulator_name: EmulatorTextOut,
    emulator_features: unsafe extern "C" fn(*mut c_void, *mut c_void, usize) -> u32,
    emulator_custom_count: unsafe extern "C" fn(*mut c_void, *mut c_void, usize) -> usize,
    emulator_customs: EmulatorCustoms,
    feature_order: unsafe extern "C" fn(*mut c_void, *const c_void) -> i32,
    core_count: unsafe extern "C" fn(*mut c_void, *mut c_void, usize) -> usize,
    core_name: CoreTextOut,
    core_features: unsafe extern "C" fn(*mut c_void, *mut c_void, usize, usize) -> u32,
    core_netplay: unsafe extern "C" fn(*mut c_void, *mut c_void, usize, usize) -> bool,
    core_custom_count: unsafe extern "C" fn(*mut c_void, *mut c_void, usize, usize) -> usize,
    core_customs: CoreCustoms,
    system_count: unsafe extern "C" fn(*mut c_void) -> usize,
    system_at: unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void,
    set_cheevos_cache: unsafe extern "C" fn(*mut c_void, i32),
    child_cheevos_supported: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
}

fn collect_text(callback: TextOut, context: *mut c_void, handle: *mut c_void) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

fn collect_flag_text(
    callback: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append) -> bool,
    context: *mut c_void,
    handle: *mut c_void,
) -> Option<Vec<u8>> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    let present = unsafe { callback(context, handle, (&raw mut out).cast(), append_to_vec) };
    present.then_some(out)
}

unsafe extern "C" fn push_feature(out: *mut c_void, feature: *const c_void) {
    // SAFETY: `out` is the Vec<usize> of collect_features during the call.
    unsafe {
        (*out.cast::<Vec<usize>>()).push(feature as usize);
    }
}

struct Callbacks<'a> {
    host: &'a Host,
}

impl system_feature_checks::Host for Callbacks<'_> {
    type Node = usize;
    type Feature = usize;

    fn is_collection(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_collection)(self.host.context, system as *mut c_void) }
    }

    fn has_platform_ignore(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_platform_ignore)(self.host.context, system as *mut c_void) }
    }

    fn is_game_system(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_game_system)(self.host.context, system as *mut c_void) }
    }

    fn is_group_system(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_group_system)(self.host.context, system as *mut c_void) }
    }

    fn name(&self, system: usize) -> Vec<u8> {
        collect_text(self.host.name, self.host.context, system as *mut c_void)
    }

    fn group(&self, system: usize) -> Option<Vec<u8>> {
        collect_flag_text(self.host.group, self.host.context, system as *mut c_void)
    }

    fn resolved_emulator(&self, system: usize) -> Vec<u8> {
        collect_text(
            self.host.resolved_emulator,
            self.host.context,
            system as *mut c_void,
        )
    }

    fn resolved_core(&self, system: usize) -> Vec<u8> {
        collect_text(
            self.host.resolved_core,
            self.host.context,
            system as *mut c_void,
        )
    }

    fn launch_command(&self, system: usize) -> Option<Vec<u8>> {
        collect_flag_text(
            self.host.launch_command,
            self.host.context,
            system as *mut c_void,
        )
    }

    fn features_loaded(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.features_loaded)(self.host.context) }
    }

    fn emulator_count(&self, system: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.emulator_count)(self.host.context, system as *mut c_void) }
    }

    fn emulator_name(&self, system: usize, emulator: usize) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        unsafe {
            (self.host.emulator_name)(
                self.host.context,
                system as *mut c_void,
                emulator,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn emulator_features(&self, system: usize, emulator: usize) -> u32 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.emulator_features)(self.host.context, system as *mut c_void, emulator) }
    }

    fn emulator_custom_count(&self, system: usize, emulator: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe {
            (self.host.emulator_custom_count)(self.host.context, system as *mut c_void, emulator)
        }
    }

    fn emulator_customs(&self, system: usize, emulator: usize) -> Vec<usize> {
        let mut features = Vec::new();
        // SAFETY: the callback pushes feature tokens into `features` during the call and does not keep it.
        unsafe {
            (self.host.emulator_customs)(
                self.host.context,
                system as *mut c_void,
                emulator,
                (&raw mut features).cast(),
                push_feature,
            );
        }
        features
    }

    fn feature_order(&self, feature: usize) -> i32 {
        // SAFETY: the feature token comes from the host of this call
        unsafe { (self.host.feature_order)(self.host.context, feature as *const c_void) }
    }

    fn core_count(&self, system: usize, emulator: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.core_count)(self.host.context, system as *mut c_void, emulator) }
    }

    fn core_name(&self, system: usize, emulator: usize, core: usize) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        unsafe {
            (self.host.core_name)(
                self.host.context,
                system as *mut c_void,
                emulator,
                core,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn core_features(&self, system: usize, emulator: usize, core: usize) -> u32 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe {
            (self.host.core_features)(self.host.context, system as *mut c_void, emulator, core)
        }
    }

    fn core_netplay(&self, system: usize, emulator: usize, core: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe {
            (self.host.core_netplay)(self.host.context, system as *mut c_void, emulator, core)
        }
    }

    fn core_custom_count(&self, system: usize, emulator: usize, core: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe {
            (self.host.core_custom_count)(self.host.context, system as *mut c_void, emulator, core)
        }
    }

    fn core_customs(&self, system: usize, emulator: usize, core: usize) -> Vec<usize> {
        let mut features = Vec::new();
        // SAFETY: the callback pushes feature tokens into `features` during the call and does not keep it.
        unsafe {
            (self.host.core_customs)(
                self.host.context,
                system as *mut c_void,
                emulator,
                core,
                (&raw mut features).cast(),
                push_feature,
            );
        }
        features
    }

    fn system_count(&self) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.system_count)(self.host.context) }
    }

    fn system_at(&self, place: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.system_at)(self.host.context, place) as usize }
    }

    fn set_cheevos_cache(&self, value: i32) {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.set_cheevos_cache)(self.host.context, value) }
    }

    fn child_cheevos_supported(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.child_cheevos_supported)(self.host.context, system as *mut c_void) }
    }
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_has_features(host: &Host, system: *mut c_void) -> bool {
    if system.is_null() {
        return false;
    }
    let callbacks = Callbacks { host };
    system_feature_checks::has_features(&callbacks, system as usize)
}

/// # Safety
/// The host is valid, the texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_custom_features(
    host: &Host,
    system: *mut c_void,
    emulator: Text,
    core: Text,
    out: *mut c_void,
    add: FeatureAdd,
) {
    if system.is_null() {
        return;
    }
    let callbacks = Callbacks { host };
    // SAFETY: guaranteed by the caller
    let (emulator, core) = unsafe { (emulator.get(), core.get()) };
    let found =
        system_feature_checks::get_custom_features(&callbacks, system as usize, emulator, core);
    for feature in found {
        // SAFETY: guaranteed by the caller; `add` copies what it needs during the call
        unsafe { add(out, feature as *const c_void) };
    }
}

/// # Safety
/// The host is valid and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_feature_supported(
    host: &Host,
    system: *mut c_void,
    emulator: Text,
    core: Text,
    feature: u32,
) -> bool {
    if system.is_null() {
        return false;
    }
    let callbacks = Callbacks { host };
    // SAFETY: guaranteed by the caller
    let (emulator, core) = unsafe { (emulator.get(), core.get()) };
    system_feature_checks::is_feature_supported(
        &callbacks,
        system as usize,
        emulator,
        core,
        feature,
    )
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_netplay_supported(host: &Host, system: *mut c_void) -> bool {
    if system.is_null() {
        return false;
    }
    let callbacks = Callbacks { host };
    system_feature_checks::is_netplay_supported(&callbacks, system as usize)
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_cheevos_supported(
    host: &Host,
    system: *mut c_void,
    cached: i32,
) -> bool {
    if system.is_null() {
        return false;
    }
    let callbacks = Callbacks { host };
    system_feature_checks::is_cheevos_supported(&callbacks, system as usize, cached)
}
