// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

//! The BIOS of `DuckStation`, one for each region of the console.

use crate::config::section;
use crate::files::list;
use crate::launch::{bytes, Error, Launch, Reason};
use es_utils::ini::Ini;
use std::ffi::OsStr;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// The best ones first
const REGIONS: [(&str, &[&str]); 3] = [
    (
        "PathNTSCU",
        &[
            "scph101.bin",
            "scph1001.bin",
            "scph5501.bin",
            "scph7001.bin",
            "scph7501.bin",
        ],
    ),
    (
        "PathPAL",
        &[
            "scph1002.bin",
            "scph5502.bin",
            "scph5552.bin",
            "scph7002.bin",
            "scph7502.bin",
            "scph9002.bin",
            "scph102a.bin",
            "scph102b.bin",
        ],
    ),
    (
        "PathNTSCJ",
        &[
            "scph100.bin",
            "scph1000.bin",
            "scph3000.bin",
            "scph3500.bin",
            "scph5500.bin",
            "scph7000.bin",
            "scph7003.bin",
        ],
    ),
];

/// Those that start the games of all the regions
const UNIVERSAL: &[&str] = &["psxonpsp660.bin", "ps1_rom.bin"];

/// The name of the BIOS of each region, whatever the case of its letters. Nothing when there is none at all.
fn find(folder: &Path) -> Option<[Option<Vec<u8>>; 3]> {
    let files: Vec<_> = list(folder)
        .filter(|file| file.is_file())
        .filter_map(|file| file.file_name().map(OsStr::to_owned))
        .collect();
    let first = |names: &[&str]| {
        let mut found = names.iter().filter_map(|name| {
            let mut files = files.iter();
            files.find(|file| file.eq_ignore_ascii_case(name))
        });
        found.next().map(|file| file.as_bytes().to_vec())
    };
    let universal = first(UNIVERSAL);
    let bios = REGIONS.map(|(_, names)| universal.clone().or_else(|| first(names)));
    bios.iter().any(Option::is_some).then_some(bios)
}

pub fn configure(launch: &Launch, ini: &mut Ini) -> Result<(), Error> {
    let settings = &launch.settings;
    let usual = launch.paths.bios;
    let folders = [usual, &usual.join("psx")];
    let mut found = folders
        .iter()
        .filter_map(|folder| Some((folder, find(folder)?)));
    let (folder, bios) = found.next().ok_or_else(|| {
        let message = [
            b"No PlayStation BIOS found in ",
            bytes(usual),
            b" (scph1001.bin, scph5501.bin...).",
        ];
        Error::new(Reason::Other, message.concat())
    })?;

    let is_fast = settings.text("duckstation_PatchFastBoot", "false");
    let mut keys = section(ini, "BIOS");
    keys.set("SearchDirectory", bytes(folder))
        .set("PatchFastBoot", is_fast);
    for ((key, _), name) in REGIONS.iter().zip(bios) {
        match name {
            Some(name) => keys.set(key, name),
            None => keys.remove(key), // it could be that of another folder
        };
    }
    if let Some(speed) = settings.get("duckstation_cd_speed") {
        section(ini, "CDROM")
            .set("ReadSpeedup", speed)
            .set("SeekSpeedup", speed);
    }
    Ok(())
}
