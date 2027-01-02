//! What the installer does with programs and with archives.

use super::{log, Host, Place};
use crate::catalog::{flatpak_app_path, flatpak_user_path, zip_entry_allowed};
use crate::disk::to_path;
use crate::host::Level;
use crate::os::{canonicalize, path_bytes};
use crate::text::trim;
use crate::zip::Archive;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

/// Runs a program, that is noted in the log with what it prints. `on_line` receives its lines too. Returns its exit
/// code, or -1.
pub fn run(host: &dyn Host, command: &[&[u8]], on_line: &mut dyn FnMut(&[u8])) -> i32 {
    log(host, Level::Info, &[b"running ", &command.join(&b' ')]);
    let code = host.run(command, &mut |line| {
        let line = trim(line);
        if !line.is_empty() {
            log(host, Level::Debug, &[line]);
            on_line(line);
        }
    });
    code.unwrap_or(-1)
}

/// Whether the Flatpak is installed, for the player or for everybody
pub fn has_flatpak_application(host: &dyn Host, reference: &[u8]) -> bool {
    let own = flatpak_user_path(&host.data_folder(), &host.place(Place::Home));
    [&own[..], b"/var/lib/flatpak"]
        .iter()
        .any(|folder| to_path(&flatpak_app_path(folder, reference)).exists())
}

/// Extracts what `is_wanted` in an archive, except what would be out of the folder.
pub fn extract_zip(
    file: &[u8],
    folder: &[u8],
    is_wanted: &dyn Fn(&[u8]) -> bool,
) -> io::Result<()> {
    let archive = Archive::open(to_path(file))?;
    fs::create_dir_all(to_path(folder))?;
    for entry in archive.entries() {
        let name = &entry.name[..];
        if !zip_entry_allowed(name) {
            continue;
        }
        let to = [folder, b"/", name].concat();
        if name.ends_with(b"/") {
            fs::create_dir_all(to_path(&to))?;
        } else if is_wanted(name) {
            fs::create_dir_all(to_path(crate::path::parent(&to)))?;
            let entry = archive.find(name).unwrap_or(entry); // the last one with this name
            archive.extract(entry, to_path(&to))?;
        }
    }
    Ok(())
}

/// On Windows, the one of ES reads `.7z` too.
fn tar_program() -> Vec<u8> {
    let own = std::env::current_exe()
        .ok()
        .filter(|_| cfg!(windows))
        .map(|program| program.with_file_name("runtime/libs/bsdtar.exe"))
        .filter(|program| program.exists());
    own.map_or_else(|| b"tar".into(), |program| path_bytes(&program).into())
}

/// Extracts any archive: `tar` finds out what it is.
pub fn extract(host: &dyn Host, file: &[u8], folder: &[u8]) -> bool {
    if crate::path::extension(file, true).eq_ignore_ascii_case(b".zip") {
        return extract_zip(file, folder, &|_| true).is_ok();
    }
    let _ = fs::create_dir_all(to_path(folder));
    let tar = tar_program();
    let command = [&tar[..], b"-xf", file, b"-C", folder, b"--no-same-owner"];
    run(host, &command, &mut |_| {}) == 0
}

/// Puts the file in this place, that can be on another disk.
pub fn move_file(file: &Path, to: &Path) -> io::Result<()> {
    fs::rename(file, to).or_else(|_| {
        let result = fs::copy(file, to);
        let _ = fs::remove_file(file);
        result.map(drop)
    })
}

/// The first file of the folder whose name, from the folder, is wanted. `is_wanted` can stop with an error.
pub fn find<E>(
    folder: &Path,
    is_wanted: &dyn Fn(&[u8]) -> Result<bool, E>,
) -> Result<Option<Vec<u8>>, E> {
    let Ok(root) = canonicalize(folder) else {
        return Ok(None);
    };
    find_in(&root, folder, is_wanted)
}

/// Where the file really is in the folder. Nothing if it is a link to somewhere else.
fn name_in(root: &Path, file: &Path) -> Option<Vec<u8>> {
    let file: PathBuf = canonicalize(file).ok()?;
    Some(path_bytes(file.strip_prefix(root).ok()?).into())
}

fn find_in<E>(
    root: &Path,
    folder: &Path,
    is_wanted: &dyn Fn(&[u8]) -> Result<bool, E>,
) -> Result<Option<Vec<u8>>, E> {
    for entry in fs::read_dir(folder).into_iter().flatten().flatten() {
        let path = entry.path();
        if path.is_file() {
            if let Some(name) = name_in(root, &path) {
                if is_wanted(&name)? {
                    return Ok(Some(name));
                }
            }
        } else if entry.file_type().is_ok_and(|kind| kind.is_dir()) {
            if let Some(name) = find_in(root, &path, is_wanted)? {
                return Ok(Some(name));
            }
        }
    }
    Ok(None)
}
