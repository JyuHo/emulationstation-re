//! The installer of the emulators and of the cores. There is only one, for all of ES.

use crate::catalog::{give, give_installed, kind_of, AddInstalled, BuildData, CatalogReader};
use crate::downloads::{Requests, WebData};
use crate::list::List;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_launch::retroarch;
use es_utils::catalog::{Kind, State};
use es_utils::catalog_installer::{Host, Installer, Job, Place, Work};
use es_utils::downloads::Web;
use es_utils::host::Level;
use std::ffi::c_void;
use std::sync::LazyLock;

static INSTALLER: LazyLock<Installer> = LazyLock::new(Installer::default);

/// What the installer needs from the rest of ES. The functions can be called by any thread, and copy their texts.
#[repr(C)]
pub struct CatalogHost {
    web: WebData,
    log: unsafe extern "C" fn(Level, Text),
    translate: unsafe extern "C" fn(text: Text, out: *mut c_void, Append),
    place: unsafe extern "C" fn(place: Place, out: *mut c_void, Append),
    system_folders: unsafe extern "C" fn(out: *mut c_void, add: Append),
    /// 1 or 0, or -1 when the expression is wrong
    has_match: unsafe extern "C" fn(expression: Text, name: Text) -> i32,
}

// SAFETY: the functions can be called by any thread, and `web` has no context
unsafe impl Sync for CatalogHost {}

/// # Safety
/// `out` is a `Vec<Vec<u8>>`, and `data` points to `length` bytes.
unsafe extern "C" fn add_to_list(out: *mut c_void, data: *const u8, length: usize) {
    let mut text = Vec::new();
    // SAFETY: guaranteed by the caller
    unsafe {
        append_to_vec((&raw mut text).cast(), data, length);
        (*out.cast::<Vec<Vec<u8>>>()).push(text);
    }
}

// The texts are valid for the time of each call
impl Host for CatalogHost {
    fn log(&self, level: Level, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.log)(level, text.into()) }
    }

    fn translate(&self, text: &str) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: see above, and `out` is a `Vec<u8>`
        unsafe {
            (self.translate)(text.as_bytes().into(), (&raw mut out).cast(), append_to_vec);
        }
        out
    }

    fn place(&self, place: Place) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `out` is a `Vec<u8>`
        unsafe { (self.place)(place, (&raw mut out).cast(), append_to_vec) };
        out
    }

    fn system_folders(&self) -> Vec<Vec<u8>> {
        let mut out: Vec<Vec<u8>> = Vec::new();
        // SAFETY: `out` is what `add_to_list` expects
        unsafe { (self.system_folders)((&raw mut out).cast(), add_to_list) };
        out
    }

    fn web(&self) -> Box<dyn Web + '_> {
        Box::new(Requests(&self.web))
    }

    fn core_library(&self, id: &[u8]) -> Vec<u8> {
        retroarch::library(id)
    }

    fn has_match(&self, expression: &[u8], name: &[u8]) -> Option<bool> {
        // SAFETY: see above
        match unsafe { (self.has_match)(expression.into(), name.into()) } {
            -1 => None,
            found => Some(found != 0),
        }
    }
}

/// Downloads the catalog and gives it, or the error that the player reads.
///
/// # Safety
/// The functions of `reader` accept its `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_fetch(
    host: &'static CatalogHost,
    reader: &CatalogReader,
) -> bool {
    // SAFETY: guaranteed by the caller
    let result = INSTALLER.fetch(host, &mut |catalog| unsafe { give(catalog, reader) });
    if let Err(error) = &result {
        // SAFETY: guaranteed by the caller; it copies the text
        unsafe { (reader.set_error)(reader.out, error.as_slice().into()) }
    }
    result.is_ok()
}

/// Gives what ES installed.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_installed(
    host: &'static CatalogHost,
    out: *mut c_void,
    add: AddInstalled,
) {
    // SAFETY: guaranteed by the caller
    unsafe { give_installed(&INSTALLER.installed(host).all(), out, add) }
}

/// Before ES reads `es_systems_*.cfg`, that have the paths of the emulators.
#[no_mangle]
pub extern "C" fn es_catalog_follow_moved_folder(host: &'static CatalogHost) {
    INSTALLER.follow_moved_folder(host);
}

#[no_mangle]
pub extern "C" fn es_catalog_has_flatpak(host: &'static CatalogHost) -> bool {
    INSTALLER.has_flatpak(host)
}

/// The kind and the version are those of what ES installed, if `is_installed`.
///
/// # Safety
/// The texts and the lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_emulator_state(
    host: &'static CatalogHost,
    builds: List<BuildData>,
    binaries: Texts,
    is_installed: bool,
    kind: Text,
    version: Text,
) -> State {
    // SAFETY: guaranteed by the caller
    let (builds, binaries) = unsafe { (builds.get(), binaries.get()) };
    let builds = builds.iter().map(|build| {
        let kind = kind_of(build).unwrap_or(Kind::AppImage);
        // SAFETY: guaranteed by the caller
        unsafe { (kind, build.version.get(), build.reference.get()) }
    });
    // SAFETY: guaranteed by the caller
    let installed = is_installed.then(|| unsafe { (kind.get(), version.get()) });
    INSTALLER.emulator_state(host, &builds.collect::<Vec<_>>(), &binaries, installed)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_state(
    host: &'static CatalogHost,
    id: Text,
    version: Text,
    is_installed: bool,
    installed_version: Text,
) -> State {
    // SAFETY: guaranteed by the caller
    unsafe {
        let installed = is_installed.then(|| installed_version.get());
        INSTALLER.core_state(host, id.get(), version.get(), installed)
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_has_own_files(host: &'static CatalogHost, id: Text) -> bool {
    // SAFETY: guaranteed by the caller
    INSTALLER.has_own_files(host, unsafe { id.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_lacks_visual_cpp(host: &'static CatalogHost, id: Text) -> bool {
    // SAFETY: guaranteed by the caller
    INSTALLER.lacks_visual_cpp(host, unsafe { id.get() })
}

/// Does a work, that can take minutes. `report` receives what to show while it goes on and, if it fails, `append`
/// receives the error that the player reads.
///
/// # Safety
/// The text is valid, `report` accepts `out`, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_work(
    host: &'static CatalogHost,
    work: Work,
    id: Text,
    out: *mut c_void,
    report: Append,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (id, mut report) = unsafe { (id.get(), sink(out, report)) };
    let mut job = Job {
        installer: &INSTALLER,
        host,
        report: &mut report,
    };
    let result = job.run(work, id);
    if let Err(text) = &result {
        // SAFETY: guaranteed by the caller
        unsafe { sink(error, append)(text) }
    }
    result.is_ok()
}
