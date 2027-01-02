//! Downloads and installs what the catalog offers, without the rights of the administrator: the emulators in their own
//! folder, or with Flatpak, and the cores of RetroArch. What ES installed is noted in `installed.json`, where
//! es-launcher finds it.

mod cores;
mod emulators;
mod files;
#[cfg(test)]
mod tests;

use crate::catalog::{
    catalog_url, core_state, downloads_path, emulator_state, installed_emulator_path,
    installed_path, is_safe_id, moved_command, read_installed, visual_cpp_succeeded,
    write_installed, Catalog, Installed, Kind, State,
};
use crate::disk::to_path;
use crate::downloads::{Download, Web};
use crate::host::Level;
use crate::json::Json;
use crate::json_view::View;
use crate::os::OsStrExt;
use crate::settings_page::{tr, Label};
use crate::{emulator_folder, program, system_config};
use std::collections::BTreeMap;
use std::ffi::OsStr;
use std::fs;
use std::sync::{Arc, Mutex, MutexGuard, OnceLock, PoisonError};

const DOWNLOADING: Label = tr("Downloading");
const INSTALLING: Label = tr("Installing");
const EXTRACTING: Label = tr("Extracting");
const CHECKING: Label = tr("Checking");
const REMOVING: Label = tr("Removing");
const NO_CATALOG: Label = tr("Cannot download the catalog");
const NOT_IN_CATALOG: Label = tr("Not in the catalog for this machine");
const NOT_INSTALLED: Label = tr("Not installed by EmulationStation");
const DOWNLOAD_FAILED: Label = tr("Download failed");
const CANNOT_WRITE: Label = tr("Cannot write");
const NO_VISUAL_CPP: Label = tr("Microsoft Visual C++ was not installed");

const LOG_START: &[u8] = b"Catalog: ";
const VISUAL_CPP: &[u8] = b"https://aka.ms/vs/17/release/vc_redist.x64.exe";

/// What the rest of ES knows
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Place {
    /// The address of the catalog that the player chose, or nothing
    Address,
    /// Of this computer, as the catalog names it
    Architecture,
    Emulators,
    Cores,
    Cache,
    Home,
    Games,
    /// The same, or nothing if its disk is not there
    PresentGames,
    Saves,
    Bios,
    /// Where ES writes its settings
    Config,
    /// `es_systems.cfg`
    Systems,
    /// Where ES is
    Program,
}

pub trait Host: Sync {
    fn log(&self, level: Level, text: &[u8]);
    fn translate(&self, text: &str) -> Vec<u8>;
    fn place(&self, place: Place) -> Vec<u8>;
    /// The folders of the computer that can have systems: of their settings, then of their data
    fn system_folders(&self) -> Vec<Vec<u8>>;
    fn web(&self) -> Box<dyn Web + '_>;
    /// The name of the file of a core
    fn core_library(&self, id: &[u8]) -> Vec<u8>;
    /// Whether a part of the name is as the regular expression says. Nothing if the expression is wrong.
    fn has_match(&self, expression: &[u8], name: &[u8]) -> Option<bool>;

    /// That the player chose for all the programs, or nothing
    fn data_folder(&self) -> Vec<u8> {
        let folder = std::env::var_os("XDG_DATA_HOME").unwrap_or_default();
        folder.as_bytes().into()
    }

    fn has_program(&self, name: &[u8]) -> bool {
        program::find(to_path(name)).is_some()
    }

    /// Runs a program without a shell, so that nothing of the catalog is ever a command. Gives the lines that it prints.
    /// Returns its exit code, or nothing if it was not started or did not end by itself.
    fn run(&self, command: &[&[u8]], on_line: &mut dyn FnMut(&[u8])) -> Option<i32> {
        let (name, arguments) = command.split_first()?;
        let arguments: Vec<_> = arguments
            .iter()
            .map(|argument| OsStr::from_bytes(argument).to_os_string())
            .collect();
        program::run(to_path(name), &arguments, true, on_line)
    }
}

/// An emulator or a core that ES installed. See `catalog::Installed`.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Item {
    pub kind: Vec<u8>,
    pub version: Vec<u8>,
    pub path: Vec<u8>,
    pub reference: Vec<u8>,
    pub command: Vec<Vec<u8>>,
}

