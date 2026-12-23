// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.xemu), Copyright (c) 2026 The Batocera Team.

//! xemu, for the Xbox. It needs the boot ROM and the flash ROM of the console, and an image of its hard disk: ES copies
//! the one of the BIOS folder when the player has none.
//!
//! The language is in the EEPROM, that xemu creates the first time: it is set before the game, and after it as well
//! for the next one.

use crate::config::section;
use crate::files::{parent, write};
use crate::launch::{bytes, path, Command, Error, Launch, Reason, CATALOG_OR_PACKAGE};
use crate::program;
use es_utils::ini::Ini;
use es_utils::xbox;
use std::fs;
use std::io::{self, ErrorKind};
use std::path::Path;

const BOOT_ROM: &str = "mcpx_1.0.bin";
const FLASH_ROM: &str = "Complex_4627.bin";
const HARD_DISK: &str = "xbox_hdd.qcow2";
const EEPROM: &str = "xemu_eeprom.bin";

/// The name of a file of the BIOS folder, never a path
fn flash_rom<'a>(launch: &Launch<'a>) -> &'a Path {
    let name = launch.settings.text("xemu_bios", FLASH_ROM);
    let is_path = matches!(name, b"." | b"..") || name.iter().any(|c| b"/\\".contains(c));
    path(if is_path { FLASH_ROM.as_bytes() } else { name })
}

/// The image has its name once it is complete: a full disk cannot leave a part of it, that would be used later
fn copy_disk(from: &Path, to: &Path) -> io::Result<()> {
    fs::create_dir_all(parent(to))?;
    if to.symlink_metadata().is_ok() {
        return Err(ErrorKind::AlreadyExists.into()); // a link to a disk that is not there
    }
    let part = &to.with_extension("qcow2.tmp");
    let result = fs::copy(from, part).and_then(|_| fs::rename(part, to));
    if result.is_err() {
        let _ = fs::remove_file(part);
    }
    result
}

fn configure(launch: &Launch, saves: &Path, ini: &mut Ini) {
    let settings = &launch.settings;
    let on = |key, usual| settings.is_on(key, usual);
    let bios = launch.paths.bios;

    section(ini, "general")
        .set("show_welcome", "false")
        .set_on("skip_boot_anim", on("xemu_bootanim", false))
        .set_text("screenshot_dir", bytes(launch.paths.screenshots));
    section(ini, "sys").set_text("mem_limit", settings.text("xemu_memory", "64"));
    section(ini, "sys.files")
        .set_text("bootrom_path", bytes(&bios.join(BOOT_ROM)))
        .set_text("flashrom_path", bytes(&bios.join(flash_rom(launch))))
        .set_text("hdd_path", bytes(&saves.join(HARD_DISK)))
        .set_text("eeprom_path", bytes(&saves.join(EEPROM)))
        .set_text("dvd_path", bytes(launch.rom));
    section(ini, "audio").set_on("use_dsp", on("xemu_use_dsp", false));

    section(ini, "display")
        .set_text("renderer", settings.text("xemu_api", "VULKAN"))
        .set_text("filtering", settings.text("xemu_filtering", "linear"));
    section(ini, "display.quality").set("surface_scale", settings.text("xemu_render", "1"));
    let is_exclusive = on("xemu_fullscreen_exclusive", false);
    let mut window = section(ini, "display.window");
    window
        .set("fullscreen_on_startup", "true")
        .set_on("fullscreen_exclusive", is_exclusive);
    let [width, height] = launch.screen;
    if width > 0 && height > 0 {
        window.set_text("startup_size", format!("{width}x{height}"));
    }
    window.set_on("vsync", on("xemu_vsync", true));
    section(ini, "display.ui")
        .set_on("show_menubar", on("xemu_show_menubar", false))
        .set_text("fit", settings.text("xemu_scaling", "scale"))
        .set_text("aspect_ratio", settings.text("xemu_aspect", "auto"));

    let mut ports = section(ini, "input.bindings");
    let names = ["port1", "port2", "port3", "port4"];
    for name in names {
        ports.remove(name);
    }
    for (name, pad) in names.iter().zip(&launch.pads) {
        ports.set_text(name, pad.guid);
    }

    // https://github.com/xemu-project/xemu/blob/master/config_spec.yml
    let network = settings.get("xemu_networktype");
    let mut net = section(ini, "net");
    net.set_on("enable", network.is_some());
    if let Some(network) = network {
        net.set_text("backend", network);
    }
    for (key, option) in [
        ("remote_addr", "xemu_udpremote"),
        ("bind_addr", "xemu_udpbind"),
    ] {
        if let Some(address) = settings.get(option) {
            section(ini, "net.udp").set_text(key, address);
        }
    }
}

fn write_files(launch: &Launch, saves: &Path, file: &Path) -> io::Result<()> {
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    configure(launch, saves, &mut ini);
    fs::create_dir_all(launch.paths.screenshots)?;
    write(file, &ini.to_text())
}

/// Sets the language that the player chose. Without a file, or for an unknown language, nothing changes.
fn set_language(launch: &Launch) {
    let file = launch.paths.saves.join("xbox").join(EEPROM);
    let _ = xbox::set_language(&file, launch.settings.text("xemu_language", "auto"));
}

/// The messages have the bytes of the paths, even when they are not UTF-8
fn missing_file(pieces: &[&[u8]]) -> Error {
    Error::new(Reason::Other, pieces.concat())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    launch.needs_x86_64("xemu")?;
    let bios = launch.paths.bios;
    for file in [Path::new(BOOT_ROM), flash_rom(launch)] {
        if !bios.join(file).is_file() {
            return Err(missing_file(&[
                b"The Xbox BIOS file ",
                bytes(file),
                b" is missing from ",
                bytes(bios),
                b".",
            ]));
        }
    }

    let home = &launch.paths.configs.join("xemu");
    let saves = &launch.paths.saves.join("xbox");
    let screenshots = launch.paths.screenshots;
    let shared = [home, saves, bios, screenshots, parent(launch.rom)];
    let mut command = program::command(launch, "xemu", &["xemu"], &shared)
        .ok_or_else(|| Error::missing("xemu", CATALOG_OR_PACKAGE))?;

    let (blank, disk) = (&bios.join(HARD_DISK), &saves.join(HARD_DISK));
    if !disk.is_file() {
        if !blank.is_file() {
            return Err(missing_file(&[
                b"The Xbox hard disk image ",
                HARD_DISK.as_bytes(),
                b" is missing: put one in ",
                bytes(bios),
                b".",
            ]));
        }
        copy_disk(blank, disk).map_err(|error| {
            let to = disk.display();
            let message = format!("Cannot copy the Xbox hard disk image to {to}: {error}");
            Error::new(Reason::InvalidConfiguration, message)
        })?;
    }
    set_language(launch);
    let file = &home.join("xemu.toml");
    write_files(launch, saves, file).map_err(|error| Error::cannot_write("xemu", &error))?;

    command.add([b"-config_path", bytes(file)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    command.set_variable("LC_NUMERIC", b"C");
    command.is_closed_by_hotkey = true;
    Ok(command)
}

pub fn finish(launch: &Launch) {
    set_language(launch);
}
