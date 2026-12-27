//! The file manager of the web server. `http_access.rs` says who can use it and where it can go: the paths that are
//! given here are already in their root.

use crate::http::encode;
use crate::os::{self, path_bytes, OsStrExt};
use crate::romm::escape;
use std::ffi::OsStr;
use std::fs::{self, File};
use std::io::{self, Read, Write};
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

/// A folder that the file manager shows.
pub struct Root {
    /// `bios`, `saves`, `roms/snes`...
    pub id: Vec<u8>,
    pub name: Vec<u8>,
    pub path: Vec<u8>,
}

/// An error for the page: the status and the text.
pub type Refusal = (u16, &'static str);

fn path(bytes: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(bytes))
}

/// Adds `start` and a text in JSON.
fn add(json: &mut Vec<u8>, start: &str, text: &[u8]) {
    json.extend_from_slice(start.as_bytes());
    escape(text, |piece| json.extend_from_slice(piece));
}

pub fn roots(roots: &[Root]) -> Vec<u8> {
    let mut json = b"[".to_vec();
    for (index, root) in roots.iter().enumerate() {
        let start = if index == 0 {
            "{\"id\":\""
        } else {
            ",{\"id\":\""
        };
        add(&mut json, start, &root.id);
        add(&mut json, "\",\"name\":\"", &root.name);
        add(&mut json, "\",\"path\":\"", &root.path);
        json.extend_from_slice(b"\"}");
    }
    json.push(b']');
    json
}

fn seconds(time: SystemTime) -> i64 {
    let whole = |duration: std::time::Duration| i64::try_from(duration.as_secs()).unwrap_or(0);
    match time.duration_since(UNIX_EPOCH) {
        Ok(after) => whole(after),
        Err(before) => -whole(before.duration()),
    }
}

/// The content of a folder of a root.
pub fn list(root: &Root, folder: &[u8]) -> Result<Vec<u8>, Refusal> {
    const UNREADABLE: Refusal = (500, "Cannot read the folder");
    let folder = path(folder);
    if !folder.is_dir() {
        return Err((404, "Folder not found"));
    }
    let real_root = os::canonicalize(path(&root.path)).map_err(|_| UNREADABLE)?;
    let relative = folder.strip_prefix(real_root).unwrap_or(Path::new(""));

    let mut json = Vec::new();
    add(&mut json, "{\"root\":\"", &root.id);
    add(&mut json, "\",\"path\":\"", &path_bytes(relative));
    json.extend_from_slice(b"\",\"entries\":[");
    for (index, entry) in fs::read_dir(folder).map_err(|_| UNREADABLE)?.enumerate() {
        let entry = entry.map_err(|_| UNREADABLE)?;
        // what the link shows; a link to nothing is an empty file
        let data = fs::metadata(entry.path()).ok();
        let is_folder = data.as_ref().is_some_and(fs::Metadata::is_dir);
        let file = data.as_ref().filter(|data| data.is_file());
        let size = file.map_or(0, fs::Metadata::len);
        let time = data.as_ref().and_then(|data| data.modified().ok());
        let time = time.map_or(0, seconds);
        let start = if index == 0 {
            "{\"name\":\""
        } else {
            ",{\"name\":\""
        };
        add(&mut json, start, entry.file_name().as_bytes());
        let end = format!("\",\"dir\":{is_folder},\"size\":{size},\"mtime\":{time}}}");
        json.extend_from_slice(end.as_bytes());
    }
    json.extend_from_slice(b"]}");
    Ok(json)
}

/// Opens a file to send it, with its size.
pub fn open(file: &[u8]) -> Result<(File, u64), Refusal> {
    let file = path(file);
    if !file.is_file() {
        return Err((404, "File not found"));
    }
    let open = || {
        let file = File::open(file)?;
        let size = file.metadata()?.len();
        io::Result::Ok((file, size))
    };
    open().map_err(|_| (500, "Cannot read the file"))
}

/// The header that gives its name to a file that is saved.
pub fn disposition(file: &[u8]) -> Vec<u8> {
    let name = path(file).file_name().unwrap_or_default();
    let mut header = b"attachment; filename*=UTF-8''".to_vec();
    encode(name.as_bytes(), |piece| header.extend_from_slice(piece));
    header
}

/// Whether it is the folder of the root itself, that must stay.
fn is_root(root: &Root, target: &Path) -> bool {
    let real = |path: &Path| os::canonicalize(path).ok();
    let root = real(path(&root.path));
    root.is_some() && root == real(target)
}

/// Also true for a link to nothing.
fn is_there(target: &Path) -> bool {
    target.symlink_metadata().is_ok()
}

/// The file next to the target, until everything is there: what is interrupted never replaces a good file.
struct Partial(PathBuf);

impl Partial {
    fn of(target: &Path) -> Self {
        let mut name = OsStr::new(".").to_os_string();
        name.push(target.file_name().unwrap_or_default());
        name.push(".part");
        Partial(target.with_file_name(name))
    }
}

impl Drop for Partial {
    fn drop(&mut self) {
        let _ = fs::remove_file(&self.0); // it has its final name when all went well
    }
}