impl Item {
    fn command(&self) -> Vec<&[u8]> {
        self.command.iter().map(Vec::as_slice).collect()
    }

    /// The item of `installed.json` with this identifier
    pub fn named<'a>(&'a self, is_core: bool, id: &'a [u8]) -> Installed<'a> {
        Installed {
            is_core,
            id,
            kind: &self.kind,
            version: &self.version,
            path: &self.path,
            reference: &self.reference,
            command: self.command(),
        }
    }

    /// The folder of ES can have been moved. Returns whether the emulator was in another one.
    fn move_to(&mut self, path: Vec<u8>) -> bool {
        if self.path.is_empty() || self.path == path {
            return false;
        }
        for part in &mut self.command {
            if let Some(moved) = moved_command(part, &self.path, &path) {
                *part = moved;
            }
        }
        self.path = path;
        true
    }
}

/// What ES installed, by identifier
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Items {
    pub emulators: BTreeMap<Vec<u8>, Item>,
    pub cores: BTreeMap<Vec<u8>, Item>,
}

impl Items {
    fn read(json: &[u8]) -> Self {
        let mut items = Self::default();
        let Ok(json) = Json::parse(json) else {
            return items;
        };
        for item in read_installed(View::root(&json)) {
            let list = if item.is_core {
                &mut items.cores
            } else {
                &mut items.emulators
            };
            let new = Item {
                kind: item.kind.into(),
                version: item.version.into(),
                path: item.path.into(),
                reference: item.reference.into(),
                command: item.command.iter().map(|part| part.to_vec()).collect(),
            };
            list.insert(item.id.into(), new);
        }
        items
    }

    pub fn all(&self) -> Vec<Installed<'_>> {
        let emulators = self.emulators.iter();
        let cores = self.cores.iter();
        emulators
            .map(|(id, item)| item.named(false, id))
            .chain(cores.map(|(id, item)| item.named(true, id)))
            .collect()
    }
}

/// A catalog that was downloaded
struct Source {
    json: Option<Json>,
    architecture: Vec<u8>,
    address: Vec<u8>,
}

impl Source {
    fn catalog(&self) -> Result<Catalog<'_>, String> {
        let architecture = String::from_utf8_lossy(&self.architecture);
        Catalog::read(
            self.json.as_ref().map(View::root),
            &architecture,
            &self.address,
        )
    }
}

/// What the player reads when something failed
type Failure = Vec<u8>;

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

#[derive(Default)]
pub struct Installer {
    /// The last catalog that could be read
    source: Mutex<Option<Arc<Source>>>,
    /// For the time of a use of `installed.json`
    file: Mutex<()>,
    has_flatpak: OnceLock<bool>,
}

/// What the installer does
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Work {
    InstallEmulator,
    /// Its settings and its saves stay, for the next time it is installed.
    UninstallEmulator,
    EraseEmulator,
    InstallCore,
    UninstallCore,
    /// For Windows, without an identifier: when the installer of ES could not install it
    InstallVisualCpp,
}

/// The installer with the rest of ES, for one work at a time. `report` receives what the player sees while it goes on.
pub struct Job<'a> {
    pub installer: &'a Installer,
    pub host: &'a dyn Host,
    pub report: &'a mut dyn FnMut(&[u8]),
}

fn log(host: &dyn Host, level: Level, parts: &[&[u8]]) {
    host.log(level, &[&[LOG_START], parts].concat().concat());
}

/// Downloads a file. What is wrong is for the log.
fn save(
    host: &dyn Host,
    address: &[u8],
    file: &[u8],
    name: &[u8],
    report: &mut dyn FnMut(&[u8]),
) -> bool {
    let label = [&host.translate(DOWNLOADING.text), &b" "[..], name].concat();
    let download = Download {
        address,
        file,
        label: &label,
        size: 0,
    };
    let result = download.save(&mut *host.web(), report);
    if let Err(error) = &result {
        let text: [&[u8]; 4] = [b"cannot download ", address, b": ", error];
        log(host, Level::Error, &text);
    }
    result.is_ok()
}

