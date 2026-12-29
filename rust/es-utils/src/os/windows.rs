//! Windows

use std::borrow::Cow;
use std::ffi::{c_void, OsStr, OsString};
use std::fs::{self, File, Metadata, OpenOptions};
use std::io::{self, ErrorKind};
use std::os::windows::fs as windows;
use std::os::windows::io::AsRawSocket;
use std::path::{Path, PathBuf};
use std::ptr::null_mut;
use std::time::{SystemTime, UNIX_EPOCH};

/// A name in UTF-8, as the one of Unix
pub trait OsStrExt {
    fn from_bytes(bytes: &[u8]) -> &Self;
    fn as_bytes(&self) -> &[u8];
}

impl OsStrExt for OsStr {
    /// Windows has no name that is not a text: one that no file can have is given instead
    fn from_bytes(bytes: &[u8]) -> &Self {
        OsStr::new(std::str::from_utf8(bytes).unwrap_or("?"))
    }

    fn as_bytes(&self) -> &[u8] {
        self.as_encoded_bytes()
    }
}

pub trait OsStringExt {
    fn into_vec(self) -> Vec<u8>;
}

impl OsStringExt for OsString {
    fn into_vec(self) -> Vec<u8> {
        self.into_encoded_bytes()
    }
}

pub trait FileExt {
    fn read_at(&self, buffer: &mut [u8], place: u64) -> io::Result<usize>;

    fn read_exact_at(&self, mut buffer: &mut [u8], mut place: u64) -> io::Result<()> {
        while !buffer.is_empty() {
            match self.read_at(buffer, place) {
                Ok(0) => return Err(ErrorKind::UnexpectedEof.into()),
                Ok(length) => {
                    buffer = &mut buffer[length..];
                    place += length as u64;
                }
                Err(error) if error.kind() == ErrorKind::Interrupted => {}
                Err(error) => return Err(error),
            }
        }
        Ok(())
    }
}

impl FileExt for File {
    fn read_at(&self, buffer: &mut [u8], place: u64) -> io::Result<usize> {
        windows::FileExt::seek_read(self, buffer, place)
    }
}

/// The number of a socket. Windows only gives small ones, whatever the size of their type.
pub type RawFd = i32;

pub trait AsRawFd {
    fn as_raw_fd(&self) -> RawFd;
}

impl<T: AsRawSocket> AsRawFd for T {
    fn as_raw_fd(&self) -> RawFd {
        i32::try_from(self.as_raw_socket()).unwrap_or(-1)
    }
}

#[link(name = "bcrypt")]
extern "system" {
    fn BCryptGenRandom(algorithm: *mut c_void, bytes: *mut u8, length: u32, flags: u32) -> i32;
}

/// Bytes that nobody can guess
#[allow(unsafe_code)]
pub fn random(bytes: &mut [u8]) -> io::Result<()> {
    const SYSTEM_PREFERRED: u32 = 2;
    let length = u32::try_from(bytes.len()).map_err(io::Error::other)?;
    // SAFETY: `bytes` has this length, and with this flag there is no algorithm to give
    let status =
        unsafe { BCryptGenRandom(null_mut(), bytes.as_mut_ptr(), length, SYSTEM_PREFERRED) };
    if status < 0 {
        return Err(io::Error::other("Windows gives no random bytes"));
    }
    Ok(())
}

/// Removes a file or a link. For Windows, a link to a folder is a folder.
pub fn remove_file(path: &Path) -> io::Result<()> {
    let kind = fs::symlink_metadata(path)?.file_type();
    if windows::FileTypeExt::is_symlink_dir(&kind) {
        return fs::remove_dir(path);
    }
    fs::remove_file(path)
}

/// A whole path, as ES writes it
pub fn path_bytes(path: &Path) -> Cow<'_, [u8]> {
    let bytes = path.as_os_str().as_bytes();
    if !bytes.contains(&b'\\') {
        return bytes.into();
    }
    let slash = |&byte: &u8| if byte == b'\\' { b'/' } else { byte };
    bytes.iter().map(slash).collect::<Vec<_>>().into()
}

