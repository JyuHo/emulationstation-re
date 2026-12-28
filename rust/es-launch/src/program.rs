// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! Finds the program of an emulator. A Flatpak runs apart from the system: it only sees the folders and the
//! variables that its command gives.

use crate::files::parent;
use crate::launch::{bytes, path, Command, Launch, System};
use std::path::{Path, PathBuf};
use std::{fs, io};

#[cfg(unix)]
pub const PATH_SEPARATOR: u8 = b':';
#[cfg(unix)]
const EXTENSIONS: [&str; 1] = [""];

#[cfg(windows)]
pub const PATH_SEPARATOR: u8 = b';';
#[cfg(windows)]
const EXTENSIONS: [&str; 2] = ["", ".exe"];

/// A program of `PATH`, or the file itself when the name is a path
fn find(name: &[u8], system: &System) -> Option<PathBuf> {
    if name.is_empty() {
        return None;
    }
    if name.contains(&b'/') {
        return (system.is_executable)(path(name)).then(|| path(name).into());
    }
    let folders = (system.variable)("PATH").unwrap_or_default();
    let mut folders = folders
        .split(|c| *c == PATH_SEPARATOR)
        .filter(|f| !f.is_empty());
    folders.find_map(|folder| {
        let mut files = EXTENSIONS.iter().map(|end| {
            let file = [folder, b"/", name, end.as_bytes()].concat();
            path(&file).to_path_buf()
        });
        files.find(|file| (system.is_executable)(file))
    })
}

/// The file that runs, for a command of the catalog, or else the program `name` of `PATH`. A Flatpak has it in `files/bin`.
pub fn file(installed: &[&[u8]], name: &str, system: &System) -> Option<PathBuf> {
    let arguments: Vec<_> = installed.iter().map(|a| a.to_vec()).collect();
    if !is_flatpak(&arguments) {
        let first = installed.first().and_then(|program| find(program, system));
        return first.or_else(|| find(name.as_bytes(), system));
    }
    let application = installed[2..].iter().find(|word| !word.starts_with(b"-"))?;
    let home = (system.variable)("HOME").unwrap_or_default();
    let folders = [path(&home).join(".local/share"), "/var/lib".into()];
    let files = folders.iter().map(|folder| {
        let application = folder.join("flatpak/app").join(path(application));
        application.join("current/active/files/bin").join(name)
    });
    files.into_iter().find(|file| (system.is_executable)(file))
}

fn is_flatpak(arguments: &[Vec<u8>]) -> bool {
    let is_named = |argument: &[u8]| path(argument).file_name() == Some("flatpak".as_ref());
    matches!(arguments, [program, run, _, ..] if is_named(program) && run == b"run")
}

/// The path without ".", ".." nor double "/", as `lexically_normal` of C++. The links are not followed.
fn normal(path: &Path) -> Vec<u8> {
    let path = bytes(path);
    if path.is_empty() {
        return Vec::new();
    }
    let is_absolute = path[0] == b'/';
    let mut names: Vec<&[u8]> = Vec::new();
    let mut is_folder = path.ends_with(b"/");
    for name in path.split(|c| *c == b'/').filter(|name| !name.is_empty()) {
        is_folder = matches!(name, b"." | b"..") || path.ends_with(b"/");
        match name {
            b"." => {}
            b".." if names.last().is_some_and(|last| *last != b"..") => {
                names.pop();
            }
            b".." if is_absolute => {}
            _ => names.push(name),
        }
    }
    let end = match names.last() {
        None if !is_absolute => &b"."[..],
        Some(last) if is_folder && *last != b".." => b"/",
        _ => b"",
    };
    let start: &[u8] = if is_absolute { b"/" } else { b"" };
    [start, &names.join(&b'/'), end].concat()
}

