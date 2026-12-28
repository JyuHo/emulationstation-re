// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.ppsspp), Copyright (c) 2026 The Batocera Team.

//! PPSSPP, for the PSP. `$XDG_CONFIG_HOME/ppsspp` is its memory stick, where the folders of the saves and of the
//! screenshots are links to those of ES. An option `ppsspp.<section>.<key>` of ES sets any key of its settings.

use crate::config::Value::{self, Capital, Chosen, Fixed};
use crate::config::{load, section, set_keys};
use crate::files::{link_folder, parent, write};
use crate::gamepad::{hotkey, Control, HOTKEYS};
use crate::launch::{bytes, Command, Error, Launch, CATALOG_OR_PACKAGE};
use crate::program;
use es_utils::ini::Ini;
use std::io;
use std::path::Path;

const GRAPHICS: &[(&str, Value)] = &[
    ("InternalResolution", Chosen("internal_resolution", "1")),
    ("MultiSampleLevel", Chosen("msaa", "0")),
    ("SoftwareRenderer", Fixed("False")),
    ("FullScreen", Fixed("True")),
    ("VerticalSync", Capital("vsync", false)),
    ("FrameSkip", Chosen("frameskip", "0")),
    ("AutoFrameSkip", Capital("autoframeskip", false)),
    ("SkipBufferEffects", Capital("skip_buffer_effects", false)),
    ("DisableRangeCulling", Capital("disable_culling", false)),
    ("SkipGPUReadbackMode", Chosen("skip_gpu_readbacks", "0")),
    (
        "TextureBackoffCache",
        Capital("lazy_texture_caching", false),
    ),
    ("SplineBezierQuality", Chosen("curves_quality", "2")),
    ("RenderDuplicateFrames", Capital("duplicate_frames", false)),
    ("InflightFrames", Chosen("buffer_graphics", "3")),
    ("HardwareTransform", Fixed("True")),
    ("SoftwareSkinning", Capital("software_skinning", true)),
    (
        "HardwareTessellation",
        Capital("hardware_tessellation", false),
    ),
    ("TexScalingType", Chosen("texture_scaling_type", "0")),
    ("TexScalingLevel", Chosen("texture_scaling_level", "1")),
    ("TexDeposterize", Capital("texture_deposterize", false)),
    ("AnisotropyLevel", Chosen("anisotropic_filtering", "4")),
    ("TextureFiltering", Chosen("texture_filtering", "1")),
    ("Smart2DTexFiltering", Capital("smart_2d", false)),
];

const ACHIEVEMENTS: &[(&str, Value)] = &[
    ("AchievementsEnable", Fixed("True")),
    (
        "AchievementsUserName",
        Chosen("retroachievements.username", ""),
    ),
    (
        "AchievementsChallengeMode",
        Capital("retroachievements.hardcore", false),
    ),
    (
        "AchievementsEncoreMode",
        Capital("retroachievements.encore", false),
    ),
    (
        "AchievementsUnofficial",
        Capital("retroachievements.unofficial", false),
    ),
    ("AchievementsSoundEffects", Fixed("True")),
];

const BUTTONS: [(&str, Control); 12] = [
    ("Cross", Control::South),
    ("Circle", Control::East),
    ("Square", Control::West),
    ("Triangle", Control::North),
    ("Start", Control::Start),
    ("Select", Control::Back),
    ("L", Control::LeftShoulder),
    ("R", Control::RightShoulder),
    ("Up", Control::DPadUp),
    ("Down", Control::DPadDown),
    ("Left", Control::DPadLeft),
    ("Right", Control::DPadRight),
];

/// The axes of the sticks: 4000, then two numbers for each axis, the positive direction first
const STICKS: [(&str, i32); 8] = [
    ("An.Left", 4001),
    ("An.Right", 4000),
    ("An.Up", 4003),
    ("An.Down", 4002),
    ("RightAn.Left", 4005),
    ("RightAn.Right", 4004),
    ("RightAn.Up", 4007),
    ("RightAn.Down", 4006),
];

/// In the order of `HOTKEYS`
const ACTIONS: [&str; 10] = [
    "Exit App",
    "Pause",
    "Reset",
    "Load State",
    "Save State",
    "Next Slot",
    "Previous Slot",
    "Rewind",
    "Fast-forward",
    "Screenshot",
];

/// The number of a control for PPSSPP (`Common/Input/KeyCodes.h`)
fn code(control: Control) -> i32 {
    match control {
        Control::South => 189,
        Control::East => 190,
        Control::West => 191,
        Control::North => 188,
        Control::Back => 196,
        Control::Guide => 4,
        Control::Start => 197,
        Control::LeftStick => 198,
        Control::RightStick => 199,
        Control::LeftShoulder => 193,
        Control::RightShoulder => 192,
        Control::DPadUp => 19,
        Control::DPadDown => 20,
        Control::DPadLeft => 21,
        Control::DPadRight => 22,
        Control::LeftTrigger => 4008,
        Control::RightTrigger => 4010,
    }
}

