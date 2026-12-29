//! The folder of an emulator that ES installed. A portable emulator also keeps its settings in it: the list of what came
//! with the emulator tells them apart, so that an update or a removal does not lose them.

use crate::os::{path_bytes, OsStrExt};
use std::collections::HashSet;
use std::ffi::OsStr;
use std::fs::{self, DirEntry};
use std::io::{self, ErrorKind};
use std::path::{Path, PathBuf};
use std::thread::sleep;
use std::time::Duration;

const LIST: &str = ".es-files";

/// The files of the emulator, and the folders where they are
struct Program {
    files: HashSet<PathBuf>,
    folders: HashSet<PathBuf>,
}

impl Program {
    fn new(files: HashSet<PathBuf>) -> Self {
        let parents = files.iter().flat_map(|file| file.ancestors().skip(1));
        let folders = parents.map(Path::to_path_buf).collect();
        Self { files, folders }
    }

    /// What was installed in this folder, if ES noted it
    fn read(folder: &Path) -> Option<Self> {
        let list = fs::read(folder.join(LIST)).ok()?;
        let names = list.split(|&byte| byte == b'\n');
        let names = names.filter(|name| !name.is_empty());
        let mut files: HashSet<_> = names
            .map(|name| PathBuf::from(OsStr::from_bytes(name)))
            .collect();
        files.insert(LIST.into());
        Some(Self::new(files))
    }
}

fn entries(folder: &Path) -> io::Result<Vec<DirEntry>> {
    fs::read_dir(folder)?.collect()
}

fn is_folder(entry: &DirEntry) -> bool {
    entry.file_type().is_ok_and(|kind| kind.is_dir())
}

/// Gives the files, in their folder. A link is a file.
fn each_file(root: &Path, inner: &Path, give: &mut dyn FnMut(PathBuf)) -> io::Result<()> {
    for entry in entries(&root.join(inner))? {
        let name = inner.join(entry.file_name());
        if is_folder(&entry) {
            each_file(root, &name, give)?;
        } else {
            give(name);
        }
    }
    Ok(())
}

/// Windows refuses to rename what the antivirus still reads
fn rename(from: &Path, to: &Path) -> io::Result<()> {
    for wait in [100, 400, 1500, 3000] {
        match fs::rename(from, to) {
            Err(error) if cfg!(windows) && error.kind() == ErrorKind::PermissionDenied => {
                sleep(Duration::from_millis(wait));
            }
            result => return result,
        }
    }
    fs::rename(from, to)
}

fn remove(folder: &Path) -> io::Result<()> {
    match fs::remove_dir_all(folder) {
        Err(error) if error.kind() != ErrorKind::NotFound => Err(error),
        _ => Ok(()),
    }
}

/// Many archives have all their files in one folder, with the version in its name: they go one level up
fn remove_single_folder(folder: &Path) -> io::Result<()> {
    let found = entries(folder)?;
    let [single] = found.as_slice() else {
        return Ok(());
    };
    if !is_folder(single) {
        return Ok(());
    }
    // a file in it can have its name
    let inner = folder.join(".es-inner");
    rename(&single.path(), &inner)?;
    for entry in entries(&inner)? {
        rename(&entry.path(), &folder.join(entry.file_name()))?;
    }
    fs::remove_dir(inner)
}

/// What makes an emulator portable: an empty file, or a folder if its name ends with `/`
pub fn is_portable_mark(name: &[u8]) -> bool {
    let name = name.strip_suffix(b"/").unwrap_or(name);
    crate::catalog::is_safe_id(name)
}

fn make_portable(folder: &Path, mark: &[u8]) -> io::Result<()> {
    if !is_portable_mark(mark) {
        return Ok(());
    }
    if let Some(name) = mark.strip_suffix(b"/") {
        return fs::create_dir_all(folder.join(OsStr::from_bytes(name)));
    }
    let file = folder.join(OsStr::from_bytes(mark));
    fs::OpenOptions::new()
        .append(true)
        .create(true)
        .open(file)
        .map(drop)
}

/// Prepares what was extracted. `mark` can be empty.
///
/// # Errors
/// The folder cannot be changed.
pub fn prepare(folder: &Path, mark: &[u8]) -> io::Result<()> {
    remove_single_folder(folder)?;
    let mut list = Vec::new();
    each_file(folder, Path::new(""), &mut |file| {
        list.extend_from_slice(&path_bytes(&file));
        list.push(b'\n');
    })?;
    fs::write(folder.join(LIST), list)?;
    make_portable(folder, mark)
}

/// Moves what is not of the old emulator, except what the new one brings itself
fn move_own(
    old: &Path,
    new: &Path,
    inner: &Path,
    programs: (&Program, &Program),
) -> io::Result<()> {
    let (before, after) = programs;
    for entry in entries(&old.join(inner))? {
        let name = inner.join(entry.file_name());
        let to = new.join(&name);
        if !is_folder(&entry) {
            if !before.files.contains(&name) && !after.files.contains(&name) {
                rename(&entry.path(), &to)?;
            }
        } else if !before.folders.contains(&name) && !to.exists() {
            rename(&entry.path(), &to)?;
        } else {
            let is_new = !to.exists();
            if is_new {
                fs::create_dir(&to)?;
            }
            move_own(old, new, &name, programs)?;
            if is_new {
                // it only had files of the old emulator
                let _ = fs::remove_dir(&to);
            }
        }
    }
    Ok(())
}

