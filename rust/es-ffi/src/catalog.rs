//! The catalog of the emulators and of the cores, and the last release of ES.

use crate::list::List;
use crate::settings_page::Label;
use crate::text::{sink, Append, ByValue, Text, Texts};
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
    version: Text,
    sha256: Text,
    size: u64,
    program: Text,
    portable_mark: Text,
    reference: Text,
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
    out: *mut c_void,
    add_emulator: unsafe extern "C" fn(out: *mut c_void, emulator: &EmulatorData),
    add_core: unsafe extern "C" fn(out: *mut c_void, core: &CoreData),
    set_core_info: unsafe extern "C" fn(out: *mut c_void, url: Text),
    set_error: unsafe extern "C" fn(out: *mut c_void, error: Text),
}

/// # Safety
/// The functions of `reader` accept its `out`.
unsafe fn give(catalog: &Catalog, reader: &CatalogReader) {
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

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_installed_read(
    json: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, item: &InstalledData),
) {
    // SAFETY: guaranteed by the caller
    let Ok(json) = Json::parse(unsafe { json.get() }) else {
        return;
    };
    for item in read_installed(View::root(&json)) {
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

fn kind_of(build: &BuildData) -> Option<Kind> {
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

/// # Safety
/// The list and its texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_emulator_state(
    builds: List<BuildData>,
    has_installed: bool,
    installed_type: Text,
    installed_version: Text,
    flatpak_available: bool,
    found_in_path: bool,
) -> State {
    // SAFETY: guaranteed by the caller
    let builds = unsafe { builds.get() };
    // SAFETY: guaranteed by the caller
    let (installed_type, installed_version) =
        unsafe { (installed_type.get(), installed_version.get()) };
    let builds: Vec<(Kind, &[u8])> = builds
        .iter()
        .map(|build| {
            let kind = kind_of(build).unwrap_or(Kind::AppImage);
            // SAFETY: guaranteed by the caller; the text lives as long as the list
            let version = unsafe { build.version.get() };
            (kind, version)
        })
        .collect();
    let installed = has_installed.then_some((installed_type, installed_version));
    catalog::emulator_state(&builds, installed, flatpak_available, found_in_path)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_state(
    has_installed: bool,
    installed_version: Text,
    core_version: Text,
    found_in_system: bool,
) -> State {
    // SAFETY: guaranteed by the caller
    let (installed_version, core_version) =
        unsafe { (installed_version.get(), core_version.get()) };
    let installed = has_installed.then_some(installed_version);
    catalog::core_state(installed, core_version, found_in_system)
}

/// The address of the catalog: the setting when it is not empty.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_url(setting: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let url = catalog::catalog_url(unsafe { setting.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&url) }
}

/// The Flatpak repository address.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub extern "C" fn es_catalog_flathub_repo(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(catalog::FLATHUB_REPO) }
}

/// The name of a file downloaded from an address.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_file_name_of_url(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let name = catalog::file_name_of_url(unsafe { url.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name) }
}

