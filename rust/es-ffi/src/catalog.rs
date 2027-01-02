//! The catalog of the emulators and of the cores, and the last release of ES.

use crate::list::List;
use crate::settings_page::Label;
use crate::text::{sink, Append, Text, Texts};
use es_utils::catalog::{
    self, is_safe_id, read_installed, write_installed, Build, Catalog, Installed, Kind, State,
};
use es_utils::json::Json;
use es_utils::json_view::View;
use es_utils::release::{self, compare, Offer, Release};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

fn views(texts: &[&[u8]]) -> Vec<Text> {
    texts.iter().map(|&text| text.into()).collect()
}

/// `kind` is an `EsBuildKind`.
#[repr(C)]
pub struct BuildData {
    kind: i32,
    url: Text,
    pub(crate) version: Text,
    sha256: Text,
    size: u64,
    program: Text,
    portable_mark: Text,
    pub(crate) reference: Text,
    remote: Text,
}

impl From<&Build<'_>> for BuildData {
    fn from(build: &Build) -> Self {
        Self {
            kind: build.kind as i32,
            url: build.url.into(),
            version: build.version.into(),
            sha256: build.sha256.into(),
            size: build.size,
            program: build.program.into(),
            portable_mark: build.portable_mark.into(),
            reference: build.reference.into(),
            remote: build.remote.into(),
        }
    }
}

/// The texts and the lists are only valid during the call that gives them.
#[repr(C)]
pub struct EmulatorData {
    id: Text,
    name: Text,
    description: Text,
    homepage: Text,
    license: Text,
    logo: Text,
    systems: Texts,
    binaries: Texts,
    builds: List<BuildData>,
}

/// The texts and the list are only valid during the call that gives them.
#[repr(C)]
pub struct CoreData {
    id: Text,
    name: Text,
    description: Text,
    systems: Texts,
    url: Text,
    version: Text,
}

/// What receives a catalog
#[repr(C)]
pub struct CatalogReader {
    pub(crate) out: *mut c_void,
    add_emulator: unsafe extern "C" fn(out: *mut c_void, emulator: &EmulatorData),
    add_core: unsafe extern "C" fn(out: *mut c_void, core: &CoreData),
    set_core_info: unsafe extern "C" fn(out: *mut c_void, url: Text),
    pub(crate) set_error: unsafe extern "C" fn(out: *mut c_void, error: Text),
}