fn old_folder(folder: &Path) -> PathBuf {
    let mut name = folder.as_os_str().to_owned();
    name.push(".old");
    name.into()
}

/// The settings of the old folder go in the new one, and the rest is removed
fn finish(folder: &Path, old: &Path, is_known: bool) -> io::Result<()> {
    if !old.exists() {
        return Ok(());
    }
    let nothing = || Program::new(HashSet::new());
    let after = Program::read(folder).unwrap_or_else(nothing);
    // Without a list, all of an installed emulator is its program, else it was removed and its settings were kept
    match Program::read(old) {
        Some(before) => move_own(old, folder, Path::new(""), (&before, &after))?,
        None if !is_known => move_own(old, folder, Path::new(""), (&nothing(), &after))?,
        None => {}
    }
    remove(old)
}

/// Puts a prepared folder in the place of the one of the emulator, whose settings are kept. `is_known`: ES has it in its
/// list of installed emulators.
///
/// # Errors
/// The old folder is still there. If only its settings could not be moved, they wait for the next update.
pub fn replace(folder: &Path, prepared: &Path, is_known: bool) -> io::Result<()> {
    let old = old_folder(folder);
    if old.exists() && !folder.exists() {
        rename(&old, folder)?; // ES was stopped in between
    }
    finish(folder, &old, is_known)?;
    if folder.exists() {
        rename(folder, &old)?;
    }
    if let Err(error) = rename(prepared, folder) {
        let _ = rename(&old, folder);
        return Err(error);
    }
    let _ = finish(folder, &old, is_known);
    Ok(())
}

/// Whether the folder has settings or saves
pub fn has_own_files(folder: &Path) -> bool {
    let Some(program) = Program::read(folder) else {
        return false;
    };
    let mut has = false;
    let is_filled = |file: &Path| fs::metadata(folder.join(file)).is_ok_and(|data| data.len() > 0);
    let _ = each_file(folder, Path::new(""), &mut |file| {
        has = has || (!program.files.contains(&file) && is_filled(&file));
    });
    has
}

fn needs_visual_cpp(program: &[u8]) -> bool {
    const NAME: &[u8] = b"vcruntime140.dll";
    program
        .windows(NAME.len())
        .any(|part| part.eq_ignore_ascii_case(NAME))
}

/// Whether the program needs the libraries of Visual C++, that this Windows does not have. They can be with the program.
pub fn lacks_visual_cpp(program: &Path) -> bool {
    const LIBRARIES: [&str; 2] = ["vcruntime140.dll", "msvcp140.dll"];
    if !cfg!(windows) {
        return false;
    }
    let system = std::env::var_os("SystemRoot").unwrap_or_else(|| "C:/Windows".into());
    let system = Path::new(&system).join("System32");
    let own = program.parent().unwrap_or(Path::new(""));
    let has_all = |folder: &Path| LIBRARIES.iter().all(|name| folder.join(name).exists());
    !has_all(&system)
        && !has_all(own)
        && fs::read(program).is_ok_and(|program| needs_visual_cpp(&program))
}

fn remove_empty_folders(folder: &Path) {
    for entry in entries(folder).unwrap_or_default() {
        if is_folder(&entry) {
            remove_empty_folders(&entry.path());
        }
    }
    let _ = fs::remove_dir(folder);
}

