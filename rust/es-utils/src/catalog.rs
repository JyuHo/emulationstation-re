//! The catalog of the emulators and of the cores that ES can install, and the list of those that it installed. What
//! could leave its folder, or be installed without being checked, is left out.

use crate::emulator_folder::is_portable_mark;
use crate::json::{Json, Value};
use crate::json_view::View;
use crate::path::{file_name, generic};
use crate::settings_page::{tr, Label};
use crate::theme_page::Shown;

const FORMAT: i64 = 1;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    AppImage,
    Archive,
    Flatpak,
}

pub struct Build<'a> {
    pub kind: Kind,
    pub url: &'a [u8],
    pub version: &'a [u8],
    pub sha256: &'a [u8],
    pub size: u64,
    /// For an archive: what finds the program in it
    pub program: &'a [u8],
    /// What makes it keep its settings in its folder: a file, or a folder if it ends with `/`. Empty if nothing does.
    pub portable_mark: &'a [u8],
    /// For a Flatpak: its identifier, and where it comes from
    pub reference: &'a [u8],
    pub remote: &'a [u8],
}

pub struct Emulator<'a> {
    pub id: &'a [u8],
    pub name: &'a [u8],
    pub description: &'a [u8],
    pub homepage: &'a [u8],
    pub license: &'a [u8],
    pub logo: Vec<u8>,
    pub systems: Vec<&'a [u8]>,
    /// The programs that the emulator has when the system installed it
    pub binaries: Vec<&'a [u8]>,
    /// For this computer, the best one first. Never empty.
    pub builds: Vec<Build<'a>>,
}

pub struct Core<'a> {
    pub id: &'a [u8],
    pub name: &'a [u8],
    pub description: &'a [u8],
    pub systems: Vec<&'a [u8]>,
    pub url: &'a [u8],
    pub version: &'a [u8],
}

/// Sorted by name
#[derive(Default)]
pub struct Catalog<'a> {
    pub emulators: Vec<Emulator<'a>>,
    pub cores: Vec<Core<'a>>,
    /// The archive of the files that describe the cores
    pub core_info: &'a [u8],
}

/// Identifiers are used in paths and in commands
pub fn is_safe_id(id: &[u8]) -> bool {
    let is_safe = |byte: &u8| byte.is_ascii_alphanumeric() || b"_-.".contains(byte);
    (1..=128).contains(&id.len()) && !b".-".contains(&id[0]) && id.iter().all(is_safe)
}

fn is_https(url: &[u8]) -> bool {
    url.starts_with(b"https://")
}

fn texts(list: View<'_>) -> Vec<&[u8]> {
    let texts = list.items().filter(|item| item.is_text());
    texts.map(View::text).collect()
}

/// A logo can be next to the catalog
fn full_address(url: &[u8], catalog: &[u8]) -> Vec<u8> {
    let has = |part: &[u8]| url.windows(part.len()).any(|other| other == part);
    if is_https(url) {
        return url.to_vec();
    }
    let slash = catalog.iter().rposition(|&byte| byte == b'/');
    match slash {
        Some(slash) if !url.is_empty() && !has(b"://") && !has(b"..") => {
            [&catalog[..=slash], url].concat()
        }
        _ => Vec::new(),
    }
}

