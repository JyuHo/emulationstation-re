//! The shortcuts in the folder of the games that open an installed emulator's own interface, with the settings and
//! saves that ES uses for its games. ES writes one when it installs an emulator and removes it when it uninstalls it.

use crate::catalog::is_safe_id;
use crate::disk::to_path;
use crate::os::{self, OsStrExt};
use crate::path::{combine, parent};
use crate::replace::{replace, Kind as ReplaceKind};
use std::fs;

const MARK: &[u8] = b"EmulationStation-RE emulator shortcut: ";
const OLD_LAUNCHER: &[u8] = b"exec \"$(dirname \"$0\")/es-config-launch\" ";

/// Where the files of ES are
pub struct Places<'a> {
    /// The folder of the games (`Paths::getRomsPath()`). The shortcuts go in its `emulators` folder.
    pub games: &'a [u8],
    /// `Paths::getConfigPath() + "/emulators"`
    pub configs: &'a [u8],
    pub saves: &'a [u8],
    pub cache: &'a [u8],
    pub bios: &'a [u8],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Kind {
    Unix,
    Windows,
}

impl Kind {
    fn current() -> Self {
        if cfg!(windows) {
            Self::Windows
        } else {
            Self::Unix
        }
    }

    fn extension(self) -> &'static [u8] {
        match self {
            Self::Unix => b"sh",
            Self::Windows => b"cmd",
        }
    }
}

/// What a shortcut runs on Windows
struct Plan {
    program: Vec<u8>,
    folder: Option<Vec<u8>>,
    arguments: Vec<Vec<u8>>,
    environment: Vec<(Vec<u8>, Vec<u8>)>,
    /// Folders made when the shortcut is written, before the emulator creates its files
    folders: Vec<Vec<u8>>,
    /// The copy that Redream runs from: it reads its configuration beside its program
    copy: Option<(Vec<u8>, Vec<u8>)>,
    /// For `RetroArch`: without its configuration file yet, it is started without `--config`
    without_config: Option<Vec<Vec<u8>>>,
}

impl Plan {
    fn new(command: &[&[u8]]) -> Option<Self> {
        let program = command.first()?.to_vec();
        if program.is_empty() {
            return None;
        }
        Some(Self {
            folder: Some(parent(&program).to_vec()),
            program,
            arguments: command.iter().skip(1).map(|word| word.to_vec()).collect(),
            environment: Vec::new(),
            folders: Vec::new(),
            copy: None,
            without_config: None,
        })
    }
}

/// The name of the shortcut: the one of the emulator, with `-` in the place of the spaces, as the default shortcuts
fn shortcut_name(id: &[u8], name: &[u8]) -> Vec<u8> {
    let source = if name.is_empty() { id } else { name };
    let mut out = Vec::new();
    for &byte in source {
        match byte {
            b' ' | b'\t' => out.push(b'-'),
            b'<' | b'>' | b':' | b'"' | b'/' | b'\\' | b'|' | b'?' | b'*' | 0..=31 | 127 => {}
            _ => out.push(byte),
        }
    }
    while matches!(out.last(), Some(b' ' | b'.')) {
        out.pop();
    }
    if out.is_empty() || out == b"." || out == b".." {
        id.to_vec()
    } else {
        out
    }
}

fn shortcut_folder(places: &Places) -> Vec<u8> {
    combine(places.games, b"emulators")
}

fn marker_line(id: &[u8]) -> Vec<u8> {
    [MARK, id].concat()
}

fn lines(content: &[u8]) -> impl Iterator<Item = &[u8]> {
    content
        .split(|&byte| byte == b'\n')
        .map(|line| line.strip_suffix(b"\r").unwrap_or(line))
}

fn has_marker(content: &[u8], id: &[u8]) -> bool {
    let needle = marker_line(id);
    lines(content).any(|line| {
        line == needle
            || line
                .strip_prefix(b"# ")
                .or_else(|| line.strip_prefix(b"rem "))
                .is_some_and(|text| text == needle)
    })
}

/// The launcher scripts that ES shipped before it wrote the shortcuts itself
fn is_old_launcher(content: &[u8], id: &[u8]) -> bool {
    let expected = [OLD_LAUNCHER, id].concat();
    lines(content).any(|line| line == expected)
}

