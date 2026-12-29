//! Reads the folder of the games of a system.

use crate::text::Text;
use es_utils::game_scan::Rules;
use std::ffi::c_void;

#[repr(C)]
pub struct ScanRules {
    system: Text,
    max_depth: usize,
    shows_hidden: bool,
    reads_medias: bool,
    use_cache: bool,
}

#[repr(C)]
pub struct ScanHost {
    context: *mut c_void,
    /// The extension is in lower case.
    is_game: unsafe extern "C" fn(context: *mut c_void, path: Text, extension: Text) -> bool,
    /// `parent`: zero for the folder of the system, or the number of the folder in what was given, from one
    add: unsafe extern "C" fn(context: *mut c_void, path: Text, parent: usize, is_folder: bool),
}

/// Gives the games of a folder and of the ones below, with these folders: each one comes before what is in it.
///
/// # Safety
/// The texts are valid, and the functions of the host accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_game_scan(folder: Text, rules: &ScanRules, host: &ScanHost) {
    let scan = Rules {
        // SAFETY: guaranteed by the caller
        system: unsafe { rules.system.get() },
        shows_hidden: rules.shows_hidden,
        reads_medias: rules.reads_medias,
        max_depth: rules.max_depth,
        cache: rules.use_cache.then(crate::disk::cache),
    };
    let mut is_game = |path: &[u8], extension: &[u8]| {
        // SAFETY: guaranteed by the caller
        unsafe { (host.is_game)(host.context, path.into(), extension.into()) }
    };
    // SAFETY: guaranteed by the caller
    let folder = unsafe { folder.get() };
    for item in scan.scan(folder, &mut is_game) {
        let parent = item.parent.map_or(0, |parent| parent + 1);
        let path = item.path.as_slice().into();
        // SAFETY: guaranteed by the caller; `add` copies the path
        unsafe { (host.add)(host.context, path, parent, item.is_folder) }
    }
}