fn build(json: View<'_>) -> Option<Build<'_>> {
    let text = |name| json.get(name).text();
    let kind = match text("type") {
        b"flatpak" => Kind::Flatpak,
        b"appimage" => Kind::AppImage,
        b"archive" => Kind::Archive,
        _ => return None, // from a later version of ES
    };
    let mut build = Build {
        kind,
        url: b"",
        version: b"",
        sha256: b"",
        size: 0,
        program: b"",
        portable_mark: b"",
        reference: b"",
        remote: b"",
    };
    if kind == Kind::Flatpak {
        build.reference = text("ref");
        build.remote = match text("remote") {
            b"" => b"flathub",
            remote => remote,
        };
        return (is_safe_id(build.reference) && is_safe_id(build.remote)).then_some(build);
    }
    build.url = text("url");
    build.version = text("version");
    build.sha256 = text("sha256");
    build.size = json.get("size").integer().unwrap_or(0);
    build.program = text("exec");
    build.portable_mark = Some(text("portable"))
        .filter(|mark| is_portable_mark(mark))
        .unwrap_or_default();
    let is_complete = kind != Kind::Archive || !build.program.is_empty();
    let can_be_checked = is_https(build.url) && build.sha256.len() == 64;
    (is_complete && can_be_checked).then_some(build)
}

/// Whatever the case: `melonDS` is not after all the capitals
fn sort_key(name: &[u8]) -> Vec<u8> {
    name.to_ascii_lowercase()
}

fn emulator<'a>(json: View<'a>, architecture: &str, url: &[u8]) -> Emulator<'a> {
    let text = |name| json.get(name).text();
    let mut binaries = texts(json.get("binaries"));
    binaries.retain(|name| is_safe_id(name));
    let builds = json.get("builds").get(architecture).items();
    Emulator {
        id: text("id"),
        name: text("name"),
        description: text("description"),
        homepage: text("homepage"),
        license: text("license"),
        logo: full_address(text("logo"), url),
        systems: texts(json.get("systems")),
        binaries,
        builds: builds.filter_map(build).collect(),
    }
}

fn core<'a>(json: View<'a>, architecture: &str) -> Core<'a> {
    let text = |name| json.get(name).text();
    let build = json.get("builds").get(architecture);
    Core {
        id: text("id"),
        name: text("name"),
        description: text("description"),
        systems: texts(json.get("systems")),
        url: build.get("url").text(),
        version: build.get("version").text(),
    }
}

impl<'a> Catalog<'a> {
    /// What this computer can start, from the document if it can be read. `url` is the address of the catalog. The
    /// error is a sentence for the player.
    pub fn read(root: Option<View<'a>>, architecture: &str, url: &[u8]) -> Result<Self, String> {
        let root = root.filter(|root| root.is_object());
        let root = root.ok_or("not a JSON object")?;
        match root.get("format").integer() {
            None => return Err("no format".to_string()),
            Some(FORMAT) => {}
            Some(format) => return Err(format!("unsupported catalog format {format}")),
        }
        let has_name = |id: &[u8], name: &[u8]| is_safe_id(id) && !name.is_empty();
        let mut catalog = Self::default();
        for json in root.get("standalone").items() {
            let new = emulator(json, architecture, url);
            let is_known = catalog.emulators.iter().any(|other| other.id == new.id);
            if has_name(new.id, new.name) && !is_known && !new.builds.is_empty() {
                catalog.emulators.push(new);
            }
        }
        let cores = root.get("cores");
        catalog.core_info = Some(cores.get("info").text())
            .filter(|url| is_https(url))
            .unwrap_or_default();
        for json in cores.get("items").items() {
            let new = core(json, architecture);
            let is_known = catalog.cores.iter().any(|other| other.id == new.id);
            if has_name(new.id, new.name) && !is_known && is_https(new.url) {
                catalog.cores.push(new);
            }
        }
        catalog
            .emulators
            .sort_by_cached_key(|emulator| sort_key(emulator.name));
        catalog.cores.sort_by_cached_key(|core| sort_key(core.name));
        Ok(catalog)
    }
}

/// An emulator or a core that ES installed
#[derive(Debug, PartialEq, Eq)]
pub struct Installed<'a> {
    pub is_core: bool,
    pub id: &'a [u8],
    pub kind: &'a [u8],
    pub version: &'a [u8],
    /// Empty for a Flatpak
    pub path: &'a [u8],
    /// For a Flatpak
    pub reference: &'a [u8],
    /// The command that starts it, empty for a core
    pub command: Vec<&'a [u8]>,
}

const LISTS: [(bool, &str); 2] = [(false, "emulators"), (true, "cores")];