/// Writes a file of a root. The content is only read when the file can be written.
pub fn upload(
    root: &Root,
    target: &[u8],
    can_replace: bool,
    content: &mut dyn Read,
) -> Result<(), Refusal> {
    const UNWRITABLE: Refusal = (500, "Cannot write the file");
    let target = path(target);
    if is_root(root, target) || target.is_dir() {
        return Err((400, "The path must name a file"));
    }
    if target.exists() && !can_replace {
        return Err((409, "The file already exists"));
    }
    let partial = Partial::of(target);
    let mut file = File::create(&partial.0).map_err(|_| UNWRITABLE)?;
    let copied = io::copy(content, &mut file).and_then(|_| file.flush());
    copied.map_err(|_| (500, "Upload interrupted"))?;
    drop(file);
    fs::rename(&partial.0, target).map_err(|_| UNWRITABLE)
}

pub fn create_folder(target: &[u8]) -> Result<(), Refusal> {
    let target = path(target);
    if target.exists() {
        return Err((409, "Already exists"));
    }
    fs::create_dir(target).map_err(|_| (500, "Cannot create the folder"))
}

pub fn rename(root: &Root, from: &[u8], to: &[u8]) -> Result<(), Refusal> {
    let (from, to) = (path(from), path(to));
    if is_root(root, from) || is_root(root, to) || !is_there(from) {
        return Err((400, "Nothing to rename"));
    }
    if is_there(to) {
        return Err((409, "The destination already exists"));
    }
    fs::rename(from, to).map_err(|_| (500, "Cannot rename"))
}

/// Deletes a file or a link, or a folder: only an empty one if not `with_content`. The links in it are not followed.
pub fn delete(root: &Root, target: &[u8], with_content: bool) -> Result<(), Refusal> {
    const UNDELETABLE: Refusal = (500, "Cannot delete");
    let target = path(target);
    if is_root(root, target) {
        return Err((400, "A root cannot be deleted"));
    }
    let data = target.symlink_metadata().map_err(|_| (404, "Not found"))?;
    let deleted = if !data.is_dir() {
        os::remove_file(target)
    } else if with_content {
        fs::remove_dir_all(target)
    } else {
        let mut content = fs::read_dir(target).map_err(|_| UNDELETABLE)?;
        if content.next().is_some() {
            return Err((409, "The folder is not empty"));
        }
        fs::remove_dir(target)
    };
    deleted.map_err(|_| UNDELETABLE)
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Broken;

    impl Read for Broken {
        fn read(&mut self, _: &mut [u8]) -> io::Result<usize> {
            Err(io::ErrorKind::ConnectionReset.into())
        }
    }

    #[test]
    fn files() {
        let folder = std::env::temp_dir().join(format!("es-web-files-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let folder = os::canonicalize(folder).unwrap();
        let bytes = |name: &str| path_bytes(&folder.join(name)).into_owned();
        let root = Root {
            id: b"bios".to_vec(),
            name: b"BIOS".to_vec(),
            path: path_bytes(&folder).into_owned(),
        };

        assert_eq!(upload(&root, &bytes("a"), false, &mut &b"one"[..]), Ok(()));
        let again = upload(&root, &bytes("a"), false, &mut &b"two"[..]);
        assert_eq!(again, Err((409, "The file already exists")));
        let cut = upload(&root, &bytes("a"), true, &mut Broken);
        assert_eq!(cut, Err((500, "Upload interrupted")));
        assert_eq!(fs::read(folder.join("a")).unwrap(), b"one");
        assert_eq!(fs::read_dir(&folder).unwrap().count(), 1);
        assert_eq!(
            upload(&root, &root.path, true, &mut Broken).unwrap_err().0,
            400
        );

        // Windows has no `"` in its names
        let quote = if cfg!(windows) { "'" } else { "\"" };
        let moved = bytes(&format!("b/c {quote}d{quote}"));
        assert_eq!(create_folder(&bytes("b")), Ok(()));
        assert_eq!(create_folder(&bytes("b")).unwrap_err().0, 409);
        assert_eq!(rename(&root, &bytes("a"), &moved), Ok(()));
        assert_eq!(rename(&root, &bytes("a"), &bytes("e")).unwrap_err().0, 400);
        let json = String::from_utf8(list(&root, &bytes("b")).unwrap()).unwrap();
        let start = "{\"root\":\"bios\",\"path\":\"b\",\"entries\":[{\"name\":\"c \\\"d\\\"\",\"dir\":false,\"size\":3,";
        let start = start.replace("\\\"", if cfg!(windows) { "'" } else { "\\\"" });
        assert!(json.starts_with(&start), "{json}");
        assert_eq!(list(&root, &bytes("a")).unwrap_err().0, 404);
        assert_eq!(open(&moved).unwrap().1, 3);
        assert_eq!(
            disposition(b"/x/a b"),
            b"attachment; filename*=UTF-8''a%20b"
        );

        assert_eq!(delete(&root, &bytes("b"), false).unwrap_err().0, 409);
        assert_eq!(delete(&root, &bytes("b"), true), Ok(()));
        assert_eq!(delete(&root, &bytes("b"), true).unwrap_err().0, 404);
        assert_eq!(delete(&root, &root.path, true).unwrap_err().0, 400);
        fs::remove_dir(folder).unwrap();
    }
}
