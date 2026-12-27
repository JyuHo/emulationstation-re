//! The files of the themes. They are read once: all the systems include the same ones, from several threads.

use crate::files::read_text;
use crate::xml_tree::Tree;
use std::collections::BTreeMap;
use std::ffi::OsStr;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};

type Files = BTreeMap<Vec<u8>, Arc<Tree>>;

static FILES: Mutex<Files> = Mutex::new(Files::new());

fn files() -> MutexGuard<'static, Files> {
    FILES.lock().unwrap_or_else(PoisonError::into_inner)
}

/// A damaged file has what comes before the error. It is read again the next time.
pub fn read(path: &[u8]) -> Arc<Tree> {
    let mut files = files();
    if let Some(tree) = files.get(path) {
        return Arc::clone(tree);
    }
    let (tree, error) = Tree::parse(read_text(Path::new(OsStr::from_bytes(path))), false);
    let tree = Arc::new(tree);
    if error.is_none() {
        files.insert(path.to_vec(), Arc::clone(&tree));
    }
    tree
}

pub fn forget_all() {
    files().clear();
}
