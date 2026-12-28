//! Starts the games: C++ describes the launch, and receives the command of the emulator.

use crate::gamepad::{inputs, PadInput};
use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_launch::launch::{
    bytes, path, Challenge, Launch, Mode, Netplay, Pad, Paths, Settings, State, System,
};
use es_launch::{flycast, retroarch};
#[cfg(windows)]
use es_utils::os::is_executable;
#[cfg(unix)]
use es_utils::os::OsStrExt;
use es_utils::os::OsStringExt;
use std::collections::BTreeMap;
use std::ffi::c_void;
#[cfg(unix)]
use std::ffi::{c_char, c_int, CString};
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
    has_udev: bool,
    udev: List<PadInput>,
    mapping: Text,
}

#[repr(C)]
pub struct Installed {
    emulator: Text,
    arguments: Texts,
}

#[repr(C)]
pub struct NetplayData {
    mode: i32,
    port: i32,
    host: Text,
    password: Text,
    session: Text,
    nickname: Text,
    ping: u16,
}

#[repr(C)]
pub struct ChallengeData {
    is_locked: bool,
    command_port: i32,
    options: List<Choice>,
    folder: Text,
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
    is_automatic: bool,
    has_last_slot: bool,
    last_slot: i32,
    cores: Text,
    filters: Texts,
    shaders: Texts,
    netplay: NetplayData,
    challenge: ChallengeData,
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

#[cfg(unix)]
extern "C" {
    fn access(path: *const c_char, mode: c_int) -> c_int;
}

fn variable(name: &str) -> Option<Vec<u8>> {
    std::env::var_os(name).map(OsStringExt::into_vec)
}

#[cfg(unix)]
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
/// The list and its texts are valid during `'a`.
unsafe fn folders<'a>(list: &Texts) -> Vec<&'a Path> {
    // SAFETY: guaranteed by the caller
    unsafe { list.get() }.into_iter().map(path).collect()
}

/// # Safety
/// The texts are valid during `'a`.
unsafe fn netplay<'a>(data: &NetplayData) -> Option<Netplay<'a>> {
    let mode = match data.mode {
        0 => Mode::Host,
        1 => Mode::Client,
        2 => Mode::Spectator,
        _ => return None,
    };
    // SAFETY: guaranteed by the caller
    unsafe {
        Some(Netplay {
            mode,
            host: data.host.get(),
            port: data.port,
            password: data.password.get(),
            session: data.session.get(),
            nickname: data.nickname.get(),
            ping: data.ping,
        })
    }
}

/// # Safety
/// The texts and the options are valid during `'a`.
unsafe fn challenge<'a>(data: &ChallengeData) -> Option<Challenge<'a>> {
    // SAFETY: guaranteed by the caller
    data.is_locked.then(|| unsafe {
        Challenge {
            command_port: data.command_port,
            options: layer(&data.options),
            folder: path(data.folder.get()),
        }
    })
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
            udev: pad.has_udev.then(|| inputs(&pad.udev)),
            mapping: pad.mapping.get(),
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
                decorations: folders(&data.decorations),
                cores: path(data.cores.get()),
                filters: folders(&data.filters),
                shaders: folders(&data.shaders),
            },
            state: State {
                slot: data.has_slot.then_some(data.slot),
                file: path(data.state.get()),
                is_automatic: data.is_automatic,
                last_slot: data.has_last_slot.then_some(data.last_slot),
            },
            netplay: netplay(&data.netplay),
            challenge: challenge(&data.challenge),
            installed: installed
                .map(|item| (item.emulator.get(), item.arguments.get()))
                .collect(),
            screen: [data.width, data.height],
            is_x86_64: data.is_x86_64,
            is_arm64: data.is_arm64,
            system: System {
                variable,
                is_executable,
            },
        }
    }
}

/// Gives the file of the program that runs Flycast, or nothing when it is not installed. `installed` is the command of the
/// catalog, or nothing.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_find_flycast(installed: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (installed, mut out) = unsafe { (installed.get(), sink(out, append)) };
    let system = System {
        variable,
        is_executable,
    };
    if let Some(file) = flycast::program(&installed, &system) {
        out(bytes(&file));
    }
}

/// Gives the file of a core, or nothing when it is not installed. `cores` is the folder of those of ES.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_find_core(core: Text, cores: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (core, cores, mut out) = unsafe { (core.get(), cores.get(), sink(out, append)) };
    if let Some(file) = retroarch::find_core(variable, path(cores), &retroarch::library(core)) {
        out(bytes(&file));
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_library(core: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&retroarch::library(core.get())) }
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