/// # Safety
/// The functions of `reader` accept its `out`.
pub(crate) unsafe fn give(catalog: &Catalog, reader: &CatalogReader) {
    for emulator in &catalog.emulators {
        let (systems, binaries) = (views(&emulator.systems), views(&emulator.binaries));
        let builds: Vec<_> = emulator.builds.iter().map(BuildData::from).collect();
        let data = EmulatorData {
            id: emulator.id.into(),
            name: emulator.name.into(),
            description: emulator.description.into(),
            homepage: emulator.homepage.into(),
            license: emulator.license.into(),
            logo: emulator.logo.as_slice().into(),
            systems: systems.as_slice().into(),
            binaries: binaries.as_slice().into(),
            builds: builds.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; it copies the texts
        unsafe { (reader.add_emulator)(reader.out, &data) }
    }
    for core in &catalog.cores {
        let systems = views(&core.systems);
        let data = CoreData {
            id: core.id.into(),
            name: core.name.into(),
            description: core.description.into(),
            systems: systems.as_slice().into(),
            url: core.url.into(),
            version: core.version.into(),
        };
        // SAFETY: guaranteed by the caller; it copies the texts
        unsafe { (reader.add_core)(reader.out, &data) }
    }
    // SAFETY: guaranteed by the caller; it copies the text
    unsafe { (reader.set_core_info)(reader.out, catalog.core_info.into()) }
}

/// Gives what a computer with this architecture can start, or the error. `url` is the address of the catalog.
///
/// # Safety
/// The texts are valid, and the functions of `reader` accept its `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_read(
    json: Text,
    architecture: Text,
    url: Text,
    reader: &CatalogReader,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (json, architecture, url) = unsafe { (json.get(), architecture.get(), url.get()) };
    let json = Json::parse(json).ok();
    let architecture = String::from_utf8_lossy(architecture);
    match Catalog::read(json.as_ref().map(View::root), &architecture, url) {
        // SAFETY: guaranteed by the caller
        Ok(catalog) => unsafe { give(&catalog, reader) },
        Err(error) => {
            // SAFETY: guaranteed by the caller; it copies the text
            unsafe { (reader.set_error)(reader.out, error.as_bytes().into()) }
            return false;
        }
    }
    true
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_is_safe_id(id: Text) -> bool {
    // SAFETY: guaranteed by the caller
    is_safe_id(unsafe { id.get() })
}

/// The texts and the list are only valid during the call that gives them.
#[repr(C)]
pub struct InstalledData {
    is_core: bool,
    id: Text,
    kind: Text,
    version: Text,
    path: Text,
    reference: Text,
    command: Texts,
}

pub type AddInstalled = unsafe extern "C" fn(out: *mut c_void, item: &InstalledData);

/// # Safety
/// `add` accepts `out`.
pub(crate) unsafe fn give_installed(items: &[Installed], out: *mut c_void, add: AddInstalled) {
    for item in items {
        let command = views(&item.command);
        let data = InstalledData {
            is_core: item.is_core,
            id: item.id.into(),
            kind: item.kind.into(),
            version: item.version.into(),
            path: item.path.into(),
            reference: item.reference.into(),
            command: command.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_installed_read(json: Text, out: *mut c_void, add: AddInstalled) {
    // SAFETY: guaranteed by the caller
    if let Ok(json) = Json::parse(unsafe { json.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { give_installed(&read_installed(View::root(&json)), out, add) }
    }
}

/// # Safety
/// The list and its texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_installed_write(
    items: List<InstalledData>,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let items = unsafe { items.get() }.iter();
    // SAFETY: guaranteed by the caller
    let items = items.map(|item| unsafe {
        Installed {
            is_core: item.is_core,
            id: item.id.get(),
            kind: item.kind.get(),
            version: item.version.get(),
            path: item.path.get(),
            reference: item.reference.get(),
            command: item.command.get(),
        }
    });
    let text = write_installed(&items.collect::<Vec<_>>());
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// The texts are only valid during the call that gives them.
#[repr(C)]
pub struct ReleaseData {
    version: Text,
    tag: Text,
    date: Text,
    page: Text,
}

/// The texts are only valid during the call that gives them.
#[repr(C)]
pub struct PackageData {
    platform: Text,
    file: Text,
    sha256: Text,
    size: u64,
}

/// What receives a release
#[repr(C)]
pub struct ReleaseReader {
    out: *mut c_void,
    set_release: unsafe extern "C" fn(out: *mut c_void, release: &ReleaseData),
    add_package: unsafe extern "C" fn(out: *mut c_void, package: &PackageData),
    set_error: unsafe extern "C" fn(out: *mut c_void, error: Text),
}

/// Gives the release, then its packages, or the error.
///
/// # Safety
/// The functions of `reader` accept its `out`.
pub(crate) unsafe fn give_release(
    release: &Result<Release, Vec<u8>>,
    reader: &ReleaseReader,
) -> bool {
    let release = match release {
        Ok(release) => release,
        Err(error) => {
            // SAFETY: guaranteed by the caller; it copies the text
            unsafe { (reader.set_error)(reader.out, error.as_slice().into()) }
            return false;
        }
    };
    let data = ReleaseData {
        version: release.version.as_slice().into(),
        tag: release.tag.as_slice().into(),
        date: release.date.as_slice().into(),
        page: release.page.as_slice().into(),
    };
    // SAFETY: guaranteed by the caller; it copies the texts
    unsafe { (reader.set_release)(reader.out, &data) }
    for (platform, package) in &release.packages {
        let data = PackageData {
            platform: platform.as_slice().into(),
            file: package.file.as_slice().into(),
            sha256: package.sha256.as_slice().into(),
            size: package.size,
        };
        // SAFETY: guaranteed by the caller; it copies the texts
        unsafe { (reader.add_package)(reader.out, &data) }
    }
    true
}

/// Less than 0 when `a` is before `b`, 0 when they are the same version.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_version_compare(a: Text, b: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { compare(a.get(), b.get()) as i32 }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_update_can_go_back(is_stable_channel: bool, installed: Text) -> bool {
    // SAFETY: guaranteed by the caller
    release::can_go_back(is_stable_channel, unsafe { installed.get() })
}

/// What to do with the latest version of the channel.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_update_offer(
    latest: Text,
    installed: Text,
    is_stable_channel: bool,
) -> Offer {
    // SAFETY: guaranteed by the caller
    unsafe { release::offer(latest.get(), installed.get(), is_stable_channel) }
}

pub(crate) fn kind_of(build: &BuildData) -> Option<Kind> {
    match build.kind {
        0 => Some(Kind::AppImage),
        1 => Some(Kind::Archive),
        2 => Some(Kind::Flatpak),
        _ => None,
    }
}

/// The place of the build ES would install, or -1 when there is none.
///
/// # Safety
/// The list and its texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_preferred_build(
    builds: List<BuildData>,
    flatpak_available: bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let builds = unsafe { builds.get() };
    let kinds: Vec<Kind> = builds
        .iter()
        .map(|build| kind_of(build).unwrap_or(Kind::AppImage))
        .collect();
    match catalog::preferred_build(&kinds, flatpak_available) {
        Some(index) => index as i32,
        None => -1,
    }
}

/// The type name of a build kind, or an empty text when it is not one.
///
/// # Safety
/// The kind is an `EsBuildKind`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_type_name(kind: i32) -> Text {
    let kind = match kind {
        0 => Kind::AppImage,
        1 => Kind::Archive,
        2 => Kind::Flatpak,
        _ => return b"".as_slice().into(),
    };
    catalog::type_name(kind).into()
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_architecture(machine: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let machine = unsafe { machine.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&catalog::normalize_architecture(machine)) }
}

type Say = unsafe extern "C" fn(context: *mut c_void, piece: Label);

unsafe fn pieces(context: *mut c_void, say: Say) -> impl FnMut(Shown) {
    // SAFETY: guaranteed by the caller
    move |piece: Shown| unsafe { say(context, piece.into()) }
}

/// The question before removing an emulator that keeps its own files.
///
/// # Safety
/// The text is valid and `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_remove_question(name: Text, context: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    catalog::remove_question(name, &mut out);
}

/// What the list of the catalog says when it is empty.
///
/// # Safety
/// The texts are valid and `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_empty_text(
    has_catalog: bool,
    error: Text,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let error = unsafe { error.get() };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    catalog::empty_catalog(has_catalog, error, &mut out);
}

/// Whether a content type belongs to the page of the catalog.
#[no_mangle]
pub extern "C" fn es_catalog_is_emulator_content(content_type: i32) -> bool {
    catalog::is_emulator_content(content_type)
}

/// The version line of a core.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_subtitle(
    id: Text,
    version: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (id, version) = unsafe { (id.get(), version.get()) };
    let subtitle = catalog::core_subtitle(id, version);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&subtitle) }
}

/// Writes the message that explains why an emulator or a core cannot be changed here. False if choices apply.
///
/// # Safety
/// `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_open_text(
    state: State,
    has_build: bool,
    is_core: bool,
    context: *mut c_void,
    say: Say,
) -> bool {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    catalog::open_text(state, has_build, is_core, &mut out)
}