/// What is in `installed.json`. The last one with an identifier is the right one.
pub fn read_installed(root: View<'_>) -> Vec<Installed<'_>> {
    let mut found = Vec::new();
    for (is_core, list) in LISTS {
        let items = root.get(list).fields();
        let items = items.filter(|item| item.is_object() && is_safe_id(item.name()));
        found.extend(items.map(|item| Installed {
            is_core,
            id: item.name(),
            kind: item.get("type").text(),
            version: item.get("version").text(),
            path: item.get("path").text(),
            reference: item.get("ref").text(),
            command: texts(item.get("command")),
        }));
    }
    found
}

pub fn write_installed(items: &[Installed]) -> Vec<u8> {
    let mut json = Json::new();
    let format = json.get_or_add(0, b"format");
    json.set(format, Value::Integer(FORMAT));
    for (is_core, list) in LISTS {
        let list = json.get_or_add(0, list.as_bytes());
        json.set(list, Value::Object(Vec::new()));
        for item in items.iter().filter(|item| item.is_core == is_core) {
            let entry = json.get_or_add(list, item.id);
            for (name, text, is_needed) in [
                ("type", item.kind, true),
                ("version", item.version, true),
                ("path", item.path, false),
                ("ref", item.reference, false),
            ] {
                if is_needed || !text.is_empty() {
                    let field = json.get_or_add(entry, name.as_bytes());
                    json.set(field, Value::Text(text.to_vec()));
                }
            }
            for argument in &item.command {
                let command = json.get_or_add(entry, b"command");
                let argument_node = json.push(command);
                json.set(argument_node, Value::Text(argument.to_vec()));
            }
        }
    }
    let mut text = json.to_text(0, Some(2));
    text.push(b'\n');
    text
}

/// The type name that `installed.json` and `es_systems_*.cfg` use for a build.
pub fn type_name(kind: Kind) -> &'static [u8] {
    match kind {
        Kind::AppImage => b"appimage",
        Kind::Archive => b"archive",
        Kind::Flatpak => b"flatpak",
    }
}

/// The place of the build ES would install: the first one this machine can handle.
pub fn preferred_build(kinds: &[Kind], flatpak_available: bool) -> Option<usize> {
    kinds
        .iter()
        .position(|kind| *kind != Kind::Flatpak || flatpak_available)
}

/// The machine architecture as `uname -m` reports it, in the names of the catalog.
pub fn normalize_architecture(machine: &[u8]) -> Vec<u8> {
    match machine {
        b"arm64" => b"aarch64".to_vec(),
        b"amd64" => b"x86_64".to_vec(),
        _ => machine.to_vec(),
    }
}

/// What ES can do with an emulator of the catalog.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum State {
    Available,
    Installed,
    UpdateAvailable,
    System,
}

/// The state of an emulator. `builds` are its builds for this machine, most preferred first; `installed`
/// is its type and version in `installed.json`. `found_in_path`: one of its programs is installed by the system.
pub fn emulator_state(
    builds: &[(Kind, &[u8])],
    installed: Option<(&[u8], &[u8])>,
    flatpak_available: bool,
    found_in_path: bool,
) -> State {
    let Some((installed_type, installed_version)) = installed else {
        return if found_in_path {
            State::System
        } else {
            State::Available
        };
    };
    // Flatpak updates its own applications
    if installed_type == b"flatpak" {
        return State::Installed;
    }
    let preferred = preferred_build(
        &builds.iter().map(|(kind, _)| *kind).collect::<Vec<_>>(),
        flatpak_available,
    );
    if let Some((kind, version)) = preferred.and_then(|index| builds.get(index)) {
        if type_name(*kind) == installed_type && *version != installed_version {
            return State::UpdateAvailable;
        }
    }
    State::Installed
}

/// The state of a core. `installed_version` is what `installed.json` has for it, when ES installed it.
pub fn core_state(
    installed_version: Option<&[u8]>,
    core_version: &[u8],
    found_in_system: bool,
) -> State {
    match installed_version {
        None if found_in_system => State::System,
        None => State::Available,
        Some(version) if version != core_version => State::UpdateAvailable,
        Some(_) => State::Installed,
    }
}

/// The catalog that ES uses when the setting is empty.
pub const DEFAULT_CATALOG_URL: &[u8] =
    b"https://raw.githubusercontent.com/JyuHo/es-re-catalog/main/catalog.json";
