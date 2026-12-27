//! Which emulator and which core start a game, and what they can do.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::emulator_choice::{self as choice, Core, Emulator};
use std::ffi::c_void;

/// `EsCoreChoice` of `es_rust.h`.
#[repr(C)]
pub struct CoreData {
    name: Text,
    command: Text,
    features: u32,
    has_netplay: bool,
    is_default: bool,
}

/// `EsEmulatorChoice` of `es_rust.h`.
#[repr(C)]
pub struct EmulatorData {
    name: Text,
    command: Text,
    features: u32,
    cores: List<CoreData>,
}

pub type Emulators = List<EmulatorData>;

/// # Safety
/// The list, its cores and their texts are valid during `'a`.
unsafe fn read<'a>(emulators: &Emulators) -> Vec<Emulator<'a>> {
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { emulators.get() }.iter();
    let read_core = |core: &CoreData| Core {
        // SAFETY: guaranteed by the caller
        name: unsafe { core.name.get() },
        // SAFETY: guaranteed by the caller
        command: unsafe { core.command.get() },
        features: core.features,
        has_netplay: core.has_netplay,
        is_default: core.is_default,
    };
    let read_emulator = |emulator: &EmulatorData| Emulator {
        // SAFETY: guaranteed by the caller
        name: unsafe { emulator.name.get() },
        // SAFETY: guaranteed by the caller
        command: unsafe { emulator.command.get() },
        features: emulator.features,
        // SAFETY: guaranteed by the caller
        cores: unsafe { emulator.cores.get() }
            .iter()
            .map(read_core)
            .collect(),
    };
    emulators.map(read_emulator).collect()
}

/// # Safety
/// The list and the text are valid. The result is `chosen` or empty.
#[no_mangle]
pub unsafe extern "C" fn es_game_emulator(emulators: Emulators, chosen: Text) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { choice::game_emulator(&read(&emulators), chosen.get()) }.into()
}

/// # Safety
/// The list and the texts are valid. The result is `chosen` or empty.
#[no_mangle]
pub unsafe extern "C" fn es_game_core(emulators: Emulators, emulator: Text, chosen: Text) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { choice::game_core(&read(&emulators), emulator.get(), chosen.get()) }.into()
}

/// # Safety
/// The list and the text are valid. The result is `chosen` or a name of the list.
#[no_mangle]
pub unsafe extern "C" fn es_system_emulator(
    emulators: Emulators,
    chosen: Text,
    with_default: bool,
) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { choice::system_emulator(&read(&emulators), chosen.get(), with_default) }.into()
}

/// # Safety
/// The list and the texts are valid. The result is `chosen` or a name of the list.
#[no_mangle]
pub unsafe extern "C" fn es_system_core(
    emulators: Emulators,
    chosen_emulator: Text,
    chosen: Text,
    with_default: bool,
) -> Text {
    // SAFETY: guaranteed by the caller
    let (emulator, chosen) = unsafe { (chosen_emulator.get(), chosen.get()) };
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { read(&emulators) };
    choice::system_core(&emulators, emulator, chosen, with_default).into()
}

/// # Safety
/// The list is valid. The result is a name of the list.
#[no_mangle]
pub unsafe extern "C" fn es_default_emulator(emulators: Emulators) -> Text {
    // SAFETY: guaranteed by the caller
    choice::default_emulator(&unsafe { read(&emulators) }).into()
}

/// # Safety
/// The list and the text are valid. The result is a name of the list.
#[no_mangle]
pub unsafe extern "C" fn es_default_core(emulators: Emulators, emulator: Text) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { choice::default_core(&read(&emulators), emulator.get()) }.into()
}

/// # Safety
/// The list and the texts are valid. The result is a command of the list.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_command(
    emulators: Emulators,
    emulator: Text,
    core: Text,
) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { choice::command(&read(&emulators), emulator.get(), core.get()) }.into()
}

/// 1 or 0, or -1 if the system does not have this emulator.
///
/// # Safety
/// The list and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_supports(
    emulators: Emulators,
    emulator: Text,
    core: Text,
    features: u32,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (emulator, core) = unsafe { (emulator.get(), core.get()) };
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { read(&emulators) };
    choice::supports(&emulators, emulator, core, features).map_or(-1, i32::from)
}

/// # Safety
/// The list and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_has_netplay(
    emulators: Emulators,
    emulator: Text,
    core: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { choice::has_netplay(&read(&emulators), emulator.get(), core.get()) }
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_any_core_has_netplay(emulators: Emulators) -> bool {
    // SAFETY: guaranteed by the caller
    choice::any_core(&unsafe { read(&emulators) }, |core| core.has_netplay)
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_any_core_supports(emulators: Emulators, features: u32) -> bool {
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { read(&emulators) };
    choice::any_core(&emulators, |core| core.features & features == features)
}

/// # Safety
/// The list is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_emulators_with(
    emulators: Emulators,
    features: u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { read(&emulators) };
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, append) };
    add(&choice::names_with(&emulators, features));
}
