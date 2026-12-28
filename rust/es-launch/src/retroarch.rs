// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

//! `RetroArch`, that runs the libretro cores. Everything is in its own folder:
//! - `retroarch.cfg`: the keys that ES does not know stay as the player left them;
//! - `retroarch-core-options.cfg`: the options of the cores;
//! - `<system>.cfg` and `<system>/<game>.cfg`: made by the player, `RetroArch` reads them after the first one.
//!
//! The options "retroarch.<key>" and "retroarchcore.<key>" of ES are copied as they are in the first two.

use crate::cores::{self, Core};
use crate::files::{name, parent, write};
use crate::launch::{bytes, path, Command, Error, Launch, Reason, CATALOG_OR_PACKAGE};
use crate::retroarch_config::Config;
use crate::{
    program, retroarch_challenge, retroarch_pads, retroarch_session, retroarch_video, sdl_mapping,
};
use std::env::consts::DLL_SUFFIX;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

/// Where the cores of the distributions are
const CORE_FOLDERS: [&str; 5] = [
    "/usr/lib/libretro",
    "/usr/lib64/libretro",
    "/usr/local/lib/libretro",
    "/usr/lib/x86_64-linux-gnu/libretro",
    "/usr/lib/aarch64-linux-gnu/libretro",
];

/// The first of these folders that has the file
pub fn find_file(name: &[u8], folders: &[&Path]) -> Option<PathBuf> {
    let mut files = folders.iter().map(|folder| folder.join(path(name)));
    files.find(|file| file.is_file())
}

/// The file name of a core
pub fn library(core: &[u8]) -> Vec<u8> {
    let dash = |c: &u8| if *c == b'-' { b'_' } else { *c };
    let name: Vec<u8> = core.iter().map(dash).collect();
    [&name, &b"_libretro"[..], DLL_SUFFIX.as_bytes()].concat()
}

/// The library of the core: in the folders of `ES_LIBRETRO_CORES_DIR`, then in those of ES, of the player and of the
/// distributions
pub fn find_core(
    variable: fn(&str) -> Option<Vec<u8>>,
    cores: &Path,
    library: &[u8],
) -> Option<PathBuf> {
    let chosen = variable("ES_LIBRETRO_CORES_DIR").unwrap_or_default();
    let chosen = chosen.split(|c| *c == program::PATH_SEPARATOR).map(path);
    let config = variable("XDG_CONFIG_HOME").filter(|folder| folder.starts_with(b"/"));
    let config = config.map(|folder| path(&folder).into());
    let config = config.or_else(|| Some(path(&variable("HOME")?).join(".config")));
    let own = config.map(|folder: PathBuf| folder.join("retroarch/cores"));

    let folders = chosen
        .chain([cores])
        .filter(|folder| !folder.as_os_str().is_empty());
    let folders = folders
        .chain(own.as_deref())
        .chain(CORE_FOLDERS.map(Path::new));
    find_file(library, &folders.collect::<Vec<_>>())
}

fn set_paths(launch: &Launch, config: &mut Config, cores: &Path) {
    let paths = &launch.paths;
    let folder = paths.configs.join("retroarch");
    let saves = paths.saves.join(path(launch.system_name));
    let cache = paths.cache.join("retroarch");
    for folder in [&saves, paths.screenshots, &cache] {
        // without them, RetroArch says it by itself
        let _ = fs::create_dir_all(folder);
    }
    for (key, value) in [
        (
            "core_options_path",
            &*folder.join("retroarch-core-options.cfg"),
        ),
        ("system_directory", paths.bios),
        ("savefile_directory", &saves),
        ("savestate_directory", &saves),
        ("screenshot_directory", paths.screenshots),
        ("cache_directory", &cache),
        ("libretro_directory", cores),
    ] {
        config.set(key, bytes(value));
    }
    // what describes the cores: ES has it for all those that it installs
    let info = paths.cores.join("info");
    let has_cores = !paths.cores.as_os_str().is_empty();
    let info = [
        (has_cores, &*info),
        (true, Path::new("/usr/share/libretro/info")),
    ];
    let mut info = info
        .iter()
        .filter(|(is_usable, folder)| *is_usable && folder.is_dir());
    if let Some((_, folder)) = info.next() {
        config.set("libretro_info_path", bytes(folder));
    }
    // not in a folder that has the name of the core: ES would not find them
    for key in [
        "sort_savefiles_enable",
        "sort_savestates_enable",
        "sort_savefiles_by_content_enable",
        "sort_savestates_by_content_enable",
    ] {
        config.set_on(key, false);
    }
}