impl Installer {
    /// Downloads the catalog and gives it. Without network it is the last one that was downloaded, so that the player
    /// still sees what is installed.
    ///
    /// # Errors
    /// There is no catalog that ES can read.
    pub fn fetch(&self, host: &dyn Host, give: &mut dyn FnMut(&Catalog)) -> Result<(), Failure> {
        let source = self.download(host)?;
        give(&source.catalog()?);
        Ok(())
    }

    fn download(&self, host: &dyn Host) -> Result<Arc<Source>, Failure> {
        let address = catalog_url(&host.place(Place::Address));
        let folder = downloads_path(&host.place(Place::Cache));
        let file = [&folder, &b"/catalog.json"[..]].concat();

        let answer = host.web().read(&address);
        let is_new = answer.is_ok();
        let json = answer.unwrap_or_else(|error| {
            let parts = [b"cannot download ", &address[..], b": ", &error[..]];
            log(
                host,
                Level::Warning,
                &[&parts.concat(), b", using the last copy"],
            );
            fs::read(to_path(&file)).unwrap_or_default()
        });
        if is_new {
            let _ = fs::create_dir_all(to_path(&folder));
        }

        let source = Source {
            json: Json::parse(&json).ok(),
            architecture: host.place(Place::Architecture),
            address,
        };
        if let Err(why) = source.catalog() {
            log(
                host,
                Level::Error,
                &[&source.address, b" is not usable: ", why.as_bytes()],
            );
            return Err(if json.is_empty() {
                host.translate(NO_CATALOG.text)
            } else {
                why.into()
            });
        }
        if is_new {
            let _ = fs::write(to_path(&file), &json);
        }
        let source = Arc::new(source);
        *lock(&self.source) = Some(Arc::clone(&source));
        Ok(source)
    }

    fn current(&self, host: &dyn Host) -> Result<Arc<Source>, Failure> {
        let known = lock(&self.source).clone();
        known.map_or_else(|| self.download(host), Ok)
    }

    fn read(&self, host: &dyn Host) -> Items {
        let _file = lock(&self.file);
        let path = installed_path(&host.place(Place::Emulators));
        Items::read(&fs::read(to_path(&path)).unwrap_or_default())
    }

    /// What ES installed, where it is now.
    pub fn installed(&self, host: &dyn Host) -> Items {
        let mut items = self.read(host);
        let folder = host.place(Place::Emulators);
        for (id, item) in &mut items.emulators {
            item.move_to(installed_emulator_path(&folder, id));
        }
        items
    }

    /// Next to it, then in its place: es-launcher can be reading it.
    fn save(&self, host: &dyn Host, items: &Items) -> Result<(), Failure> {
        let _file = lock(&self.file);
        let folder = host.place(Place::Emulators);
        let path = installed_path(&folder);
        let waiting = [&path[..], b".tmp"].concat();
        let _ = fs::create_dir_all(to_path(&folder));
        fs::write(to_path(&waiting), write_installed(&items.all()))
            .and_then(|()| fs::rename(to_path(&waiting), to_path(&path)))
            .map_err(|_| [&host.translate(CANNOT_WRITE.text), &b" "[..], &path].concat())
    }

    /// When the folder of ES was moved, before ES reads the systems: they have the commands of the emulators.
    pub fn follow_moved_folder(&self, host: &dyn Host) {
        let mut items = self.read(host);
        let folder = host.place(Place::Emulators);
        let mut is_moved = false;
        for (id, item) in &mut items.emulators {
            if !item.move_to(installed_emulator_path(&folder, id)) {
                continue;
            }
            is_moved = true;
            log(host, Level::Info, &[id, b" is now in ", &item.path]);
            let config = host.place(Place::Config);
            if let Err(error) = system_config::follow(id, &item.command(), &config) {
                let text: [&[u8]; 4] = [
                    b"es_systems_*.cfg keep the old path of ",
                    id,
                    b": ",
                    error.as_bytes(),
                ];
                log(host, Level::Error, &text);
                return; // not noted as done: ES tries again the next time
            }
        }
        if is_moved {
            let _ = self.save(host, &items);
        }
    }

    pub fn has_flatpak(&self, host: &dyn Host) -> bool {
        *self
            .has_flatpak
            .get_or_init(|| host.has_program(b"flatpak"))
    }