fn unix_shortcut(id: &[u8]) -> Vec<u8> {
    let mut out = b"#!/usr/bin/env bash\n# ".to_vec();
    out.extend(marker_line(id));
    out.extend(b"\nexec \"$(dirname \"$0\")/es-config-launch\" ");
    out.extend(id);
    out.push(b'\n');
    out
}

fn windows_path(path: &[u8]) -> Vec<u8> {
    path.iter()
        .map(|&byte| if byte == b'/' { b'\\' } else { byte })
        .collect()
}

/// A path or an argument of a batch file, in quotes. `%` is doubled because the command interpreter expands it
fn batch_quote(text: &[u8]) -> Vec<u8> {
    let mut out = b"\"".to_vec();
    for &byte in text {
        if byte == b'%' {
            out.push(b'%');
        }
        out.push(byte);
    }
    out.push(b'"');
    out
}

fn batch_argument(argument: &[u8]) -> Vec<u8> {
    batch_quote(&windows_path(argument))
}

fn batch_set(name: &[u8], value: &[u8]) -> Vec<u8> {
    let mut text = name.to_vec();
    text.push(b'=');
    text.extend(windows_path(value));
    let mut line = b"set ".to_vec();
    line.extend(batch_quote(&text));
    line
}

fn windows_plan(id: &[u8], command: &[&[u8]], places: &Places) -> Option<Plan> {
    let mut plan = Plan::new(command)?;
    let config = combine(places.configs, id);
    let add_env = |plan: &mut Plan, name: &[u8], value: Vec<u8>| {
        plan.environment.push((name.to_vec(), value));
    };
    match id {
        b"azahar" => {
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            add_env(&mut plan, b"XDG_DATA_HOME", combine(places.saves, b"3ds"));
            add_env(&mut plan, b"XDG_CACHE_HOME", places.cache.to_vec());
        }
        b"cemu" => {
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            add_env(&mut plan, b"XDG_DATA_HOME", combine(places.saves, b"wiiu"));
            add_env(&mut plan, b"XDG_CACHE_HOME", places.cache.to_vec());
        }
        b"dolphin" => {
            plan.folders.push(config.clone());
            plan.arguments.push(b"-u".to_vec());
            plan.arguments.push(config);
        }
        b"duckstation" => add_env(&mut plan, b"XDG_CONFIG_HOME", config),
        b"eden" => {
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            add_env(
                &mut plan,
                b"XDG_DATA_HOME",
                combine(places.saves, b"switch"),
            );
            add_env(&mut plan, b"XDG_CACHE_HOME", places.cache.to_vec());
        }
        b"fritchii" => {
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            add_env(
                &mut plan,
                b"XDG_DATA_HOME",
                combine(places.saves, b"switch2"),
            );
            add_env(&mut plan, b"XDG_CACHE_HOME", places.cache.to_vec());
        }
        b"flycast" => {
            plan.folders.push(config.clone());
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            add_env(
                &mut plan,
                b"XDG_DATA_HOME",
                combine(places.saves, b"dreamcast"),
            );
            add_env(&mut plan, b"FLYCAST_BIOS_PATH", places.bios.to_vec());
        }
        b"melonds" => {
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            add_env(&mut plan, b"XDG_DATA_HOME", combine(places.saves, b"nds"));
        }
        b"pcsx2" => add_env(&mut plan, b"XDG_CONFIG_HOME", config),
        b"ppsspp" => {
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            if let Some(folder) = plan.folder.clone() {
                plan.folders.push(combine(&folder, b"memstick"));
            }
        }
        b"retroarch" => {
            plan.folders.push(config.clone());
            add_env(&mut plan, b"XDG_CONFIG_HOME", config.clone());
            let file = combine(&config, b"retroarch.cfg");
            plan.arguments.push(b"--config".to_vec());
            plan.arguments.push(file);
            plan.without_config = Some(Vec::new());
        }
        b"rpcs3" => {
            plan.folders.push(config.clone());
            add_env(&mut plan, b"XDG_CONFIG_HOME", config);
            add_env(&mut plan, b"XDG_CACHE_HOME", places.cache.to_vec());
            add_env(&mut plan, b"LC_ALL", b"C".to_vec());
        }
        b"xbased" => {
            add_env(&mut plan, b"XDG_DATA_HOME", config);
            let disk = combine(&combine(places.saves, b"xbox"), b"xbased");
            plan.folders.push(disk.clone());
            let mut argument = b"hdd=".to_vec();
            argument.extend(disk);
            plan.arguments.push(argument);
        }
        b"xemu" => {
            plan.folders.push(config.clone());
            add_env(&mut plan, b"XDG_CONFIG_HOME", config.clone());
            add_env(&mut plan, b"LC_NUMERIC", b"C".to_vec());
            plan.arguments.push(b"-config_path".to_vec());
            plan.arguments.push(combine(&config, b"xemu.toml"));
        }
        b"xenia-edge" => add_env(&mut plan, b"XDG_DATA_HOME", config),
        b"shadps4" => {
            plan.folders.push(config.clone());
            add_env(&mut plan, b"XDG_DATA_HOME", config);
        }
        b"scummvm" => {
            plan.folders.push(config.clone());
            let saves = combine(places.saves, b"scummvm");
            let extra = combine(&combine(places.bios, b"scummvm"), b"extra");
            plan.folders.push(saves.clone());
            plan.folders.push(extra.clone());
            for (option, value) in [
                (&b"--config="[..], combine(&config, b"scummvm.ini")),
                (&b"--savepath="[..], saves),
                (&b"--extrapath="[..], extra),
            ] {
                let mut argument = option.to_vec();
                argument.extend(value);
                plan.arguments.push(argument);
            }
        }
        b"hatari" => {
            plan.folders.push(config.clone());
            plan.arguments.push(b"--configfile".to_vec());
            plan.arguments.push(combine(&config, b"hatari.cfg"));
        }
        b"vice" => {
            plan.folders.push(config.clone());
            plan.arguments.push(b"-config".to_vec());
            plan.arguments.push(combine(&config, b"vicerc"));
        }
        b"ymir" => {
            plan.folders.push(config.clone());
            plan.arguments.push(b"-p".to_vec());
            plan.arguments.push(config);
        }
        b"mupen64plus" => {
            plan.folders.push(config.clone());
            plan.arguments.push(b"--configdir".to_vec());
            plan.arguments.push(config.clone());
            plan.arguments.push(b"--datadir".to_vec());
            plan.arguments.push(config);
        }
        b"openmsx" => {
            plan.folders.push(config.clone());
            add_env(&mut plan, b"OPENMSX_HOME", config);
        }
        b"supermodel" => {
            plan.folders.push(config.clone());
            plan.folder = Some(config);
        }
        b"redream" => {
            plan.folders.push(config.clone());
            let copy = combine(&config, b"redream.exe");
            plan.copy = Some((plan.program.clone(), copy.clone()));
            plan.program = copy;
            plan.folder = Some(config);
        }
        _ => {}
    }
    Some(plan)
}