/// The command that starts an emulator, without its arguments: the one that ES installed if it is still there, else
/// the first of `names` in `PATH`. A Flatpak can use the `shared` folders.
pub fn command(launch: &Launch, id: &str, names: &[&str], shared: &[&Path]) -> Option<Command> {
    let mut installed = launch.installed.iter();
    let installed = installed.find(|(name, _)| *name == id.as_bytes());
    let installed = installed.and_then(|(_, arguments)| {
        let program = find(arguments.first()?, &launch.system)?;
        let mut arguments: Vec<_> = arguments.iter().map(|a| a.to_vec()).collect();
        arguments[0] = bytes(&program).to_vec();
        if is_flatpak(&arguments) {
            let mut options: Vec<Vec<u8>> = Vec::new();
            for folder in shared.iter().filter(|f| !f.as_os_str().is_empty()) {
                let option = [b"--filesystem=", &normal(folder)[..]].concat();
                if !options.contains(&option) {
                    options.push(option);
                }
            }
            arguments.splice(2..2, options);
        }
        Some(arguments)
    });
    let arguments = installed.or_else(|| {
        let mut names = names.iter();
        let program = names.find_map(|name| find(name.as_bytes(), &launch.system))?;
        Some(vec![bytes(&program).to_vec()])
    })?;
    Some(Command {
        arguments,
        ..Command::default()
    })
}

/// Where the emulator reads its settings. `usual` is in the folder that ES gives with `XDG_CONFIG_HOME`: the emulators do
/// not read it on Windows, where each one has its own folder, `beside` its program or the one of the program.
pub fn settings_folder(command: &Command, usual: PathBuf, beside: &str) -> PathBuf {
    if cfg!(windows) {
        folder_beside(path(&command.arguments[0]), beside)
    } else {
        usual
    }
}

fn folder_beside(program: &Path, name: &str) -> PathBuf {
    let folder = parent(program);
    if name.is_empty() {
        folder.into()
    } else {
        folder.join(name)
    }
}

/// Some emulators only look beside their program when this file is there
pub fn make_portable(folder: &Path) -> io::Result<()> {
    let file = folder.join("portable.txt");
    if cfg!(windows) && !file.exists() {
        fs::write(file, "")?;
    }
    Ok(())
}

/// Gives its variables to a Flatpak, before the name of the application. To call when they are all there.
pub fn forward_environment(command: &mut Command) {
    let variables = command.environment.iter();
    let options: Vec<_> = variables
        .map(|(name, value)| [b"--env=", &name[..], b"=", value].concat())
        .collect();
    let commands = command.before.iter_mut().chain([&mut command.arguments]);
    for arguments in commands.filter(|arguments| is_flatpak(arguments)) {
        let mut words = arguments.iter().skip(2);
        let count = words.position(|word| !word.starts_with(b"-"));
        let application = count.map_or(arguments.len(), |count| count + 2);
        arguments.splice(application..application, options.iter().cloned());
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::launch::tests::launch;

    #[test]
    fn paths_are_normal() {
        for (path, expected) in [
            ("", ""),
            ("/", "/"),
            ("/a//b/./c", "/a/b/c"),
            ("/a/b/..", "/a/"),
            ("/../a/", "/a/"),
            ("a/..", "."),
            ("../..", "../.."),
            ("../a/../", ".."),
            ("a/.", "a/"),
        ] {
            assert_eq!(normal(Path::new(path)), expected.as_bytes(), "{path}");
        }
    }

    #[test]
    fn the_settings_are_beside_the_program() {
        let program = Path::new("C:/ES-RE/emulators/a/a.exe");
        for (name, folder) in [
            ("", "C:/ES-RE/emulators/a"),
            ("user", "C:/ES-RE/emulators/a/user"),
        ] {
            assert_eq!(bytes(&folder_beside(program, name)), folder.as_bytes());
        }
    }

    #[test]
    fn a_flatpak_gets_folders_and_variables() {
        let mut launch = launch("a", "/roms/a", Path::new("/c"));
        launch.installed = vec![(b"a", vec![b"/bin/flatpak", b"run", b"org.a", b"--b"])];
        let shared = [Path::new("/roms/"), Path::new(""), Path::new("/roms/./")];
        let mut command = command(&launch, "a", &["a"], &shared).unwrap();
        command.environment.insert(b"X".into(), b"1".into());
        forward_environment(&mut command);
        let expected = "/bin/flatpak run --filesystem=/roms/ --env=X=1 org.a --b";
        assert_eq!(command.arguments.join(&b' '), expected.as_bytes());
    }

    #[test]
    fn a_removed_emulator_is_searched_in_the_system() {
        let mut launch = launch("a", "/roms/a", Path::new("/c"));
        launch.installed = vec![(b"a", vec![b"/removed/a"])];
        let found = command(&launch, "a", &["a", "b"], &[]).unwrap();
        assert_eq!(found.arguments, [b"/bin/a"]);
        launch.system.is_executable = |_| false;
        assert!(command(&launch, "a", &["a"], &[]).is_none());
    }
}
