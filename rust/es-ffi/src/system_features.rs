//! The features that `es_features*.cfg` gives to emulators, cores and systems.

use crate::text::{Text, Texts};
use es_utils::system_features::{self, CoreSet, EmulatorSet, RuntimeEmulator, SystemSet};
use std::ffi::c_void;

#[repr(C)]
pub struct Contribution {
    emulator: Text,
    core: Text,
    system: Text,
    flags: u32,
    custom: *const c_void,
}

#[repr(C)]
pub struct RuntimeCore {
    emulator: usize,
    name: Text,
}

#[repr(C)]
pub struct Host {
    context: *mut c_void,
    set_emulator: unsafe extern "C" fn(
        context: *mut c_void,
        emulator: usize,
        flags: u32,
        customs: *const *const c_void,
        custom_count: usize,
    ),
    set_core: unsafe extern "C" fn(
        context: *mut c_void,
        emulator: usize,
        core: usize,
        flags: u32,
        netplay: bool,
        customs: *const *const c_void,
        custom_count: usize,
    ),
}

/// # Safety
/// The texts are valid.
unsafe fn add_system(systems: &mut Vec<SystemSet<'_>>, system: &Text, flags: u32, custom: usize) {
    // SAFETY: guaranteed by the caller
    if !unsafe { system.get() }.is_empty() {
        // SAFETY: guaranteed by the caller
        systems.push(SystemSet {
            // SAFETY: guaranteed by the caller
            name: unsafe { system.get() },
            flags,
            custom,
        });
    }
}

/// # Safety
/// The texts and the list are valid.
unsafe fn custom_sets<'a>(
    contributions: *const Contribution,
    count: usize,
) -> Vec<EmulatorSet<'a>> {
    if count == 0 {
        return Vec::new();
    }
    // SAFETY: guaranteed by the caller
    let contributions = unsafe { std::slice::from_raw_parts(contributions, count) };
    let mut emulators: Vec<EmulatorSet<'a>> = Vec::new();
    for contribution in contributions {
        // SAFETY: guaranteed by the caller
        let (emulator_name, core_name, system_name) = unsafe {
            (
                contribution.emulator.get(),
                contribution.core.get(),
                contribution.system.get(),
            )
        };
        let custom = contribution.custom as usize;
        let place = match emulators.iter().position(|item| item.name == emulator_name) {
            Some(place) => place,
            None => {
                emulators.push(EmulatorSet {
                    name: emulator_name,
                    flags: 0,
                    custom: 0,
                    systems: Vec::new(),
                    cores: Vec::new(),
                });
                emulators.len() - 1
            }
        };
        let emulator = &mut emulators[place];
        if core_name.is_empty() {
            if system_name.is_empty() {
                emulator.flags = contribution.flags;
                emulator.custom = custom;
            } else {
                // SAFETY: guaranteed by the caller
                unsafe {
                    add_system(
                        &mut emulator.systems,
                        &contribution.system,
                        contribution.flags,
                        custom,
                    )
                };
            }
            continue;
        }
        let core_place = match emulator
            .cores
            .iter()
            .position(|item| item.name == core_name)
        {
            Some(place) => place,
            None => {
                emulator.cores.push(CoreSet {
                    name: core_name,
                    flags: 0,
                    custom: 0,
                    systems: Vec::new(),
                });
                emulator.cores.len() - 1
            }
        };
        let core = &mut emulator.cores[core_place];
        if system_name.is_empty() {
            core.flags = contribution.flags;
            core.custom = custom;
        } else {
            // SAFETY: guaranteed by the caller
            unsafe {
                add_system(
                    &mut core.systems,
                    &contribution.system,
                    contribution.flags,
                    custom,
                )
            };
        }
    }
    emulators
}

/// Gives the features and options of each runtime emulator and core to the host.
///
/// # Safety
/// The texts, lists and contributions are valid during the call, and the callbacks accept the context.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_system_features_apply(
    system_name: Text,
    emulator_names: Texts,
    cores: *const RuntimeCore,
    core_count: usize,
    contributions: *const Contribution,
    contribution_count: usize,
    host: &Host,
) {
    // SAFETY: guaranteed by the caller
    let (system_name, names, custom) = unsafe {
        (
            system_name.get(),
            emulator_names.get(),
            custom_sets(contributions, contribution_count),
        )
    };
    let cores = if core_count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(cores, core_count) }
    };
    let runtime: Vec<RuntimeEmulator> = names
        .iter()
        .enumerate()
        .map(|(emulator, name)| RuntimeEmulator {
            name,
            cores: cores
                .iter()
                .filter(|core| core.emulator == emulator)
                // SAFETY: guaranteed by the caller
                .map(|core| unsafe { core.name.get() })
                .collect(),
        })
        .collect();
    let applied = system_features::apply(system_name, &runtime, &custom);
    for (emulator_index, emulator) in applied.iter().enumerate() {
        let customs: Vec<*const c_void> = emulator
            .customs
            .iter()
            .map(|token| *token as *const c_void)
            .collect();
        // SAFETY: guaranteed by the caller
        unsafe {
            (host.set_emulator)(
                host.context,
                emulator_index,
                emulator.flags,
                customs.as_ptr(),
                customs.len(),
            )
        };
        for (core_index, core) in emulator.cores.iter().enumerate() {
            let customs: Vec<*const c_void> = core
                .customs
                .iter()
                .map(|token| *token as *const c_void)
                .collect();
            // SAFETY: guaranteed by the caller
            unsafe {
                (host.set_core)(
                    host.context,
                    emulator_index,
                    core_index,
                    core.flags,
                    core.netplay,
                    customs.as_ptr(),
                    customs.len(),
                )
            };
        }
    }
}