fn load(file: &Path) -> Config {
    Config::parse(&fs::read(file).unwrap_or_default())
}

fn write_files(launch: &Launch, core: &Core, cores: &Path, files: [&Path; 2]) -> io::Result<()> {
    let settings = &launch.settings;
    let [mut config, mut options] = files.map(load);
    set_paths(launch, &mut config, cores);
    retroarch_video::configure(launch, core, &mut config);
    retroarch_video::set_decoration(launch, &mut config);
    retroarch_pads::configure(launch, core, &mut config);
    retroarch_session::configure(launch, &mut config);
    (core.config)(launch, &mut config);
    core.set_options(launch, &mut options);
    for (config, start) in [
        (&mut config, "retroarch."),
        (&mut options, "retroarchcore."),
    ] {
        for (key, value) in settings.starting_with(start) {
            config.set(key, value);
        }
    }
    write(files[0], &config.to_text())?;
    write(files[1], &options.to_text())
}

/// The files of the player for the system and for the game, those that are there
fn own_files(launch: &Launch, folder: &Path) -> Vec<PathBuf> {
    let system = launch.system_name;
    let file = |name: &[u8]| path(&[name, b".cfg"].concat()).to_path_buf();
    let of_game = folder.join(path(system)).join(file(name(launch.rom)));
    let files = [folder.join(file(system)), of_game];
    files.into_iter().filter(|file| file.is_file()).collect()
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    if launch.core.is_empty() {
        let message = "No libretro core is selected for this game.";
        return Err(Error::new(Reason::InvalidConfiguration, message));
    }
    let library = library(launch.core);
    let file =
        find_core(launch.system.variable, launch.paths.cores, &library).ok_or_else(|| {
            let start = b"The libretro core \"";
            let message = [
                start,
                launch.core,
                b"\" is not installed (",
                &library,
                b").",
            ];
            Error::new(Reason::CoreMissing, message.concat())
        })?;

    let paths = &launch.paths;
    let folder = &paths.configs.join("retroarch");
    let mut shared = vec![
        folder,
        paths.saves,
        paths.bios,
        paths.screenshots,
        paths.cache,
        parent(&file),
        parent(launch.rom),
    ];
    for folders in [&paths.filters, &paths.shaders, &paths.decorations] {
        shared.extend(folders);
    }
    let mut command = program::command(launch, "retroarch", &["retroarch"], &shared)
        .ok_or_else(|| Error::missing("RetroArch", CATALOG_OR_PACKAGE))?;

    let core = cores::find(launch.core);
    let config = folder.join("retroarch.cfg");
    let options = folder.join("retroarch-core-options.cfg");
    write_files(launch, core, parent(&file), [&config, &options])
        .map_err(|error| Error::cannot_write("RetroArch", &error))?;

    let lines = sdl_mapping::lines(&launch.pads);
    if cfg!(windows) && !lines.is_empty() {
        command.set_variable("SDL_GAMECONTROLLERCONFIG", &lines);
    }
    command.add([b"-L", bytes(&file), b"--config", bytes(&config)]);
    let mut added = own_files(launch, folder);
    if let Some(challenge) = &launch.challenge {
        // the last one, so that nothing changes it
        let file = retroarch_challenge::write_files(launch, core, challenge)
            .map_err(|error| Error::cannot_write("challenge", &error))?;
        added.push(file);
    }
    if !added.is_empty() {
        let added: Vec<_> = added.iter().map(|file| bytes(file)).collect();
        command.add([b"--appendconfig", &added.join(&b'|')[..]]);
    }
    if let Some(shader) = retroarch_video::shader(launch, core) {
        command.add([b"--set-shader", bytes(&shader)]);
    }
    retroarch_session::add_arguments(launch, &mut command);
    command.add((core.arguments)(launch));
    let game = (core.game)(launch);
    if !game.as_os_str().is_empty() {
        command.add([bytes(&game)]);
    }
    Ok(command)
}