fn windows_run(program: &[u8], arguments: &[Vec<u8>]) -> Vec<u8> {
    let mut line = batch_quote(&windows_path(program));
    for argument in arguments {
        line.push(b' ');
        line.extend(batch_argument(argument));
    }
    line
}

fn windows_shortcut(id: &[u8], command: &[&[u8]], places: &Places) -> Option<Vec<u8>> {
    let plan = windows_plan(id, command, places)?;
    let mut lines: Vec<Vec<u8>> = vec![
        b"@echo off".to_vec(),
        b"chcp 65001 >nul 2>nul".to_vec(),
        [b"rem ".as_slice(), &marker_line(id)].concat(),
    ];
    for (name, value) in &plan.environment {
        lines.push(batch_set(name, value));
    }
    if let Some(folder) = &plan.folder {
        let mut line = b"cd /d ".to_vec();
        line.extend(batch_quote(&windows_path(folder)));
        lines.push(line);
    }
    if let Some((from, to)) = &plan.copy {
        let mut line = b"copy /y ".to_vec();
        line.extend(batch_quote(&windows_path(from)));
        line.push(b' ');
        line.extend(batch_quote(&windows_path(to)));
        line.extend(b" >nul 2>nul");
        lines.push(line);
    }
    if let Some(without) = &plan.without_config {
        let file = plan
            .arguments
            .iter()
            .rev()
            .find(|argument| argument.ends_with(b".cfg"))
            .cloned();
        if let Some(file) = file {
            let mut test = b"if exist ".to_vec();
            test.extend(batch_quote(&windows_path(&file)));
            test.extend(b" goto es_configured");
            lines.push(test);
            lines.push(windows_run(&plan.program, without));
            lines.push(b"goto es_end".to_vec());
            lines.push(b":es_configured".to_vec());
            lines.push(windows_run(&plan.program, &plan.arguments));
            lines.push(b":es_end".to_vec());
            let mut out = lines.join(&b"\r\n"[..]);
            out.extend(b"\r\n");
            return Some(out);
        }
    }
    lines.push(windows_run(&plan.program, &plan.arguments));
    let mut out = lines.join(&b"\r\n"[..]);
    out.extend(b"\r\n");
    Some(out)
}

