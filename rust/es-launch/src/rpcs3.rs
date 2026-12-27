// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.rpcs3), Copyright (c) 2026 The Batocera Team.

//! RPCS3, for the `PlayStation` 3. It needs the firmware of the console, that it installs from the file of Sony the first
//! time. Its settings keep what the player changed for the keys that ES does not have.

use crate::config::{load, section};
use crate::files::{parent, split_name, write};
use crate::launch::{bytes, path, Command, Error, Launch, Reason, Settings, CATALOG_OR_PACKAGE};
use crate::program;
use crate::rpcs3_pads;
use es_utils::yaml::{quote, Yaml};
use std::path::{Path, PathBuf};
use std::{fs, io};

enum Value {
    /// As it is in the file
    Raw(&'static str),
    Word(&'static str),
    /// An option of ES and its usual value
    Text(&'static str, &'static str),
    Switch(&'static str, bool),
    Number(&'static str, i32),
    /// It can have decimals, and is kept as the player wrote it
    Decimal(&'static str, &'static str),
}

use Value::{Decimal, Number, Raw, Switch, Text, Word};

const SECTIONS: [&str; 9] = [
    "Core",
    "Video",
    "Audio",
    "Input/Output",
    "System",
    "Net",
    "Savestate",
    "Miscellaneous",
    "Log",
];

const CORE: &[(&str, Value)] = &[
    ("PPU Decoder", Text("rpcs3_ppudecoder", "Recompiler (LLVM)")),
    ("SPU Decoder", Text("rpcs3_spudecoder", "Recompiler (LLVM)")),
    (
        "SPU XFloat Accuracy",
        Text("rpcs3_spuxfloataccuracy", "Approximate"),
    ),
    ("SPU Cache", Raw("true")),
    ("Preferred SPU Threads", Number("rpcs3_sputhreads", 0)),
    (
        "SPU loop detection",
        Switch("rpcs3_spuloopdetection", false),
    ),
    ("SPU Block Size", Text("rpcs3_spublocksize", "Safe")),
    (
        "Thread Scheduler Mode",
        Text("rpcs3_thread_scheduler", "Operating System"),
    ),
    ("Clocks scale", Number("rpcs3_clocks_scale", 100)),
    (
        "Max CPU Preempt Count",
        Number("rpcs3_maxcpu_preemptcount", 0),
    ),
    (
        "Sleep Timers Accuracy",
        Text("rpcs3_sleep_timers_accuracy", "As Host"),
    ),
    ("RSX FIFO Fetch Accuracy", Text("rpcs3_rsx_fifo", "Atomic")),
];

const VIDEO: &[(&str, Value)] = &[("Aspect ratio", Text("rpcs3_ratio", "16:9"))];

const SYNC: &[(&str, Value)] = &[
    ("VSync Mode", Text("rpcs3_vsync", "Disabled")),
    (
        "Stretch To Display Area",
        Switch("rpcs3_stretchdisplay", false),
    ),
];

const BUFFERS: &[(&str, Value)] = &[
    ("Write Color Buffers", Switch("rpcs3_colorbuffers", false)),
    (
        "Read Color Buffers",
        Switch("rpcs3_read_colorbuffers", false),
    ),
    ("Disable Vertex Cache", Switch("rpcs3_vertexcache", false)),
    (
        "Anisotropic Filter Override",
        Number("rpcs3_anisotropic", 0),
    ),
    ("MSAA", Text("rpcs3_aa", "Auto")),
];

const PICTURE: &[(&str, Value)] = &[
    ("Shader Precision", Text("rpcs3_shader", "Auto")),
    ("Resolution", Word("1280x720")),
    ("Resolution Scale", Number("rpcs3_resolution_scale", 100)),
    (
        "Minimum Scalable Dimension",
        Decimal("rpcs3_resolution_scale_threshold", "16"),
    ),
    ("Output Scaling Mode", Text("rpcs3_scaling", "Bilinear")),
    (
        "FidelityFX CAS Sharpening Intensity",
        Decimal("rpcs3_fsr_sharpening", "50"),
    ),
    ("Shader Compiler Threads", Number("rpcs3_num_compilers", 0)),
    ("Multithreaded RSX", Switch("rpcs3_rsx", false)),
    (
        "Write Depth Buffer",
        Switch("rpcs3_write_depth_buffers", false),
    ),
    (
        "Read Depth Buffer",
        Switch("rpcs3_read_depth_buffers", false),
    ),
    ("Strict Rendering Mode", Switch("rpcs3_strict", false)),
    (
        "Force CPU Blit",
        Switch("rpcs3_force_cpu_blit_emulation", false),
    ),
];

const AUDIO: &[(&str, Value)] = &[
    ("Renderer", Word("Cubeb")),
    ("Master Volume", Raw("100")),
    ("Audio Format", Text("rpcs3_audio_format", "Automatic")),
    ("Convert to 16 bit", Switch("rpcs3_audio_16bit", false)),
];

const OTHERS: &[(&str, Value)] = &[
    ("Exit RPCS3 when process finishes", Raw("true")),
    ("Start games in fullscreen mode", Raw("true")),
    ("Show shader compilation hint", Raw("false")),
    ("Prevent display sleep while running games", Raw("true")),
    ("Show trophy popups", Raw("false")),
];

const FRAME_LIMITS: [&[u8]; 9] = [
    b"Off",
    b"30",
    b"50",
    b"60",
    b"120",
    b"Display",
    b"Auto",
    b"PS3 Native",
    b"Infinite",
];

fn is_number(text: &[u8]) -> bool {
    let text = std::str::from_utf8(text).unwrap_or_default();
    !text.starts_with('+') && text.parse::<f64>().is_ok_and(f64::is_finite)
}

/// A map of the file, to set several of its keys
struct Map<'a> {
    yaml: &'a mut Yaml,
    path: Vec<&'a [u8]>,
}

impl Map<'_> {
    fn raw(&mut self, key: &str, raw: impl AsRef<[u8]>) {
        let path = [&self.path, &[key.as_bytes()][..]].concat();
        self.yaml.set_raw(&path, raw.as_ref());
    }

    fn text(&mut self, key: &str, text: impl AsRef<[u8]>) {
        self.raw(key, quote(text.as_ref()));
    }

    fn switch(&mut self, key: &str, is_on: bool) {
        self.raw(key, if is_on { "true" } else { "false" });
    }

    fn all(&mut self, settings: &Settings, keys: &[(&str, Value)]) {
        for (key, value) in keys {
            match value {
                Raw(raw) => self.raw(key, raw),
                Word(text) => self.text(key, text),
                Text(option, usual) => self.text(key, settings.text(option, usual)),
                Switch(option, usual) => self.switch(key, settings.is_on(option, *usual)),
                Number(option, usual) => self.raw(key, settings.number(option, *usual).to_string()),
                Decimal(option, usual) => {
                    let chosen = settings.get(option).filter(|text| is_number(text));
                    self.raw(key, chosen.unwrap_or(usual.as_bytes()));
                }
            }
        }
    }
}

fn map<'a>(yaml: &'a mut Yaml, name: &'a str) -> Map<'a> {
    Map {
        yaml,
        path: vec![name.as_bytes()],
    }
}

fn configure(launch: &Launch, yaml: &mut Yaml) {
    let settings = &launch.settings;
    // the folders are in another file now, but not the other settings of this section
    let is_folder = |key: &&[u8]| key.starts_with(b"/") || key.starts_with(b"$(");
    let keys = yaml.keys(&[b"VFS"]).filter(is_folder);
    let folders: Vec<_> = keys.map(<[u8]>::to_vec).collect();
    for key in folders {
        yaml.remove(&[b"VFS", &key]);
    }
    for section in SECTIONS {
        yaml.add_map(&[section.as_bytes()]);
    }

    map(yaml, "Core").all(settings, CORE);
    configure_video(settings, yaml);

    let is_stretched = settings.is_on("rpcs3_timestretch", false);
    let has_buffer = is_stretched || settings.is_on("rpcs3_audiobuffer", true);
    let mut audio = map(yaml, "Audio");
    audio.all(settings, AUDIO);
    audio.switch("Enable Buffering", has_buffer);
    let duration = settings.number("rpcs3_audiobuffer_duration", 34);
    audio.raw("Desired Audio Buffer Duration", duration.to_string());
    audio.switch("Enable Time Stretching", is_stretched);
    let threshold = settings.number("rpcs3_timestretch_threshold", 75);
    audio.raw("Time Stretching Threshold", threshold.to_string());

    let has_gun = yaml.get(&[b"Input/Output", b"Move"]).as_deref() == Some(b"Gun");
    let mut inputs = map(yaml, "Input/Output");
    let mode = settings.text("rpcs3_pad_mode", "Single-threaded");
    inputs.text("Pad handler mode", mode);
    let has_cursor = settings.is_on("rpcs3_crosshairs", false);
    inputs.switch("Show move cursor", has_cursor);
    if has_gun {
        // left by Batocera: ES does not have the guns
        inputs.text("Move", "Null");
        inputs.text("Camera", "Null");
        inputs.text("Camera type", "Unknown");
    }
    yaml.remove(&[b"System", b"Console PSID"]); // only for the arcade games
    map(yaml, "Miscellaneous").all(settings, OTHERS);
}

fn configure_video(settings: &Settings, yaml: &mut Yaml) {
    let backend = settings.text("rpcs3_gfxbackend", "Vulkan");
    let mut video = map(yaml, "Video");
    video.text("Renderer", backend);
    video.all(settings, VIDEO);
    let usual = "Async Recompiler with Shader Interpreter";
    // RPCS3 gave them other names, and the player can still have the old ones
    let mode = match settings.text("rpcs3_shadermode", usual) {
        b"Async with Shader Interpreter" => usual.as_bytes(),
        b"Async Shader Recompiler" => b"Async Recompiler (multi-threaded)",
        b"Shader Recompiler" => b"Legacy Recompiler (single-threaded)",
        mode => mode,
    };
    video.text("Shader Mode", mode);
    video.all(settings, SYNC);

    // one that RPCS3 knows, or any number
    let limit = settings.text("rpcs3_framelimit", "Auto");
    let (limit, second): (&[u8], &[u8]) = if FRAME_LIMITS.contains(&limit) {
        (limit, b"0")
    } else if is_number(limit) {
        (b"Off", limit)
    } else {
        (b"Auto", b"0")
    };
    video.text("Frame limit", limit);
    video.raw("Second Frame Limit", second);
    video.all(settings, BUFFERS);

    let zcull = settings.text("rpcs3_zcull", "");
    let is_accurate = !matches!(zcull, b"Approximate" | b"Relaxed" | b"Disable");
    video.switch("Accurate ZCULL stats", is_accurate);
    video.switch("Relaxed ZCULL Sync", zcull == b"Relaxed");
    video.switch("Disable ZCull Occlusion Queries", zcull == b"Disable");
    video.all(settings, PICTURE);
    yaml.remove(&[b"Video", b"VSync"]); // it has another name now

    if backend == b"Vulkan" {
        let mut vulkan = Map {
            yaml,
            path: vec![b"Video", b"Vulkan"],
        };
        let is_async = settings.is_on("rpcs3_async_texture", false);
        vulkan.switch("Asynchronous Texture Streaming", is_async);
        let scheduler = settings.text("rpcs3_vk_async_scheduler", "Safe");
        vulkan.text("Asynchronous Queue Scheduler", scheduler);
        yaml.remove(&[b"Video", b"Vulkan", b"Asynchronous Texture Streaming 2"]);
    }
}

/// The folders of the console
fn folders(disk: &Path) -> Yaml {
    let mut yaml = Yaml::parse(b"");
    let disk = [bytes(disk), b"/"].concat();
    for (name, folder) in [
        ("$(EmulatorDir)", &b""[..]),
        ("/dev_hdd0/", &disk),
        ("/dev_hdd1/", b"$(EmulatorDir)dev_hdd1/"),
        ("/dev_flash/", b"$(EmulatorDir)dev_flash/"),
        ("/dev_flash2/", b"$(EmulatorDir)dev_flash2/"),
        ("/dev_flash3/", b"$(EmulatorDir)dev_flash3/"),
        ("/dev_bdvd/", b"$(EmulatorDir)dev_bdvd/"),
        ("/games/", b"$(EmulatorDir)games/"),
        ("/app_home/", b""),
    ] {
        yaml.set_raw(&[name.as_bytes()], &quote(folder));
    }
    for number in 0..8 {
        let name = format!("/dev_usb00{number}");
        let mut usb = Map {
            yaml: &mut yaml,
            path: vec![b"/dev_usb***/", name.as_bytes()],
        };
        let is_first = number == 0;
        usb.text(
            "Path",
            if is_first {
                "$(EmulatorDir)dev_usb000/"
            } else {
                ""
            },
        );
        for key in ["Serial", "VID", "PID"] {
            usb.text(key, "");
        }
    }
    yaml
}

/// The file that starts the game. A `.psn` file has the number of a game that is installed.
fn game(launch: &Launch, disk: &Path) -> Result<PathBuf, Error> {
    let rom = launch.rom;
    let extension = split_name(rom).1.to_ascii_lowercase();
    if extension == b".psn" {
        let text = fs::read(rom).unwrap_or_default();
        let is_blank = |c: &u8| matches!(c, b' ' | b'\t'..=b'\r');
        let mut lines = text.split(|c| *c == b'\n').map(|line| {
            let word = line.iter().copied().filter(|c| !is_blank(c));
            word.collect::<Vec<u8>>()
        });
        let number = lines.rfind(|line| line.len() >= 9);
        let number = number.ok_or_else(|| {
            let name = crate::files::name(rom);
            let message = [b"No PS3 game id found in ", name, b"."];
            Error::new(Reason::BadArguments, message.concat())
        })?;
        let folder = disk.join("game").join(path(&number.to_ascii_uppercase()));
        return Ok(folder.join("USRDIR/EBOOT.BIN"));
    }
    if extension == b".iso" || !rom.is_dir() {
        return Ok(rom.into());
    }
    Ok(rom.join("PS3_GAME/USRDIR/EBOOT.BIN"))
}

fn write_files(launch: &Launch, config: &Path, disk: &Path) -> io::Result<()> {
    let file = config.join("config.yml");
    let mut yaml = Yaml::parse(&fs::read(&file).unwrap_or_default());
    configure(launch, &mut yaml);
    let interface = config.join("GuiConfigs/CurrentSettings.ini");
    let mut ini = load(&interface);
    section(&mut ini, "main_window")
        .set_on("confirmationBoxExitGame", false)
        .set_on("infoBoxEnabledInstallPUP", false)
        .set_on("infoBoxEnabledWelcome", false);

    fs::create_dir_all(disk)?;
    write(&file, &yaml.to_text())?;
    write(&config.join("vfs.yml"), &folders(disk).to_text())?;
    let pads = config.join("input_configs/global/Default.yml");
    write(&pads, &rpcs3_pads::configure(launch).to_text())?;
    write(&interface, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    launch.needs_x86_64("RPCS3")?;
    let paths = &launch.paths;
    let home = &paths.configs.join("rpcs3");
    let config = &home.join("rpcs3");
    let saves = &paths.saves.join("ps3");
    let disk = &saves.join("dev_hdd0");
    let game = game(launch, disk)?;
    if !game.exists() {
        let message = [
            b"The PS3 game cannot be found: ",
            bytes(&game),
            b" is missing.",
        ];
        return Err(Error::new(Reason::BadArguments, message.concat()));
    }

    let is_installed = config.join("dev_flash/vsh/etc/version.txt").is_file();
    let folders = [paths.bios, &paths.bios.join("ps3")];
    let mut updates = folders.iter().map(|folder| folder.join("PS3UPDAT.PUP"));
    let update = updates.find(|file| file.is_file());
    if !is_installed && update.is_none() {
        let message = "PS3 firmware missing: copy PS3UPDAT.PUP into the BIOS folder.";
        return Err(Error::new(Reason::Other, message));
    }
    let shared = [home, saves, paths.bios, paths.cache, parent(launch.rom)];
    let mut command = program::command(launch, "rpcs3", &["rpcs3"], &shared)
        .ok_or_else(|| Error::missing("RPCS3", CATALOG_OR_PACKAGE))?;
    write_files(launch, config, disk).map_err(|error| Error::cannot_write("RPCS3", &error))?;

    if let Some(update) = update.filter(|_| !is_installed) {
        // without a window. RPCS3 always stops with an error after it.
        let mut install = command.arguments.clone();
        let options = [b"--headless", &b"--installfw"[..], bytes(&update)];
        install.extend(options.map(<[u8]>::to_vec));
        command.before.push(install);
    }
    command.add([bytes(&game)]);
    if !launch.settings.is_on("rpcs3_gui", false) {
        command.add(["--no-gui"]);
    }
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    command.set_variable("XDG_CACHE_HOME", bytes(paths.cache));
    command.set_variable("LC_ALL", b"C");
    command.is_closed_by_hotkey = true;
    Ok(command)
}