/// The file where ES records what it installed.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_installed_path(
    emulators: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::installed_path(unsafe { emulators.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// The folder of an installed emulator, and the command after its folder moved.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_installed_emulator_path(
    emulators: Text,
    id: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::installed_emulator_path(unsafe { emulators.get() }, unsafe { id.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// The command of an installed emulator after its folder moved. False if the command was not under the old folder.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_moved_command(
    command: Text,
    old_path: Text,
    new_path: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let (command, old_path, new_path) = unsafe { (command.get(), old_path.get(), new_path.get()) };
    let moved = catalog::moved_command(command, old_path, new_path);
    if let Some(command) = &moved {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(command) }
    }
    moved.is_some()
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_downloads_path(cache: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let path = catalog::downloads_path(unsafe { cache.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_flatpak_user_path(
    data_home: Text,
    home: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::flatpak_user_path(unsafe { data_home.get() }, unsafe { home.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_flatpak_app_path(
    root: Text,
    reference: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::flatpak_app_path(unsafe { root.get() }, unsafe { reference.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_download_path(
    downloads: Text,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::core_download_path(unsafe { downloads.get() }, unsafe { file.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_staging_path(
    downloads: Text,
    id: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::core_staging_path(unsafe { downloads.get() }, unsafe { id.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_target_path(
    cores: Text,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::core_target_path(unsafe { cores.get() }, unsafe { file.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_info_path(
    cores: Text,
    id: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::core_info_path(unsafe { cores.get() }, unsafe { id.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_info_archive(
    downloads: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::core_info_archive(unsafe { downloads.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_archive_entry(name: Text, file: Text) -> bool {
    // SAFETY: guaranteed by the caller
    catalog::core_archive_entry(unsafe { name.get() }, unsafe { file.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_info_entry(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    catalog::core_info_entry(unsafe { name.get() })
}

/// # Safety
/// The text is valid, and `append` accepts `out`. False if the folder is not one of a distribution triplet.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_extra_dir(
    path: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let dir = catalog::core_extra_dir(unsafe { path.get() });
    if let Some(dir) = &dir {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(dir) }
    }
    dir.is_some()
}

/// # Safety
/// The texts are valid, and `exists` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_found(
    file: Text,
    dirs: Texts,
    context: *mut c_void,
    exists: unsafe extern "C" fn(context: *mut c_void, path: Text) -> bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (file, dirs) = unsafe { (file.get(), dirs.get()) };
    catalog::core_found(file, &dirs, |path| {
        // SAFETY: guaranteed by the caller
        unsafe { exists(context, path.into()) }
    })
}

/// # Safety
/// The lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_found_system(
    binaries_found: *const u8,
    binaries_count: usize,
    flatpaks_found: *const u8,
    flatpaks_count: usize,
) -> bool {
    let binaries = if binaries_count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(binaries_found, binaries_count) }
    };
    let flatpaks = if flatpaks_count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(flatpaks_found, flatpaks_count) }
    };
    let binaries: Vec<bool> = binaries.iter().map(|found| *found != 0).collect();
    let flatpaks: Vec<bool> = flatpaks.iter().map(|found| *found != 0).collect();
    catalog::found_system(&binaries, &flatpaks)
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_emulator_download_path(
    downloads: Text,
    id: Text,
    url: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (downloads, id, url) = unsafe { (downloads.get(), id.get(), url.get()) };
    let path = catalog::emulator_download_path(downloads, id, url);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_emulator_staging_path(
    emulators: Text,
    id: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::emulator_staging_path(unsafe { emulators.get() }, unsafe { id.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_emulator_target_path(
    emulators: Text,
    id: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::emulator_target_path(unsafe { emulators.get() }, unsafe { id.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_program_pattern(
    is_archive: bool,
    archive_program: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let pattern = catalog::program_pattern(is_archive, unsafe { archive_program.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(pattern) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_emulator_program_path(
    target: Text,
    relative: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = catalog::emulator_program_path(unsafe { target.get() }, unsafe { relative.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The lists are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_system_roots(
    config_dir: Text,
    es_path: Text,
    config_paths: Texts,
    data_paths: Texts,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (config_dir, es_path, config_paths, data_paths) = unsafe {
        (
            config_dir.get(),
            es_path.get(),
            config_paths.get(),
            data_paths.get(),
        )
    };
    for root in catalog::system_roots(config_dir, es_path, &config_paths, &data_paths) {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, add)(&root) }
    }
}

/// Whether the Microsoft Visual C++ installer succeeded or needs a restart.
#[no_mangle]
pub extern "C" fn es_catalog_visual_cpp_succeeded(code: i32) -> bool {
    catalog::visual_cpp_succeeded(code)
}

/// Whether an entry of a ZIP archive can be extracted into a folder.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_zip_entry_allowed(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    catalog::zip_entry_allowed(name)
}

type Say = unsafe extern "C" fn(context: *mut c_void, piece: Label);

unsafe fn pieces(context: *mut c_void, say: Say) -> impl FnMut(Shown) {
    // SAFETY: guaranteed by the caller
    move |piece: Shown| unsafe { say(context, piece.into()) }
}

/// Whether an emulator can be changed on this computer, or why not.
#[no_mangle]
pub extern "C" fn es_catalog_emulator_open(state: State, has_build: bool) -> catalog::OpenAction {
    catalog::emulator_open(state, has_build)
}

/// Whether a core can be changed on this computer, or why not.
#[no_mangle]
pub extern "C" fn es_catalog_core_open(state: State) -> catalog::OpenAction {
    catalog::core_open(state)
}

/// The message of an emulator that cannot be changed here.
///
/// # Safety
/// `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_emulator_open_text(
    ByValue(action): ByValue<catalog::OpenAction>,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    catalog::emulator_open_text(action, &mut out);
}

/// The message of a core that cannot be changed here.
///
/// # Safety
/// `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_catalog_core_open_text(
    ByValue(action): ByValue<catalog::OpenAction>,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(context, say) };
    catalog::core_open_text(action, &mut out);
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