fn configure(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    let is_on = |key| settings.is_on(key, false);
    // RetroArch has the same option, written "vulkan"
    let backend = settings.text("gfxbackend", "");
    let is_vulkan = backend.eq_ignore_ascii_case(b"vulkan");
    section(ini, "Graphics")
        .set(
            "GraphicsBackend",
            if is_vulkan { "VULKAN" } else { "OPENGL" },
        )
        .set_all(settings, GRAPHICS)
        .set("iShowStatusFlags", if is_on("showFPS") { "6" } else { "0" })
        .set("DisplayIntegerScale", "False");

    let has_achievements = is_on("retroachievements");
    let account = settings.get("retroachievements.username");
    let name = account.filter(|_| has_achievements);
    let name = name.unwrap_or(settings.text("netplay.nickname", "Player"));
    section(ini, "SystemParam")
        .set("NickName", name)
        .set("EncryptSave", "False") // the saves can move to another computer
        .set("MemStickSize", "32");
    let mut general = section(ini, "General");
    general
        .set("FirstRun", "False")
        .set(
            "RewindSnapshotInterval",
            if is_on("rewind") { "5" } else { "0" },
        )
        .set_all(
            settings,
            &[("EnableCheats", Capital("enable_cheats", false))],
        )
        .set("CheckForNewVersion", "False")
        .set("AskForExitConfirmationAfterSeconds", "0"); // "Exit App" would ask
    if let Some(slot) = launch.state.slot {
        general.set_number("StateSlot", slot);
    }
    section(ini, "Upgrade")
        .set("UpgradeMessage", "")
        .set("UpgradeVersion", "")
        .set("DismissedVersion", "");
    if has_achievements {
        section(ini, "Achievements").set_all(settings, ACHIEVEMENTS);
    } else {
        section(ini, "Achievements")
            .set("AchievementsEnable", "False")
            .set("AchievementsChallengeMode", "False");
    }
    configure_network(launch, ini);
    set_keys(ini, settings, "ppsspp.");
}

/// To play with other consoles that are near. Off, unless the player asks for it.
fn configure_network(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    let mut network = section(ini, "Network");
    network.set_all(
        settings,
        &[("EnableWlan", Capital("network_enable", false))],
    );
    if !settings.is_on("network_enable", false) {
        return;
    }
    let is_host = settings.text("lan_adhoc_mode", "off") == b"host";
    network.set("EnableAdhocServer", if is_host { "True" } else { "False" });
    match settings.get("adhoc_server") {
        None => network.remove("proAdhocServer"),
        Some(b"__manual__") => &mut network,
        Some(server) => network.set("proAdhocServer", server),
    }
    .set("PortOffset", settings.text("adhoc_port_offset", "10000"))
    .set_all(settings, &[("EnableUPnP", Capital("upnp_enable", false))]);
}

/// All the pads are the pad 0 for PPSSPP, whose number is 10
fn configure_controls(launch: &Launch, ini: &mut Ini) {
    let mut keys = section(ini, "ControlMapping");
    for (name, control) in BUTTONS {
        keys.set(name, format!("10-{}", code(control)));
    }
    for (name, code) in STICKS {
        keys.set(name, format!("10-{code}"));
    }
    let pad = launch.first_pad();
    let held = pad.map_or(Control::Guide, |pad| hotkey(&pad.inputs));
    for (action, control) in ACTIONS.iter().zip(HOTKEYS) {
        keys.set(action, format!("10-{}:10-{}", code(held), code(control)));
    }
}

fn write_files(launch: &Launch, card: &Path, saves: &Path) -> io::Result<()> {
    let stick = card.join("PSP");
    let system = stick.join("SYSTEM");
    let mut ini = load(&system.join("ppsspp.ini"));
    configure(launch, &mut ini);
    write(&system.join("ppsspp.ini"), &ini.to_text())?;
    if !cfg!(windows) {
        let mut controls = load(&system.join("controls.ini"));
        configure_controls(launch, &mut controls);
        write(&system.join("controls.ini"), &controls.to_text())?;
    }

    let token = launch.settings.get("retroachievements.token");
    if let Some(token) = token.filter(|_| launch.settings.is_on("retroachievements", false)) {
        write(&system.join("ppsspp_retroachievements.dat"), token)?;
    }

    for (name, target) in [
        ("SAVEDATA", &*saves.join("SAVEDATA")),
        ("PPSSPP_STATE", &saves.join("PPSSPP_STATE")),
        ("SCREENSHOT", launch.paths.screenshots),
    ] {
        link_folder(&stick.join(name), target);
    }
    Ok(())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let paths = &launch.paths;
    let home = &paths.configs.join("ppsspp");
    let saves = &paths.saves.join("psp");
    let shared = [home, saves, paths.screenshots, parent(launch.rom)];
    let names = ["PPSSPPSDL", "ppsspp", "PPSSPPQt"];
    let mut command = program::command(launch, "ppsspp", &names, &shared)
        .ok_or_else(|| Error::missing("PPSSPP", CATALOG_OR_PACKAGE))?;
    let card = program::settings_folder(&command, home.join("ppsspp"), "memstick");
    write_files(launch, &card, saves).map_err(|error| Error::cannot_write("PPSSPP", &error))?;

    command.add([bytes(launch.rom), b"--fullscreen"]);
    if !launch.state.file.as_os_str().is_empty() {
        command.add_joined(&[b"--state=", bytes(launch.state.file)]);
    }
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    // there, it does not read the pads with SDL: it keeps its own controls, that have no hotkeys
    command.is_closed_by_hotkey = cfg!(windows);
    Ok(command)
}
