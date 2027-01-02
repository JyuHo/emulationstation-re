//! Where the emulators write their saved states, and how a game starts with one.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::state_layouts::{self as layouts, Emulator, Layout as StateLayout, Start, System};
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

#[repr(C)]
pub struct EmulatorData {
    name: Text,
    cores: Texts,
}

#[repr(C)]
pub struct SystemData {
    name: Text,
    default_emulator: Text,
    default_core: Text,
    emulators: List<EmulatorData>,
}

#[repr(C)]
pub struct Layout {
    emulator: Text,
    core: Text,
    game_key: Text,
    directory: Text,
    file: Text,
    image: Text,
    autosave_file: Text,
    autosave_image: Text,
    rom_group: i32,
    slot_group: i32,
    extra_group: i32,
    first_slot: i32,
    without_extension: bool,
    autosave: bool,
    incremental: bool,
    is_retroarch: bool,
}

impl Layout {
    /// # Safety
    /// The texts are valid.
    pub(crate) unsafe fn get(&self) -> StateLayout {
        // SAFETY: guaranteed by the caller
        let text = |text: Text| unsafe { text.get() }.to_vec();
        StateLayout {
            emulator: text(self.emulator),
            core: text(self.core),
            game_key: text(self.game_key),
            directory: text(self.directory),
            file: text(self.file),
            image: text(self.image),
            autosave_file: text(self.autosave_file),
            autosave_image: text(self.autosave_image),
            rom_group: self.rom_group,
            slot_group: self.slot_group,
            extra_group: self.extra_group,
            first_slot: self.first_slot,
            without_extension: self.without_extension,
            autosave: self.autosave,
            incremental: self.incremental,
            is_retroarch: self.is_retroarch,
        }
    }
}

/// `file` is null if there is no `es_savestates.cfg`.
///
/// # Safety
/// The texts and the lists are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_layouts(
    system: &SystemData,
    file: Option<&Tree>,
    list: u32,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, layout: &Layout),
) {
    // SAFETY: guaranteed by the caller
    let system = unsafe {
        let emulators = system.emulators.get().iter().map(|emulator| Emulator {
            name: emulator.name.get(),
            cores: emulator.cores.get(),
        });
        System {
            name: system.name.get(),
            default_emulator: system.default_emulator.get(),
            default_core: system.default_core.get(),
            emulators: emulators.collect(),
        }
    };
    for layout in layouts::layouts(&system, file.map(|tree| (tree, list))) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &layout_data(&layout)) }
    }
}

fn layout_data(layout: &StateLayout) -> Layout {
    Layout {
        emulator: layout.emulator[..].into(),
        core: layout.core[..].into(),
        game_key: layout.game_key[..].into(),
        directory: layout.directory[..].into(),
        file: layout.file[..].into(),
        image: layout.image[..].into(),
        autosave_file: layout.autosave_file[..].into(),
        autosave_image: layout.autosave_image[..].into(),
        rom_group: layout.rom_group,
        slot_group: layout.slot_group,
        extra_group: layout.extra_group,
        first_slot: layout.first_slot,
        without_extension: layout.without_extension,
        autosave: layout.autosave,
        incremental: layout.incremental,
        is_retroarch: layout.is_retroarch,
    }
}

/// The built-in layouts of an emulator, except RetroArch.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_layouts_builtin(
    emulator: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, layout: &Layout),
) {
    // SAFETY: guaranteed by the caller
    for layout in layouts::built_in(unsafe { emulator.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &layout_data(&layout)) }
    }
}

#[repr(C)]
pub struct LayoutFlags {
    autosave: bool,
    incremental: bool,
}

/// Whether any of the layouts supports the feature.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_layouts_support(
    flags: *const LayoutFlags,
    count: usize,
    incremental: bool,
) -> bool {
    if count == 0 {
        return false;
    }
    // SAFETY: guaranteed by the caller
    let flags = unsafe { std::slice::from_raw_parts(flags, count) };
    if incremental {
        layouts::supports_incremental(&flags.iter().map(|f| f.incremental).collect::<Vec<_>>())
    } else {
        layouts::supports_auto_save(&flags.iter().map(|f| f.autosave).collect::<Vec<_>>())
    }
}

/// Whether save states are enabled for a system.
#[no_mangle]
pub extern "C" fn es_state_repository_enabled(has_imageviewer: bool, layout_count: usize) -> bool {
    layouts::repository_enabled(has_imageviewer, layout_count)
}

#[repr(C)]
pub struct StartData {
    file: Text,
    emulator: Text,
    core: Text,
    slot: i32,
    next_slot: i32,
    changes_emulator: bool,
    is_retroarch: bool,
    can_increment: bool,
    increments: bool,
    uses_current_slot: bool,
}

/// Gives the command with the options for the state.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_command(
    command: Text,
    start: &StartData,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (command, file, emulator, mut out) = unsafe {
        let emulator = (start.emulator.get(), start.core.get());
        (command.get(), start.file.get(), emulator, sink(out, append))
    };
    out(&layouts::command(
        command,
        &Start {
            slot: start.slot,
            next_slot: start.next_slot,
            file,
            emulator: start.changes_emulator.then_some(emulator),
            is_retroarch: start.is_retroarch,
            can_increment: start.can_increment,
            increments: start.increments,
            uses_current_slot: start.uses_current_slot,
        },
    ));
}