/// The repository that Flatpak installs come from.
pub const FLATHUB_REPO: &[u8] = b"https://dl.flathub.org/repo/flathub.flatpakrepo";

/// The address of the catalog: the setting when it is not empty.
pub fn catalog_url(setting: &[u8]) -> Vec<u8> {
    if setting.is_empty() {
        DEFAULT_CATALOG_URL.to_vec()
    } else {
        setting.to_vec()
    }
}

/// The name of a file downloaded from an address, without its query.
pub fn file_name_of_url(url: &[u8]) -> Vec<u8> {
    let name = file_name(url);
    match name.iter().position(|byte| *byte == b'?') {
        Some(query) => name[..query].to_vec(),
        None => name.to_vec(),
    }
}

/// The file where ES records what it installed.
pub fn installed_path(emulators: &[u8]) -> Vec<u8> {
    [emulators, b"/installed.json"].concat()
}

/// The folder of an installed emulator in the given folder.
pub fn installed_emulator_path(emulators: &[u8], id: &[u8]) -> Vec<u8> {
    [emulators, b"/", id].concat()
}

/// The command of an installed emulator when its folder was moved: the old folder is replaced by the new one.
pub fn moved_command(command: &[u8], old_path: &[u8], new_path: &[u8]) -> Option<Vec<u8>> {
    let prefix = [old_path, b"/"].concat();
    let rest = command.strip_prefix(prefix.as_slice())?;
    Some([new_path, b"/", rest].concat())
}

/// The cache folder of the catalog downloads.
pub fn downloads_path(cache: &[u8]) -> Vec<u8> {
    [cache, b"/catalog"].concat()
}

/// The folder that Flatpak uses for the user.
pub fn flatpak_user_path(data_home: &[u8], home: &[u8]) -> Vec<u8> {
    if data_home.is_empty() {
        [home, b"/.local/share/flatpak"].concat()
    } else {
        [data_home, b"/flatpak"].concat()
    }
}

/// The folder of a Flatpak application.
pub fn flatpak_app_path(root: &[u8], reference: &[u8]) -> Vec<u8> {
    [root, b"/app/", reference].concat()
}

/// The archive of a core in the downloads folder.
pub fn core_download_path(downloads: &[u8], file: &[u8]) -> Vec<u8> {
    [downloads, b"/", file, b".zip"].concat()
}

/// The staging folder where a core is extracted.
pub fn core_staging_path(downloads: &[u8], id: &[u8]) -> Vec<u8> {
    [downloads, b"/", id, b".core"].concat()
}

/// Where a core library is installed.
pub fn core_target_path(cores: &[u8], file: &[u8]) -> Vec<u8> {
    [cores, b"/", file].concat()
}

/// The `.info` file of a core.
pub fn core_info_path(cores: &[u8], id: &[u8]) -> Vec<u8> {
    [cores, b"/info/", id, b"_libretro.info"].concat()
}

/// The archive of the core information files.
pub fn core_info_archive(downloads: &[u8]) -> Vec<u8> {
    [downloads, b"/info.zip"].concat()
}

/// Whether an entry of the archive of a core is the library of that core.
pub fn core_archive_entry(name: &[u8], file: &[u8]) -> bool {
    name == file
}

/// Whether an entry of the core information archive is kept.
pub fn core_info_entry(name: &[u8]) -> bool {
    name.ends_with(b".info") && !name.contains(&b'/')
}

/// The extra libretro folder of a distribution triplet (Debian, Armbian).
pub fn core_extra_dir(path: &[u8]) -> Option<Vec<u8>> {
    if file_name(path).ends_with(b"-linux-gnu") {
        Some([path, b"/libretro"].concat())
    } else {
        None
    }
}

/// Whether a core is in one of these folders.
pub fn core_found(file: &[u8], dirs: &[&[u8]], exists: impl Fn(&[u8]) -> bool) -> bool {
    dirs.iter()
        .any(|dir| exists(&[*dir, b"/".as_slice(), file].concat()))
}

/// Whether an emulator is found outside ES: a program in PATH or a Flatpak that is installed.
pub fn found_system(binaries_found: &[bool], flatpaks_found: &[bool]) -> bool {
    binaries_found.iter().any(|found| *found) || flatpaks_found.iter().any(|found| *found)
}