/// Without the `\\?\` of Windows: after it, `/` does not work any more
pub fn canonicalize(path: impl AsRef<Path>) -> io::Result<PathBuf> {
    let path = fs::canonicalize(path)?;
    let short = path.to_str().and_then(|text| text.strip_prefix(r"\\?\"));
    Ok(match short.map(|text| (text, text.strip_prefix(r"UNC\"))) {
        Some((_, Some(share))) => format!(r"\\{share}").into(),
        Some((text, None)) if text.as_bytes().get(1) == Some(&b':') => text.into(),
        _ => path,
    })
}

/// The full path of a file. Two hard links count as two files.
pub type FileId = PathBuf;

/// The same for two paths of the same file. None if it cannot be read.
pub fn file_id(path: &Path) -> Option<FileId> {
    fs::canonicalize(path).ok()
}

/// The last change of the file, then of its content, in seconds since 1970. Windows does not date the changes of the rights, but
/// a copy is newer than the content it was made from.
pub fn times(info: &Metadata) -> (i64, i64) {
    let seconds = |time: io::Result<SystemTime>| {
        let time = time.ok()?.duration_since(UNIX_EPOCH).ok()?;
        i64::try_from(time.as_secs()).ok()
    };
    let modified = seconds(info.modified()).unwrap_or_default();
    let created = seconds(info.created()).unwrap_or_default();
    (modified.max(created), modified)
}

pub fn is_executable(path: &Path) -> bool {
    let is_program = |end: &OsStr| {
        let programs = ["exe", "com", "bat", "cmd"];
        programs.iter().any(|name| end.eq_ignore_ascii_case(name))
    };
    path.extension().is_some_and(is_program) && path.is_file()
}

/// A file that does not exist yet. The folders of a user are already private on Windows.
pub fn create_new(path: &Path, _is_private: bool) -> io::Result<File> {
    OpenOptions::new().write(true).create_new(true).open(path)
}

/// A new file has the rights of its folder
pub fn keep_rights(_file: &File, _old: &Metadata) {}

/// The folders of a user are already private
pub fn make_private(_path: &Path) -> io::Result<()> {
    Ok(())
}

pub fn create_folders(path: &Path) -> io::Result<()> {
    fs::create_dir_all(path)
}

/// Windows only allows links to an administrator, or in its developer mode
pub fn symlink(target: impl AsRef<Path>, link: impl AsRef<Path>) -> io::Result<()> {
    // `Path` accepts `/`, but not the links
    let target: PathBuf = target.as_ref().components().collect();
    let link = link.as_ref();
    let place = link.parent().unwrap_or(link).join(&target);
    if place.is_dir() {
        windows::symlink_dir(target, link)
    } else {
        windows::symlink_file(target, link)
    }
}

/// A junction where a link is refused: it needs no right, but both folders are on the disks of this computer
#[allow(clippy::suspicious_command_arg_space)] // `cmd` does not read its arguments as the other programs
pub fn link_folder(target: &Path, link: &Path) -> io::Result<()> {
    use std::os::windows::process::CommandExt;
    const CREATE_NO_WINDOW: u32 = 0x0800_0000;

    let names = [link, target].map(|path| path.components().collect::<PathBuf>());
    let [name, place] = names.each_ref().map(|path| path.display());
    if windows::symlink_dir(&names[1], &names[0]).is_ok() {
        return Ok(());
    }
    let mut command = std::process::Command::new("cmd");
    command.raw_arg(format!("/d /c mklink /j \"{name}\" \"{place}\""));
    let output = command.creation_flags(CREATE_NO_WINDOW).output()?;
    if output.status.success() {
        return Ok(());
    }
    Err(io::Error::other(
        String::from_utf8_lossy(&output.stderr).trim().to_string(),
    ))
}

/// On Windows, the end of the name is enough
pub fn make_executable(_program: &Path) -> io::Result<()> {
    Ok(())
}

/// The disks that have their own root, as `C:`
pub fn drives() -> impl Iterator<Item = Vec<u8>> {
    let drives = (b'A'..=b'Z').map(|letter| char::from(letter).to_string() + ":");
    drives
        .filter(|drive| Path::new(&format!("{drive}/")).exists())
        .map(String::into_bytes)
}