/// Removes the emulator. Its settings and its saves can be kept, for the day when it is installed again.
///
/// # Errors
/// A file cannot be removed.
pub fn uninstall(folder: &Path, keeps_own: bool) -> io::Result<()> {
    let program = Program::read(folder).filter(|_| keeps_own && has_own_files(folder));
    let Some(program) = program else {
        return remove(folder);
    };
    for file in program.files.iter().filter(|file| *file != Path::new(LIST)) {
        match fs::remove_file(folder.join(file)) {
            Err(error) if error.kind() != ErrorKind::NotFound => return Err(error),
            _ => {}
        }
    }
    // the last one: without it, all that is left is of the player
    fs::remove_file(folder.join(LIST))?;
    remove_empty_folders(folder);
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Folder(PathBuf);

    impl Folder {
        fn new(name: &str) -> Self {
            let name = format!("es-emulator-{name}-{}", std::process::id());
            let folder = std::env::temp_dir().join(name);
            remove(&folder).unwrap();
            fs::create_dir_all(&folder).unwrap();
            Self(folder)
        }

        fn write(&self, files: &[(&str, &str)]) {
            for (name, text) in files {
                let file = self.0.join(name);
                fs::create_dir_all(file.parent().unwrap()).unwrap();
                fs::write(file, text).unwrap();
            }
        }

        fn read(&self, name: &str) -> Option<String> {
            fs::read_to_string(self.0.join(name)).ok()
        }

        fn install(&self, mark: &str, is_known: bool) {
            prepare(&self.0.join("emu.new"), mark.as_bytes()).unwrap();
            replace(&self.0.join("emu"), &self.0.join("emu.new"), is_known).unwrap();
        }
    }

    impl Drop for Folder {
        fn drop(&mut self) {
            let _ = remove(&self.0);
        }
    }

    #[test]
    fn single_folder_goes_away() {
        let folder = Folder::new("single");
        folder.write(&[
            ("emu.new/Emu_2.6/Emu_2.6", "exe"),
            ("emu.new/Emu_2.6/sys/a", "1"),
        ]);
        folder.install("", false);
        assert_eq!(folder.read("emu/Emu_2.6").unwrap(), "exe");
        assert_eq!(folder.read("emu/sys/a").unwrap(), "1");
        // one file alone stays
        folder.write(&[("emu.new/emu.exe", "exe")]);
        folder.install("", true);
        assert_eq!(folder.read("emu/emu.exe").unwrap(), "exe");
        assert!(!has_own_files(&folder.0.join("emu")));
    }

    #[test]
    fn update_keeps_the_settings() {
        let folder = Folder::new("update");
        folder.write(&[("emu.new/emu.exe", "1"), ("emu.new/plugins/old.dll", "1")]);
        folder.install("emu.ini", false);
        assert_eq!(folder.read("emu/emu.ini").unwrap(), "");
        assert!(!has_own_files(&folder.0.join("emu")));
        folder.write(&[
            ("emu/emu.ini", "mine"),
            ("emu/plugins/mine.dll", "mine"),
            ("emu/user/save/é", "mine"),
        ]);
        assert!(has_own_files(&folder.0.join("emu")));

        folder.write(&[("emu.new/emu.exe", "2"), ("emu.new/sys/b", "2")]);
        folder.install("emu.ini", true);
        assert_eq!(folder.read("emu/emu.exe").unwrap(), "2");
        assert_eq!(folder.read("emu/sys/b").unwrap(), "2");
        assert_eq!(folder.read("emu/plugins/old.dll"), None);
        for file in ["emu/emu.ini", "emu/plugins/mine.dll", "emu/user/save/é"] {
            assert_eq!(folder.read(file).unwrap(), "mine", "{file}");
        }
        assert!(!folder.0.join("emu.old").exists());
    }

    #[test]
    fn removal_can_keep_the_settings() {
        let folder = Folder::new("removal");
        folder.write(&[("emu.new/emu.exe", "1"), ("emu.new/sys/a", "1")]);
        folder.install("user/", false);
        folder.write(&[("emu/user/save", "mine")]);
        let emulator = folder.0.join("emu");
        uninstall(&emulator, true).unwrap();
        assert_eq!(folder.read("emu/emu.exe"), None);
        assert!(!emulator.join("sys").exists() && !emulator.join(LIST).exists());

        folder.write(&[("emu.new/emu.exe", "2")]);
        folder.install("user/", false);
        assert_eq!(folder.read("emu/user/save").unwrap(), "mine");
        uninstall(&emulator, false).unwrap();
        assert!(!emulator.exists());

        // nothing to keep
        folder.write(&[("emu.new/emu.exe", "2")]);
        folder.install("user/", false);
        uninstall(&emulator, true).unwrap();
        assert!(!emulator.exists());
    }

    #[test]
    fn installed_by_an_older_version_of_es() {
        let folder = Folder::new("older");
        folder.write(&[("emu/old.AppImage", "1"), ("emu.new/new.AppImage", "2")]);
        folder.install("", true);
        assert_eq!(folder.read("emu/old.AppImage"), None);
        assert_eq!(folder.read("emu/new.AppImage").unwrap(), "2");
    }

    #[test]
    fn stopped_in_the_middle_of_an_update() {
        let folder = Folder::new("stopped");
        folder.write(&[
            ("emu.old/emu.exe", "1"),
            ("emu.old/.es-files", "emu.exe\n"),
            ("emu.old/a.ini", "mine"),
        ]);
        folder.write(&[("emu.new/emu.exe", "2")]);
        folder.install("", true);
        assert_eq!(folder.read("emu/emu.exe").unwrap(), "2");
        assert_eq!(folder.read("emu/a.ini").unwrap(), "mine");
        assert!(!folder.0.join("emu.old").exists());
    }

    #[test]
    fn libraries_of_visual_cpp() {
        assert!(needs_visual_cpp(b"..KERNEL32.dll\0VCRUNTIME140.dll\0"));
        assert!(!needs_visual_cpp(b"..KERNEL32.dll\0vcruntime.dll\0"));
    }

    #[test]
    fn marks_stay_in_the_folder() {
        for mark in ["portable.txt", "user/"] {
            assert!(is_portable_mark(mark.as_bytes()), "{mark}");
        }
        for mark in ["", "/", "../a", "a/b/", "a//"] {
            assert!(!is_portable_mark(mark.as_bytes()), "{mark}");
        }
    }
}
