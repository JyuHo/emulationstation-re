//! Starts the games: C++ describes the launch, and receives the command of the emulator.

use crate::gamepad::{inputs, PadInput};
use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_launch::launch::{path, Launch, Pad, Paths, Settings, State, System};
use std::collections::BTreeMap;
use std::ffi::{c_char, c_int, c_void, CString};
use std::os::unix::ffi::{OsStrExt, OsStringExt};
use std::path::Path;

#[repr(C)]
pub struct Choice {
    key: Text,
    value: Text,
}

#[repr(C)]
pub struct Controller {
    player: i32,
    index: i32,
    guid: Text,
    name: Text,
    device: Text,
    inputs: List<PadInput>,
}

#[repr(C)]
pub struct Installed {
    emulator: Text,
    arguments: Texts,
}

#[repr(C)]
pub struct LaunchData {
    emulator: Text,
    core: Text,
    system_name: Text,
    rom: Text,
    game: List<Choice>,
    system: List<Choice>,
    global: List<Choice>,
    pads: List<Controller>,
    bios: Text,
    saves: Text,
    screenshots: Text,
    cache: Text,
    configs: Text,
    decorations: Texts,
    installed: List<Installed>,
    width: i32,
    height: i32,
    is_x86_64: bool,
    is_arm64: bool,
    has_slot: bool,
    slot: i32,
    state: Text,
}

#[repr(u8)]
pub enum Part {
    /// The program, then its arguments
    Argument,
    /// The program of a command to run before it
    Before,
    /// An argument of the last one of them
    BeforeArgument,
    /// A name and its value
    Variable,
    Folder,
    /// The picture to draw over the emulator
    Overlay,
    /// Without text
    ClosedByHotkey,
    /// Why the game cannot start
    Error,
}

/// Receives a part of the command, only valid during the call.
type AddPart = unsafe extern "C" fn(out: *mut c_void, part: Part, text: Text, value: Text);

extern "C" {
    fn access(path: *const c_char, mode: c_int) -> c_int;
}

fn is_executable(path: &Path) -> bool {
    const X_OK: c_int = 1;
    let name = CString::new(path.as_os_str().as_bytes());
    // SAFETY: the text ends with a zero, and lives until the end of the call
    path.is_file() && name.is_ok_and(|name| unsafe { access(name.as_ptr(), X_OK) } == 0)
}

/// # Safety
/// The list and its texts are valid during `'a`.
unsafe fn layer<'a>(options: &List<Choice>) -> BTreeMap<&'a [u8], &'a [u8]> {
    // SAFETY: guaranteed by the caller
    let options = unsafe { options.get() }.iter();
    // SAFETY: guaranteed by the caller
    let options = options.map(|option| unsafe { (option.key.get(), option.value.get()) });
    options.collect()
}

/// # Safety
/// All the texts and lists of `data` are valid during `'a`.
unsafe fn read<'a>(data: &LaunchData) -> Launch<'a> {
    // SAFETY: guaranteed by the caller
    unsafe {
        let pads = data.pads.get().iter().map(|pad| Pad {
            player: pad.player,
            index: pad.index,
            guid: pad.guid.get(),
            name: pad.name.get(),
            device: pad.device.get(),
            inputs: inputs(&pad.inputs),
        });
        let installed = data.installed.get().iter();
        Launch {
            emulator: data.emulator.get(),
            core: data.core.get(),
            system_name: data.system_name.get(),
            rom: path(data.rom.get()),
            settings: Settings {
                layers: [layer(&data.game), layer(&data.system), layer(&data.global)],
            },
            pads: pads.collect(),
            paths: Paths {
                bios: path(data.bios.get()),
                saves: path(data.saves.get()),
                screenshots: path(data.screenshots.get()),
                cache: path(data.cache.get()),
                configs: path(data.configs.get()),
                decorations: data.decorations.get().into_iter().map(path).collect(),
            },
            state: State {
                slot: data.has_slot.then_some(data.slot),
                file: path(data.state.get()),
            },
            installed: installed
                .map(|item| (item.emulator.get(), item.arguments.get()))
                .collect(),
            screen: [data.width, data.height],
            is_x86_64: data.is_x86_64,
            is_arm64: data.is_arm64,
            system: System {
                variable: |name| std::env::var_os(name).map(OsStringExt::into_vec),
                is_executable,
            },
        }
    }
}

/// Gives the name of each emulator that Rust can start.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_launch_emulators(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let out = unsafe { sink(out, append) };
    es_launch::emulators().map(str::as_bytes).for_each(out);
}

/// Writes the configuration of the emulator, then gives its command. 0, or the number of an `ErrorCode`.
///
/// # Safety
/// The texts and lists of `data` are valid, and `add` accepts `out`. Nothing changes the environment during the call.
#[no_mangle]
pub unsafe extern "C" fn es_launch(data: &LaunchData, out: *mut c_void, add: AddPart) -> i32 {
    let give = |part, text: &[u8], value: &[u8]| {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, part, text.into(), value.into()) }
    };
    // SAFETY: guaranteed by the caller
    let command = match es_launch::start(&unsafe { read(data) }) {
        Ok(command) => command,
        Err(error) => {
            give(Part::Error, &error.message, b"");
            return error.reason as i32;
        }
    };
    for argument in &command.arguments {
        give(Part::Argument, argument, b"");
    }
    for arguments in &command.before {
        let mut part = Part::Before;
        for argument in arguments {
            give(
                std::mem::replace(&mut part, Part::BeforeArgument),
                argument,
                b"",
            );
        }
    }
    for (name, value) in &command.environment {
        give(Part::Variable, name, value);
    }
    give(Part::Folder, &command.folder, b"");
    give(Part::Overlay, &command.overlay, b"");
    if command.is_closed_by_hotkey {
        give(Part::ClosedByHotkey, b"", b"");
    }
    0
}

/// To call when the emulator has stopped.
///
/// # Safety
/// The texts and lists of `data` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_launch_finish(data: &LaunchData) {
    // SAFETY: guaranteed by the caller
    es_launch::finish(&unsafe { read(data) });
}
