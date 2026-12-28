//! Linux

use std::borrow::Cow;
use std::fs::{self, DirBuilder, File, Metadata, OpenOptions, Permissions};
use std::io::{self, Read};
use std::os::unix::fs::{fchown, DirBuilderExt, MetadataExt, OpenOptionsExt, PermissionsExt};
use std::path::Path;

pub use std::fs::canonicalize;
pub use std::os::fd::{AsRawFd, RawFd};
pub use std::os::unix::ffi::{OsStrExt, OsStringExt};
pub use std::os::unix::fs::{symlink, FileExt};

/// Bytes that nobody can guess
pub fn random(bytes: &mut [u8]) -> io::Result<()> {
    File::open("/dev/urandom")?.read_exact(bytes)
}

/// Removes a file or a link
pub fn remove_file(path: &Path) -> io::Result<()> {
    fs::remove_file(path)
}

pub fn link_folder(target: &Path, link: &Path) -> io::Result<()> {
    symlink(target, link)
}

/// A whole path, as ES writes it
pub fn path_bytes(path: &Path) -> Cow<'_, [u8]> {
    path.as_os_str().as_bytes().into()
}

/// The disk and the number of a file
pub type FileId = (u64, u64);

/// The same for two paths of the same file. None if it cannot be read.
pub fn file_id(path: &Path) -> Option<FileId> {
    let info = fs::metadata(path).ok()?;
    Some((info.dev(), info.ino()))
}

/// The last change of the file or of its rights, then of its content, in seconds since 1970
pub fn times(info: &Metadata) -> (i64, i64) {
    (info.ctime(), info.mtime())
}

/// A file that does not exist yet. If it is private, only its owner can read it.
pub fn create_new(path: &Path, is_private: bool) -> io::Result<File> {
    let rights = if is_private { 0o600 } else { 0o666 };
    let mut options = OpenOptions::new();
    options.write(true).create_new(true).mode(rights).open(path)
}

/// Gives the owner and the rights of an old file to the one that replaces it
pub fn keep_rights(file: &File, old: &Metadata) {
    // some disks have neither owners nor rights
    let _ = fchown(file, Some(old.uid()), Some(old.gid()));
    let _ = file.set_permissions(Permissions::from_mode(old.mode() & 0o777));
}

/// Nobody but the owner can read this file any more
pub fn make_private(path: &Path) -> io::Result<()> {
    fs::set_permissions(path, Permissions::from_mode(0o600))
}

/// Creates a folder and the ones above it, that everybody can read
pub fn create_folders(path: &Path) -> io::Result<()> {
    DirBuilder::new().recursive(true).mode(0o755).create(path)
}

pub fn make_executable(program: &Path) -> io::Result<()> {
    fs::set_permissions(program, Permissions::from_mode(0o755))
}

/// The disks that have their own root
pub fn drives() -> impl Iterator<Item = Vec<u8>> {
    std::iter::empty()
}
