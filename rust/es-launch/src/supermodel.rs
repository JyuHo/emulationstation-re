// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.supermodel), Copyright (c) 2026 The Batocera Team.

//! Supermodel, for the Model 3 of Sega. It reads its files from the folder where it starts: its settings, and
//! `Games.xml`, the list of the games that comes with it. Its keys of the keyboard stay next to the pads.

use crate::config::{load, section};
use crate::files::{parent, split_name, write};
use crate::launch::{bytes, path, Command, Error, Launch, Reason};
use crate::program;
use es_utils::ini::Ini;
use std::os::unix::fs::symlink;
use std::path::{Path, PathBuf};
use std::{fs, io};

/// The inputs of the console, with their key and the control of the pad
type Inputs = [(&'static str, &'static str, &'static str)];

const PLAYER_1: &Inputs = &[
    ("InputStart1", "KEY_1", "BUTTON8"),
    ("InputCoin1", "KEY_3", "BUTTON7"),
    ("InputServiceA", "KEY_5", "BUTTON9"),
    ("InputTestA", "KEY_6", "BUTTON10"),
    ("InputJoyUp", "KEY_UP", "POV1_UP"),
    ("InputJoyDown", "KEY_DOWN", "POV1_DOWN"),
    ("InputJoyLeft", "KEY_LEFT", "POV1_LEFT"),
    ("InputJoyRight", "KEY_RIGHT", "POV1_RIGHT"),
    ("InputPunch", "KEY_A", "BUTTON3"),
    ("InputKick", "KEY_S", "BUTTON4"),
    ("InputGuard", "KEY_D", "BUTTON1"),
    ("InputEscape", "KEY_F", "BUTTON2"),
    ("InputShift", "KEY_A", "BUTTON1"),
    ("InputBeat", "KEY_S", "BUTTON3"),
    ("InputCharge", "KEY_D", "BUTTON4"),
    ("InputJump", "KEY_F", "BUTTON2"),
    ("InputShortPass", "KEY_A", "BUTTON1"),
    ("InputLongPass", "KEY_S", "BUTTON3"),
    ("InputShoot", "KEY_D", "BUTTON2"),
    ("InputSteering", "", "XAXIS"),
    ("InputAccelerator", "KEY_UP", "RZAXIS_POS"),
    ("InputBrake", "KEY_DOWN", "ZAXIS_POS"),
    ("InputGearShiftUp", "KEY_Y", "BUTTON6"),
    ("InputGearShiftDown", "KEY_H", "BUTTON5"),
    ("InputGearShift1", "KEY_Q", "RXAXIS_NEG"),
    ("InputGearShift2", "KEY_W", "RYAXIS_POS"),
    ("InputGearShift3", "KEY_E", "RYAXIS_NEG"),
    ("InputGearShift4", "KEY_R", "RXAXIS_POS"),
    ("InputVR1", "KEY_A", "POV1_UP"),
    ("InputVR2", "KEY_S", "POV1_DOWN"),
    ("InputVR3", "KEY_D", "POV1_LEFT"),
    ("InputVR4", "KEY_F", "POV1_RIGHT"),
    ("InputViewChange", "KEY_A", "BUTTON1"),
    ("InputHandBrake", "KEY_S", "BUTTON2"),
    ("InputRearBrake", "KEY_S", "BUTTON2"),
    ("InputMusicSelect", "KEY_D", "BUTTON4"),
    ("InputAnalogJoyX", "MOUSE_XAXIS", "XAXIS"),
    ("InputAnalogJoyY", "MOUSE_YAXIS", "YAXIS"),
    ("InputGunX", "MOUSE_XAXIS", "RXAXIS"),
    ("InputGunY", "MOUSE_YAXIS", "RYAXIS"),
    ("InputAnalogGunX", "MOUSE_XAXIS", "RXAXIS"),
    ("InputAnalogGunY", "MOUSE_YAXIS", "RYAXIS"),
    (
        "InputAnalogJoyTrigger",
        "KEY_A,MOUSE_LEFT_BUTTON",
        "RZAXIS_POS",
    ),
    ("InputTrigger", "KEY_A,MOUSE_LEFT_BUTTON", "RZAXIS_POS"),
    (
        "InputAnalogTriggerLeft",
        "KEY_A,MOUSE_LEFT_BUTTON",
        "RZAXIS_POS",
    ),
    (
        "InputAnalogJoyEvent",
        "KEY_S,MOUSE_RIGHT_BUTTON",
        "ZAXIS_POS",
    ),
    ("InputOffscreen", "KEY_S,MOUSE_RIGHT_BUTTON", "ZAXIS_POS"),
    (
        "InputAnalogTriggerRight",
        "KEY_S,MOUSE_RIGHT_BUTTON",
        "ZAXIS_POS",
    ),
];

const PLAYER_2: &Inputs = &[
    ("InputStart2", "KEY_2", "BUTTON8"),
    ("InputCoin2", "KEY_4", "BUTTON7"),
    ("InputJoyUp2", "", "POV1_UP"),
    ("InputJoyDown2", "", "POV1_DOWN"),
    ("InputJoyLeft2", "", "POV1_LEFT"),
    ("InputJoyRight2", "", "POV1_RIGHT"),
    ("InputPunch2", "", "BUTTON3"),
    ("InputKick2", "", "BUTTON4"),
    ("InputGuard2", "", "BUTTON1"),
    ("InputEscape2", "", "BUTTON2"),
    ("InputShortPass2", "", "BUTTON1"),
    ("InputLongPass2", "", "BUTTON3"),
    ("InputShoot2", "", "BUTTON2"),
];

/// Where the files of a package can be
const SHARES: [&str; 4] = [
    "/usr/share/supermodel/Config",
    "/usr/share/supermodel",
    "/usr/local/share/supermodel/Config",
    "/usr/local/share/supermodel",
];

fn add_options(launch: &Launch, home: &Path, command: &mut Command) {
    let settings = &launch.settings;
    let is_on = |key| settings.is_on(key, false);
    let chosen = |key| settings.text(key, "");

    command.add(["-fullscreen"]);
    command.add_joined(&[b"-channels=", settings.text("m3_audio_channels", "2")]);
    if let Some(backend) = settings.get("graphics_backend") {
        command.add_joined(&[b"-graphics-backend=", backend]);
    }
    command.add(["-new3d"]);
    match chosen("m3_scsp") {
        b"" => {}
        b"legacy" => command.add(["-legacy-scsp"]),
        _ => command.add(["-new-scsp"]),
    }
    if is_on("m3_wideScreen") {
        command.add(["-wide-screen", "-wide-bg"]);
    }
    // too slow for the small ARM computers
    if !launch.is_arm64 && is_on("quadRendering") {
        command.add(["-quad-rendering"]);
    }
    let supersampling = chosen("m3_supersampling");
    if !matches!(supersampling, b"" | b"1") {
        command.add_joined(&[b"-ss=", supersampling]);
    }
    let scale = settings.text("m3_renderscale", if launch.is_arm64 { "1" } else { "0" });
    if scale != b"0" {
        command.add_joined(&[b"-render-scale=", scale]);
    }
    if is_on("m3_stretch") {
        command.add(["-stretch"]);
    }
    let has_sync = settings.is_on("m3_vsync", true);
    command.add([if has_sync { "-vsync" } else { "-no-vsync" }]);
    if is_on("m3_true_hz") {
        command.add(["-true-hz"]);
    }
    if is_on("m3_no_white_flash") {
        command.add(["-no-white-flash"]);
    }
    let add_chosen = |command: &mut Command, name: &[u8], key| {
        if let Some(value) = settings.get(key) {
            command.add_joined(&[name, value]);
        }
    };
    add_chosen(command, b"-crosshairs=", "crosshairs");
    // always given: the settings of the player could turn it on
    let has_force = is_on("forceFeedback");
    command.add([if has_force {
        "-force-feedback"
    } else {
        "-no-force-feedback"
    }]);
    add_chosen(command, b"-ppc-frequency=", "ppcFreq");
    add_chosen(command, b"-crtcolors=", "crt_colour");
    add_chosen(command, b"-upscalemode=", "upscale_mode");

    let [width, height] = launch.screen;
    if width > 0 && height > 0 {
        command.add([format!("-res={width},{height}")]);
    }
    command.add_joined(&[b"-log-output=", bytes(&home.join("Supermodel.log"))]);
    command.add([bytes(launch.rom)]);
}

fn configure(launch: &Launch, home: &Path, saves: &Path, ini: &mut Ini) {
    let settings = &launch.settings;
    section(ini, "Global")
        .set("AnalysisPath", bytes(&home.join("Analysis")))
        .set("NVRAMPath", bytes(&saves.join("NVRAM")))
        .set("SavesPath", bytes(&saves.join("Saves")))
        .set("ScreenshotsPath", bytes(&screenshots(launch)))
        .set("AssetsPath", bytes(&home.join("Assets")))
        .set("LogPath", bytes(home))
        // with the mapping that ES gives, all the pads are the same
        .set("InputSystem", "sdlgamepad");
    let (game, _) = split_name(launch.rom);
    if ini.has_section(game) {
        ini.set(game, b"InputSystem", b"sdlgamepad");
    }

    // for the lamps of a cabinet, and the programs that move a wheel
    let mut global = section(ini, "Global");
    if settings.text("m3_outputs", "none") == b"net" {
        global
            .set("Outputs", "net")
            .set_on("OutputsWithLF", settings.is_on("m3_outputs_lf", false))
            .set("OutputsTCPPort", settings.text("m3_outputs_tcp", "8000"))
            .set(
                "OutputsUDPBroadcastPort",
                settings.text("m3_outputs_udp", "8001"),
            );
    } else {
        global.set("Outputs", "none");
    }

    for (player, inputs) in [(1, PLAYER_1), (2, PLAYER_2)] {
        let Some(pad) = launch.pads.iter().find(|pad| pad.player == player) else {
            continue;
        };
        let number = pad.index.max(0) + 1;
        for (input, key, control) in inputs {
            let comma = if key.is_empty() { "" } else { "," };
            global.set(input, format!("{key}{comma}JOY{number}_{control}"));
        }
    }
}

fn screenshots(launch: &Launch) -> PathBuf {
    launch.paths.screenshots.join("supermodel")
}

/// Whether the first file is more recent. True when the second one is not there.
fn is_newer(file: &Path, other: &Path) -> bool {
    let time = |file: &Path| file.metadata().and_then(|data| data.modified()).ok();
    !other.exists() || time(file) > time(other)
}

/// The files that come with Supermodel. A full disk leaves the old ones.
fn copy_files(program: &Path, config: &Path) -> io::Result<()> {
    let near = program
        .is_absolute()
        .then(|| parent(program).join("Config"));
    let mut shares = near.into_iter().chain(SHARES.map(PathBuf::from));
    let Some(share) = shares.find(|share| share.join("Games.xml").is_file()) else {
        return Ok(());
    };
    let (games, settings) = (share.join("Games.xml"), share.join("Supermodel.ini"));
    if is_newer(&games, &config.join("Games.xml")) {
        write(&config.join("Games.xml"), &fs::read(games)?)?;
    }
    let own = config.join("Supermodel.ini");
    if settings.is_file() && !own.exists() {
        write(&own, &fs::read(settings)?)?;
    }
    Ok(())
}

fn prepare(launch: &Launch, home: &Path, saves: &Path, program: &Path) -> io::Result<()> {
    let config = &home.join("Config");
    fs::create_dir_all(config)?;
    fs::create_dir_all(home.join("Analysis"))?;
    fs::create_dir_all(screenshots(launch))?;
    // for the versions that do not read the paths of the saves in the settings
    for name in ["NVRAM", "Saves"] {
        fs::create_dir_all(saves.join(name))?;
        if home.join(name).symlink_metadata().is_err() {
            symlink(saves.join(name), home.join(name))?;
        }
    }
    copy_files(program, config)
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let paths = &launch.paths;
    let home = &paths.configs.join("supermodel");
    let saves = &paths.saves.join("model3");
    let shared = [home, saves, paths.screenshots, parent(launch.rom)];
    let names = ["supermodel", "Supermodel"];
    let mut command = program::command(launch, "supermodel", &names, &shared)
        .ok_or_else(|| Error::missing("Supermodel", "with your package manager (supermodel)"))?;

    let cannot_write = |error| Error::cannot_write("Supermodel", &error);
    let program = path(&command.arguments[0]);
    prepare(launch, home, saves, program).map_err(cannot_write)?;
    let config = home.join("Config");
    if !config.join("Games.xml").exists() {
        let message = [
            b"Supermodel's Games.xml was not found: copy it to ",
            bytes(&config),
            b".",
        ];
        return Err(Error::new(Reason::InvalidConfiguration, message.concat()));
    }
    let file = config.join("Supermodel.ini");
    let mut ini = load(&file);
    configure(launch, home, saves, &mut ini);
    write(&file, &ini.to_text()).map_err(cannot_write)?;

    add_options(launch, home, &mut command);
    command.folder = bytes(home).to_vec();
    command.is_closed_by_hotkey = true; // its hotkeys are on the keyboard
    Ok(command)
}