fn shortcut_content(kind: Kind, id: &[u8], command: &[&[u8]], places: &Places) -> Option<Vec<u8>> {
    match kind {
        Kind::Unix => Some(unix_shortcut(id)),
        Kind::Windows => windows_shortcut(id, command, places),
    }
}

fn shortcut_path(kind: Kind, id: &[u8], name: &[u8], places: &Places) -> Vec<u8> {
    let mut file = shortcut_name(id, name);
    file.push(b'.');
    file.extend(kind.extension());
    combine(&shortcut_folder(places), &file)
}

fn install_as(
    kind: Kind,
    id: &[u8],
    name: &[u8],
    command: &[&[u8]],
    places: &Places,
) -> Result<(), String> {
    if !is_safe_id(id) {
        return Err("bad id".into());
    }
    let content = shortcut_content(kind, id, command, places)
        .ok_or_else(|| "the emulator has no program".to_string())?;
    let folder = shortcut_folder(places);
    fs::create_dir_all(to_path(&folder))
        .map_err(|error| format!("cannot create {folder:?}: {error}"))?;

    if kind == Kind::Windows {
        let plan = windows_plan(id, command, places)
            .ok_or_else(|| "the emulator has no program".to_string())?;
        for directory in &plan.folders {
            fs::create_dir_all(to_path(directory))
                .map_err(|error| format!("cannot create {directory:?}: {error}"))?;
        }
    }

    let target = shortcut_path(kind, id, name, places);
    let target_path = to_path(&target);
    if let Ok(existing) = fs::read(target_path) {
        let ours =
            has_marker(&existing, id) || (kind == Kind::Unix && is_old_launcher(&existing, id));
        if !ours {
            // a shortcut of the player stays as it is
            return Ok(());
        }
    } else if target_path.exists() {
        return Err(format!("cannot write {target:?}"));
    }

    replace(target_path, &content, ReplaceKind::Usual)
        .map_err(|error| format!("cannot write {target:?}: {error}"))?;
    if kind == Kind::Unix {
        os::make_executable(target_path)
            .map_err(|error| format!("cannot set rights of {target:?}: {error}"))?;
    }
    Ok(())
}

/// Writes the shortcut of an installed emulator in the `emulators` folder of the games. `command` is how ES starts it.
pub fn install(id: &[u8], name: &[u8], command: &[&[u8]], places: &Places) -> Result<(), String> {
    install_as(Kind::current(), id, name, command, places)
}

fn remove_as(kind: Kind, id: &[u8], games: &[u8]) -> Result<(), String> {
    if !is_safe_id(id) {
        return Err("bad id".into());
    }
    let folder = combine(games, b"emulators");
    let entries = match fs::read_dir(to_path(&folder)) {
        Ok(entries) => entries,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(()),
        Err(error) => return Err(format!("cannot read {folder:?}: {error}")),
    };
    let extension = [&b"."[..], kind.extension()].concat();
    for entry in entries.flatten() {
        let path = entry.path();
        let name = entry.file_name();
        if !name.as_bytes().ends_with(&extension) {
            continue;
        }
        let content = fs::read(&path).unwrap_or_default();
        if has_marker(&content, id) || (kind == Kind::Unix && is_old_launcher(&content, id)) {
            os::remove_file(&path)
                .map_err(|error| format!("cannot remove {}: {error}", path.display()))?;
        }
    }
    Ok(())
}