/// The archive where an emulator is downloaded.
pub fn emulator_download_path(downloads: &[u8], id: &[u8], url: &[u8]) -> Vec<u8> {
    [downloads, b"/", id, b"-", &file_name_of_url(url)].concat()
}

/// The staging folder of an emulator, next to the current one.
pub fn emulator_staging_path(emulators: &[u8], id: &[u8]) -> Vec<u8> {
    [emulators, b"/", id, b".new"].concat()
}

/// Where an emulator is installed.
pub fn emulator_target_path(emulators: &[u8], id: &[u8]) -> Vec<u8> {
    [emulators, b"/", id].concat()
}

/// The pattern that finds the program of an emulator in its folder.
pub fn program_pattern(is_archive: bool, archive_program: &[u8]) -> &[u8] {
    if is_archive {
        archive_program
    } else {
        b"\\.AppImage$"
    }
}

/// The command of an installed emulator: its folder and the relative path of its program.
pub fn emulator_program_path(target: &[u8], relative: &[u8]) -> Vec<u8> {
    generic(&[target, b"/", relative].concat()).into_owned()
}

/// The folders where the emulators and cores may be configured.
pub fn system_roots<'a>(
    config_dir: &'a [u8],
    es_path: &'a [u8],
    config_paths: &[&'a [u8]],
    data_paths: &[&'a [u8]],
) -> Vec<Vec<u8>> {
    let mut roots = vec![config_dir.to_vec(), es_path.to_vec()];
    roots.extend(config_paths.iter().map(|path| path.to_vec()));
    roots.extend(data_paths.iter().map(|path| path.to_vec()));
    roots
}

/// Whether the installer of the Microsoft Visual C++ libraries succeeded, or they were already there or need a restart.
pub fn visual_cpp_succeeded(code: i32) -> bool {
    matches!(code, 0 | 1638 | 3010)
}

/// Whether an entry of a ZIP archive can be extracted into a folder: it has a name and does not lead out of it.
pub fn zip_entry_allowed(name: &[u8]) -> bool {
    !name.is_empty() && name[0] != b'/' && crate::path::stays_in_folder(name)
}

/// What opening an emulator or a core of the catalog does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum OpenAction {
    Choices,
    /// Installed by the distribution.
    System,
    /// Only a Flatpak can run here, and this machine has none.
    FlatpakOnly,
}

/// Whether the emulator can be installed or removed, or a message explains why not.
pub fn emulator_open(state: State, has_build: bool) -> OpenAction {
    if state == State::System {
        OpenAction::System
    } else if !has_build && state == State::Available {
        OpenAction::FlatpakOnly
    } else {
        OpenAction::Choices
    }
}

/// Whether a core can be installed or removed, or its distribution says it is managed elsewhere.
pub fn core_open(state: State) -> OpenAction {
    if state == State::System {
        OpenAction::System
    } else {
        OpenAction::Choices
    }
}

fn put(out: &mut dyn FnMut(Shown), text: &[u8]) {
    out(Shown {
        text,
        is_translated: false,
    });
}

fn say(out: &mut dyn FnMut(Shown), label: Label) {
    out(label.into());
}

/// The message of an emulator that cannot be changed here.
pub fn emulator_open_text(action: OpenAction, out: &mut dyn FnMut(Shown)) {
    match action {
        OpenAction::System => say(
            out,
            tr("This emulator is installed by your distribution. Update or remove it with your package manager."),
        ),
        OpenAction::FlatpakOnly => say(
            out,
            tr("On this machine, this emulator is only available as a Flatpak. Install Flatpak with your package manager first."),
        ),
        OpenAction::Choices => {}
    }
}

/// The message of a core that cannot be changed here.
pub fn core_open_text(action: OpenAction, out: &mut dyn FnMut(Shown)) {
    if action == OpenAction::System {
        say(
            out,
            tr("This core is installed by your distribution. Update or remove it with your package manager."),
        );
    }
}