    /// `installed`: the kind and the version that ES installed. `builds`: their kinds, their versions and, for a
    /// Flatpak, their references.
    pub fn emulator_state(
        &self,
        host: &dyn Host,
        builds: &[(Kind, &[u8], &[u8])],
        binaries: &[&[u8]],
        installed: Option<(&[u8], &[u8])>,
    ) -> State {
        let is_on_system = installed.is_none()
            && (binaries.iter().any(|name| host.has_program(name))
                || builds.iter().any(|(kind, _, reference)| {
                    *kind == Kind::Flatpak && files::has_flatpak_application(host, reference)
                }));
        let builds: Vec<_> = builds.iter().map(|build| (build.0, build.1)).collect();
        emulator_state(&builds, installed, self.has_flatpak(host), is_on_system)
    }

    /// `installed`: the version that ES installed.
    pub fn core_state(
        &self,
        host: &dyn Host,
        id: &[u8],
        version: &[u8],
        installed: Option<&[u8]>,
    ) -> State {
        let is_on_system = installed.is_none() && cores::is_on_system(&host.core_library(id));
        core_state(installed, version, is_on_system)
    }

    /// Whether the emulator keeps its settings, or even its saves, in its folder
    pub fn has_own_files(&self, host: &dyn Host, id: &[u8]) -> bool {
        let folder = installed_emulator_path(&host.place(Place::Emulators), id);
        is_safe_id(id) && emulator_folder::has_own_files(to_path(&folder))
    }

    /// For Windows: whether the emulator needs the libraries of Visual C++, that this computer does not have
    pub fn lacks_visual_cpp(&self, host: &dyn Host, id: &[u8]) -> bool {
        let items = self.installed(host);
        let program = items
            .emulators
            .get(id)
            .and_then(|item| item.command.first());
        program.is_some_and(|program| emulator_folder::lacks_visual_cpp(to_path(program)))
    }
}

impl Job<'_> {
    /// Does a work, that can take minutes.
    ///
    /// # Errors
    /// It is not done, for the reason that the player reads.
    pub fn run(&mut self, work: Work, id: &[u8]) -> Result<(), Failure> {
        if work == Work::InstallVisualCpp {
            return self.install_visual_cpp();
        }
        if !is_safe_id(id) {
            return Err(b"bad id".into());
        }
        match work {
            Work::InstallEmulator => self.install_emulator(id),
            Work::UninstallEmulator => self.uninstall_emulator(id, true),
            Work::EraseEmulator => self.uninstall_emulator(id, false),
            Work::InstallCore => self.install_core(id),
            Work::UninstallCore => self.uninstall_core(id),
            Work::InstallVisualCpp => Ok(()),
        }
    }

    fn tr(&self, text: Label) -> Vec<u8> {
        self.host.translate(text.text)
    }

    fn fail<T>(&self, text: Label) -> Result<T, Failure> {
        Err(self.tr(text))
    }

    /// Shows `Installing PCSX2`
    fn show(&mut self, what: Label, name: &[u8]) {
        let text = [&self.tr(what), &b" "[..], name].concat();
        (self.report)(&text);
    }

    /// Nothing is left of a download that failed.
    fn download(&mut self, address: &[u8], file: &[u8], name: &[u8]) -> bool {
        let _ = fs::create_dir_all(to_path(crate::path::parent(file)));
        let _ = fs::remove_file(to_path(file));
        let is_saved = save(self.host, address, file, name, self.report);
        if !is_saved {
            let _ = fs::remove_file(to_path(file));
        }
        is_saved
    }

    fn install_visual_cpp(&mut self) -> Result<(), Failure> {
        let name = b"Microsoft Visual C++";
        let cache = self.host.place(Place::Cache);
        let file = [&downloads_path(&cache)[..], b"/vc_redist.x64.exe"].concat();
        if !self.download(VISUAL_CPP, &file, name) {
            return self.fail(DOWNLOAD_FAILED);
        }
        // it asks for the rights of the administrator by itself, and Windows then shows who signed it
        self.show(INSTALLING, name);
        let command = [&file[..], b"/install", b"/passive", b"/norestart"];
        let code = files::run(self.host, &command, &mut |_| {});
        let _ = fs::remove_file(to_path(&file));
        if visual_cpp_succeeded(code) {
            Ok(())
        } else {
            self.fail(NO_VISUAL_CPP)
        }
    }
}