/// Removes the shortcut of an emulator that ES uninstalls. A file of the player is kept.
pub fn remove(id: &[u8], games: &[u8]) -> Result<(), String> {
    remove_as(Kind::current(), id, games)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::path::{Path, PathBuf};

    fn folder(name: &str) -> PathBuf {
        let folder =
            std::env::temp_dir().join(format!("es-shortcut-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(&folder).unwrap();
        folder
    }

    fn text(bytes: Vec<u8>) -> String {
        String::from_utf8(bytes).unwrap()
    }

    fn places() -> Places<'static> {
        Places {
            games: b"C:/ES-RE/library/roms",
            configs: b"C:/ES-RE/config/emulators",
            saves: b"C:/ES-RE/library/saves",
            cache: b"C:/ES-RE/config/cache",
            bios: b"C:/ES-RE/library/bios",
        }
    }

    #[test]
    fn a_windows_shortcut_opens_the_emulator() {
        let script = text(
            shortcut_content(
                Kind::Windows,
                b"cemu",
                &[b"C:/ES-RE/emulators/standalone/cemu/Cemu.exe"],
                &places(),
            )
            .unwrap(),
        );
        assert!(script.contains("rem EmulationStation-RE emulator shortcut: cemu\r\n"));
        assert!(script.contains("cd /d \"C:\\ES-RE\\emulators\\standalone\\cemu\"\r\n"));
        assert!(script.contains("\"C:\\ES-RE\\emulators\\standalone\\cemu\\Cemu.exe\"\r\n"));
        assert!(script.contains("set \"XDG_CONFIG_HOME=C:\\ES-RE\\config\\emulators\\cemu\"\r\n"));
    }

    #[test]
    fn the_configuration_options_follow_the_launcher() {
        let dolphin = text(
            shortcut_content(
                Kind::Windows,
                b"dolphin",
                &[b"C:/ES-RE/emulators/standalone/dolphin/Dolphin.exe"],
                &places(),
            )
            .unwrap(),
        );
        assert!(dolphin.contains(
            "\"C:\\ES-RE\\emulators\\standalone\\dolphin\\Dolphin.exe\" \"-u\" \"C:\\ES-RE\\config\\emulators\\dolphin\""
        ));
        assert!(dolphin.contains("C:\\ES-RE\\config\\emulators\\dolphin"));

        let retroarch = text(
            shortcut_content(
                Kind::Windows,
                b"retroarch",
                &[b"C:/ES-RE/emulators/standalone/retroarch/retroarch.exe"],
                &places(),
            )
            .unwrap(),
        );
        assert!(retroarch.contains("if exist \"C:\\ES-RE\\config\\emulators\\retroarch\\retroarch.cfg\" goto es_configured"));
        assert!(retroarch
            .contains("\"C:\\ES-RE\\emulators\\standalone\\retroarch\\retroarch.exe\"\r\n"));
        assert!(retroarch.contains("\"C:\\ES-RE\\emulators\\standalone\\retroarch\\retroarch.exe\" \"--config\" \"C:\\ES-RE\\config\\emulators\\retroarch\\retroarch.cfg\""));

        let xemu = text(
            shortcut_content(
                Kind::Windows,
                b"xemu",
                &[b"C:/ES-RE/emulators/standalone/xemu/xemu.exe"],
                &places(),
            )
            .unwrap(),
        );
        assert!(xemu.contains(
            "\"C:\\ES-RE\\emulators\\standalone\\xemu\\xemu.exe\" \"-config_path\" \"C:\\ES-RE\\config\\emulators\\xemu\\xemu.toml\""
        ));
        assert!(xemu.contains("set \"LC_NUMERIC=C\""));

        let redream = text(
            shortcut_content(
                Kind::Windows,
                b"redream",
                &[b"C:/ES-RE/emulators/standalone/redream/redream.exe"],
                &places(),
            )
            .unwrap(),
        );
        assert!(redream.contains("copy /y \"C:\\ES-RE\\emulators\\standalone\\redream\\redream.exe\" \"C:\\ES-RE\\config\\emulators\\redream\\redream.exe\""));
        assert!(redream.contains("\"C:\\ES-RE\\config\\emulators\\redream\\redream.exe\""));
    }

    #[test]
    fn the_name_of_the_shortcut_is_safe() {
        assert_eq!(shortcut_name(b"dolphin", b"Dolphin"), b"Dolphin");
        assert_eq!(shortcut_name(b"xenia-edge", b"Xenia Edge"), b"Xenia-Edge");
        assert_eq!(
            shortcut_name(b"dosbox_staging", b"DOSBox Staging"),
            b"DOSBox-Staging"
        );
        assert_eq!(shortcut_name(b"bad/id", b"a/b:c*?"), b"abc");
        assert_eq!(shortcut_name(b"id", b".."), b"id");
        assert_eq!(shortcut_name(b"id", b""), b"id");
    }

    #[test]
    fn writes_and_removes_a_shortcut() {
        let root = folder("write");
        let roms = root.join("roms");
        let configs = root.join("configs");
        let saves = root.join("saves");
        let cache = root.join("cache");
        let bios = root.join("bios");
        let bytes = |path: &Path| crate::os::path_bytes(path).into_owned();
        let [roms, configs, saves, cache, bios] =
            [&roms, &configs, &saves, &cache, &bios].map(|path| bytes(path));
        let places = Places {
            games: &roms,
            configs: &configs,
            saves: &saves,
            cache: &cache,
            bios: &bios,
        };
        for kind in [Kind::Unix, Kind::Windows] {
            let command = [&b"C:/ES-RE/emulators/standalone/cemu/Cemu.exe"[..]];
            install_as(kind, b"cemu", b"Cemu", &command, &places).unwrap();
            let file = root
                .join("roms/emulators")
                .join(["Cemu.", std::str::from_utf8(kind.extension()).unwrap()].concat());
            let content = fs::read(&file).unwrap();
            assert!(has_marker(&content, b"cemu"));
            if kind == Kind::Unix {
                assert!(content.starts_with(b"#!/usr/bin/env bash\n"));
                #[cfg(unix)]
                {
                    use std::os::unix::fs::PermissionsExt;
                    assert_eq!(
                        fs::metadata(&file).unwrap().permissions().mode() & 0o111,
                        0o111
                    );
                }
            }
            remove_as(kind, b"cemu", &roms).unwrap();
            assert!(!file.exists());
        }
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn keeps_a_file_of_the_player() {
        let root = folder("player");
        let roms = root.join("roms");
        let roms_bytes = crate::os::path_bytes(&roms).into_owned();
        let places = Places {
            games: &roms_bytes,
            configs: b"",
            saves: b"",
            cache: b"",
            bios: b"",
        };
        let dir = roms.join("emulators");
        fs::create_dir_all(&dir).unwrap();
        let file = dir.join("Dolphin.sh");
        fs::write(&file, "#!/bin/sh\nmy own launcher\n").unwrap();
        install_as(
            Kind::Unix,
            b"dolphin",
            b"Dolphin",
            &[b"/x/dolphin"],
            &places,
        )
        .unwrap();
        assert_eq!(
            fs::read_to_string(&file).unwrap(),
            "#!/bin/sh\nmy own launcher\n"
        );
        remove_as(Kind::Unix, b"dolphin", &roms_bytes).unwrap();
        assert!(file.exists());

        let old = dir.join("Azahar.sh");
        fs::write(
            &old,
            b"#!/usr/bin/env bash\nexec \"$(dirname \"$0\")/es-config-launch\" azahar\n",
        )
        .unwrap();
        install_as(Kind::Unix, b"azahar", b"Azahar", &[b"/x/azahar"], &places).unwrap();
        assert!(has_marker(&fs::read(&old).unwrap(), b"azahar"));
        remove_as(Kind::Unix, b"azahar", &roms_bytes).unwrap();
        assert!(!old.exists());
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn removes_a_shortcut_with_a_prefix_id() {
        let root = folder("prefix");
        let roms = root.join("roms");
        let roms_bytes = crate::os::path_bytes(&roms).into_owned();
        let dir = roms.join("emulators");
        fs::create_dir_all(&dir).unwrap();
        let file = dir.join("Dolphin2.cmd");
        fs::write(
            &file,
            b"@echo off\r\nrem EmulationStation-RE emulator shortcut: dolphin2\r\n",
        )
        .unwrap();
        remove_as(Kind::Windows, b"dolphin", &roms_bytes).unwrap();
        assert!(file.exists());
        remove_as(Kind::Windows, b"dolphin2", &roms_bytes).unwrap();
        assert!(!file.exists());
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn rejects_a_bad_id() {
        assert!(install_as(Kind::Windows, b"../x", b"X", &[b"/x"], &places()).is_err());
        assert!(remove_as(Kind::Windows, b"../x", b"C:/ES-RE/library/roms").is_err());
    }
}