/// The question before removing an emulator that keeps its own files.
pub fn remove_question(name: &[u8], out: &mut dyn FnMut(Shown)) {
    put(out, name);
    put(out, b"\n\n");
    say(
        out,
        tr("This emulator keeps settings, and maybe saves, in its folder. Keep them for the next time you install it?"),
    );
}

/// What the list of the catalog says when it is empty: no items, or the catalog could not be read.
pub fn empty_catalog(has_catalog: bool, error: &[u8], out: &mut dyn FnMut(Shown)) {
    if has_catalog {
        say(out, crate::installer_rows::empty_text());
    } else {
        say(out, tr("Cannot load the catalog"));
        put(out, b": ");
        put(out, error);
    }
}

/// Whether a content type belongs to the page of the catalog.
pub fn is_emulator_content(content_type: i32) -> bool {
    (6..=10).contains(&content_type)
}

/// The version line of a core: its name and its libretro file.
pub fn core_subtitle(id: &[u8], version: &[u8]) -> Vec<u8> {
    [id, b"_libretro  ", version].concat()
}

/// Writes the message that explains why an emulator or a core cannot be changed here. False if choices apply.
pub fn open_text(state: State, has_build: bool, is_core: bool, out: &mut dyn FnMut(Shown)) -> bool {
    let action = if is_core {
        core_open(state)
    } else {
        emulator_open(state, has_build)
    };
    if action == OpenAction::Choices {
        return false;
    }
    if is_core {
        core_open_text(action, out);
    } else {
        emulator_open_text(action, out);
    }
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn identifiers_cannot_leave_their_folder() {
        for id in ["mupen64plus_next", "org.DolphinEmu.dolphin-emu"] {
            assert!(is_safe_id(id.as_bytes()), "{id}");
        }
        for id in ["", "..", "-rf", "a/b", "a b", "a;b", "é"] {
            assert!(!is_safe_id(id.as_bytes()), "{id}");
        }
    }

    #[test]
    fn address_of_a_logo() {
        let full = |url: &str| {
            String::from_utf8(full_address(
                url.as_bytes(),
                b"https://a.org/x/catalog.json",
            ))
        };
        assert_eq!(full("logos/a.png").unwrap(), "https://a.org/x/logos/a.png");
        assert_eq!(full("https://b.org/a.png").unwrap(), "https://b.org/a.png");
        assert_eq!(full("http://b.org/a.png").unwrap(), "");
        assert_eq!(full("../a.png").unwrap(), "");
        assert_eq!(full("").unwrap(), "");
    }

    #[test]
    fn build_choice_and_states() {
        let appimage = Build {
            kind: Kind::AppImage,
            url: b"https://a",
            version: b"1",
            sha256: b"x",
            size: 1,
            program: b"",
            portable_mark: b"",
            reference: b"",
            remote: b"",
        };
        let flatpak = Build {
            kind: Kind::Flatpak,
            url: b"",
            version: b"",
            sha256: b"",
            size: 0,
            program: b"",
            portable_mark: b"",
            reference: b"org.a",
            remote: b"flathub",
        };
        assert_eq!(
            preferred_build(&[Kind::Flatpak, Kind::AppImage], false),
            Some(1)
        );
        assert_eq!(preferred_build(&[Kind::Flatpak], true), Some(0));
        assert_eq!(preferred_build(&[Kind::Flatpak], false), None);
        assert_eq!(type_name(Kind::AppImage), b"appimage");
        assert_eq!(type_name(Kind::Archive), b"archive");
        assert_eq!(type_name(Kind::Flatpak), b"flatpak");
        assert_eq!(normalize_architecture(b"arm64"), b"aarch64");
        assert_eq!(normalize_architecture(b"amd64"), b"x86_64");
        assert_eq!(normalize_architecture(b"riscv64"), b"riscv64");

        let builds = [
            (flatpak.kind, flatpak.version),
            (appimage.kind, appimage.version),
        ];
        assert_eq!(emulator_state(&builds, None, true, false), State::Available);
        assert_eq!(emulator_state(&builds, None, true, true), State::System);
        assert_eq!(
            emulator_state(&builds, Some((b"flatpak", b"")), false, false),
            State::Installed
        );
        assert_eq!(
            emulator_state(&builds, Some((b"appimage", b"1")), false, false),
            State::Installed
        );
        assert_eq!(
            emulator_state(&builds, Some((b"appimage", b"0")), false, false),
            State::UpdateAvailable
        );
        assert_eq!(
            emulator_state(&builds, Some((b"archive", b"0")), false, false),
            State::Installed
        );
        assert_eq!(core_state(None, b"1", false), State::Available);
        assert_eq!(core_state(None, b"1", true), State::System);
        assert_eq!(core_state(Some(b"1"), b"1", false), State::Installed);
        assert_eq!(core_state(Some(b"1"), b"2", false), State::UpdateAvailable);
    }

    #[test]
    fn installed_items_are_read_as_they_were_written() {
        let item = |is_core, id| Installed {
            is_core,
            id,
            kind: b"flatpak",
            version: b"",
            path: b"",
            reference: b"org.a",
            command: vec![b"flatpak", b"run"],
        };
        let items = [item(false, b"dolphin"), item(true, b"snes9x")];
        let json = Json::parse(&write_installed(&items)).unwrap();
        assert_eq!(read_installed(View::root(&json)), items);
    }
    #[test]
    fn paths_and_sources() {
        assert_eq!(
            catalog_url(b""),
            b"https://raw.githubusercontent.com/JyuHo/es-re-catalog/main/catalog.json"
        );
        assert_eq!(catalog_url(b"https://a/c.json"), b"https://a/c.json");
        assert_eq!(file_name_of_url(b"https://a/b/c.zip?x=1"), b"c.zip");
        assert_eq!(file_name_of_url(b"https://a/b/c.zip"), b"c.zip");
        assert_eq!(installed_path(b"/e"), b"/e/installed.json");
        assert_eq!(
            moved_command(
                b"/old/mupen64plus/core",
                b"/old/mupen64plus",
                b"/new/mupen64plus"
            ),
            Some(b"/new/mupen64plus/core".to_vec())
        );
        assert_eq!(
            moved_command(b"/other/core", b"/old/mupen64plus", b"/new"),
            None
        );
        assert_eq!(downloads_path(b"/cache"), b"/cache/catalog");
        assert_eq!(
            flatpak_user_path(b"", b"/home/me"),
            b"/home/me/.local/share/flatpak"
        );
        assert_eq!(flatpak_user_path(b"/data", b"/home/me"), b"/data/flatpak");
        assert_eq!(flatpak_app_path(b"/r", b"org.a"), b"/r/app/org.a");
        assert_eq!(core_download_path(b"/d", b"snes9x"), b"/d/snes9x.zip");
        assert_eq!(core_staging_path(b"/d", b"snes9x"), b"/d/snes9x.core");
        assert_eq!(core_target_path(b"/c", b"snes9x.so"), b"/c/snes9x.so");
        assert_eq!(
            core_info_path(b"/c", b"snes9x"),
            b"/c/info/snes9x_libretro.info"
        );
        assert_eq!(core_info_archive(b"/d"), b"/d/info.zip");
        assert!(core_archive_entry(b"snes9x.so", b"snes9x.so"));
        assert!(!core_archive_entry(b"other.so", b"snes9x.so"));
        assert!(core_info_entry(b"snes9x_libretro.info"));
        assert!(!core_info_entry(b"dir/a.info"));
        assert!(!core_info_entry(b"a.txt"));
        assert_eq!(
            core_extra_dir(b"/usr/lib/aarch64-linux-gnu"),
            Some(b"/usr/lib/aarch64-linux-gnu/libretro".to_vec())
        );
        assert_eq!(core_extra_dir(b"/usr/lib/other"), None);
        assert!(core_found(b"snes9x.so", &[b"/a", b"/b"], |p| p == b"/b/snes9x.so"));
        assert!(!core_found(b"snes9x.so", &[b"/a"], |_| false));
        assert!(found_system(&[false, true], &[]));
        assert!(found_system(&[], &[true]));
        assert!(!found_system(&[false], &[false]));
        assert_eq!(
            emulator_download_path(b"/d", b"dolphin", b"https://a/dolphin.AppImage?x"),
            b"/d/dolphin-dolphin.AppImage"
        );
        assert_eq!(emulator_staging_path(b"/e", b"dolphin"), b"/e/dolphin.new");
        assert_eq!(emulator_target_path(b"/e", b"dolphin"), b"/e/dolphin");
        assert_eq!(program_pattern(false, b"bin/x"), b"\\.AppImage$");
        assert_eq!(program_pattern(true, b"bin/x"), b"bin/x");
        assert_eq!(
            emulator_program_path(b"/e/dolphin", b"usr/bin/dolphin"),
            b"/e/dolphin/usr/bin/dolphin"
        );
        assert_eq!(
            system_roots(b"/config", b"/es", &[b"/a"], &[b"/b"]),
            [
                b"/config".to_vec(),
                b"/es".to_vec(),
                b"/a".to_vec(),
                b"/b".to_vec()
            ]
        );
    }
    #[test]
    fn installer_states() {
        assert!(visual_cpp_succeeded(0));
        assert!(visual_cpp_succeeded(1638));
        assert!(visual_cpp_succeeded(3010));
        assert!(!visual_cpp_succeeded(1));
        assert!(zip_entry_allowed(b"a/b"));
        assert!(!zip_entry_allowed(b""));
        assert!(!zip_entry_allowed(b"/etc/passwd"));
        assert!(!zip_entry_allowed(b"../x"));
        assert!(!zip_entry_allowed(b"a/../b"));
    }
    fn text(out: impl FnOnce(&mut dyn FnMut(Shown))) -> String {
        let mut bytes = Vec::new();
        let mut append = |piece: Shown| {
            if piece.is_translated {
                bytes.extend_from_slice(b"_");
            }
            bytes.extend_from_slice(piece.text);
        };
        out(&mut append);
        String::from_utf8(bytes).unwrap()
    }

    #[test]
    fn catalog_page_rules() {
        assert!(is_emulator_content(6));
        assert!(is_emulator_content(10));
        assert!(!is_emulator_content(5));
        assert!(!is_emulator_content(11));
        assert_eq!(emulator_open(State::System, true), OpenAction::System);
        assert_eq!(
            emulator_open(State::Available, false),
            OpenAction::FlatpakOnly
        );
        assert_eq!(emulator_open(State::Available, true), OpenAction::Choices);
        assert_eq!(
            emulator_open(State::UpdateAvailable, false),
            OpenAction::Choices
        );
        assert_eq!(core_open(State::System), OpenAction::System);
        assert_eq!(core_open(State::Installed), OpenAction::Choices);
        assert_eq!(
            text(|out| emulator_open_text(OpenAction::System, out)),
            "_This emulator is installed by your distribution. Update or remove it with your package manager."
        );
        assert_eq!(
            text(|out| emulator_open_text(OpenAction::FlatpakOnly, out)),
            "_On this machine, this emulator is only available as a Flatpak. Install Flatpak with your package manager first."
        );
        assert_eq!(
            text(|out| core_open_text(OpenAction::System, out)),
            "_This core is installed by your distribution. Update or remove it with your package manager."
        );
        assert_eq!(
            text(|out| remove_question(b"PPSSPP", out)),
            "PPSSPP\n\n_This emulator keeps settings, and maybe saves, in its folder. Keep them for the next time you install it?"
        );
        assert_eq!(text(|out| empty_catalog(true, b"", out)), "_No items");
        assert_eq!(
            text(|out| empty_catalog(false, b"offline", out)),
            "_Cannot load the catalog: offline"
        );
        assert_eq!(core_subtitle(b"mgba", b"1.0"), b"mgba_libretro  1.0");
        assert_eq!(
            text(|out| {
                assert!(open_text(State::System, true, false, out));
            }),
            "_This emulator is installed by your distribution. Update or remove it with your package manager."
        );
        assert_eq!(
            text(|out| {
                assert!(open_text(State::System, true, true, out));
            }),
            "_This core is installed by your distribution. Update or remove it with your package manager."
        );
        assert!(!open_text(State::Available, true, false, &mut |_| {}));
    }
}
