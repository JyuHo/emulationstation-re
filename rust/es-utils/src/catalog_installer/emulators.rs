//! The emulators, in their own folder or with Flatpak.

use super::files::{self, move_file, run};
use super::{
    log, Failure, Item, Job, Label, Place, CHECKING, DOWNLOAD_FAILED, EXTRACTING, INSTALLING,
    NOT_INSTALLED, NOT_IN_CATALOG, REMOVING,
};
use crate::catalog::{
    downloads_path, emulator_download_path, emulator_program_path, emulator_staging_path,
    emulator_target_path, is_safe_id, preferred_build, program_pattern, type_name, Build, Emulator,
    Kind, FLATHUB_REPO,
};
use crate::disk::to_path;
use crate::emulator_shortcut::{self, Places};
use crate::host::Level;
use crate::os::make_executable;
use crate::settings_page::tr;
use crate::sha256::Sha256;
use crate::{emulator_folder, hex, system_config};
use std::fs;

const NEEDS_FLATPAK: Label = tr("Needs Flatpak, which is not installed");
const FLATPAK_FAILED: Label = tr("Flatpak installation failed");
const FLATPAK_STAYS: Label = tr("Flatpak uninstallation failed");
const DAMAGED: Label = tr("The downloaded file is corrupted");
const CANNOT_EXTRACT: Label = tr("Cannot extract the archive");
const CANNOT_INSTALL: Label = tr("Cannot install the emulator");
const NO_EMULATOR: Label = tr("The archive does not contain the emulator");
const CANNOT_REMOVE: Label = tr("Cannot remove");

impl Job<'_> {
    fn install_flatpak(&mut self, emulator: &Emulator, build: &Build) -> Result<Item, Failure> {
        self.show(INSTALLING, &[emulator.name, b" (Flatpak)"].concat());
        if build.remote == b"flathub" {
            let command: [&[u8]; 6] = [
                b"flatpak",
                b"remote-add",
                b"--user",
                b"--if-not-exists",
                b"flathub",
                FLATHUB_REPO,
            ];
            run(self.host, &command, &mut |_| {});
        }
        let command: [&[u8]; 7] = [
            b"flatpak",
            b"install",
            b"--user",
            b"--noninteractive",
            b"-y",
            build.remote,
            build.reference,
        ];
        let code = run(self.host, &command, &mut |line| {
            (self.report)(&[emulator.name, b" : ", line].concat());
        });
        if code != 0 {
            return self.fail(FLATPAK_FAILED);
        }
        Ok(Item {
            reference: build.reference.into(),
            command: vec![b"flatpak".into(), b"run".into(), build.reference.into()],
            ..Item::default()
        })
    }

    /// Puts what was downloaded in the folder, that is empty.
    fn unpack(&self, build: &Build, file: &[u8], folder: &[u8], id: &[u8]) -> Result<(), Failure> {
        if build.kind == Kind::Archive {
            let is_extracted = files::extract(self.host, file, folder);
            let _ = fs::remove_file(to_path(file));
            return if is_extracted {
                Ok(())
            } else {
                self.fail(CANNOT_EXTRACT)
            };
        }
        let program = [folder, b"/", id, b".AppImage"].concat();
        move_file(to_path(file), to_path(&program)).or_else(|_| self.fail(CANNOT_INSTALL))
    }

    /// Prepares the folder that takes the place of the installed one, and gives the name of the program in it.
    fn prepare(
        &self,
        build: &Build,
        file: &[u8],
        folder: &[u8],
        id: &[u8],
    ) -> Result<Vec<u8>, Failure> {
        self.unpack(build, file, folder, id)?;
        emulator_folder::prepare(to_path(folder), build.portable_mark)
            .or_else(|_| self.fail(CANNOT_INSTALL))?;

        let pattern = program_pattern(build.kind == Kind::Archive, build.program);
        let program = files::find(to_path(folder), &|name| {
            self.host.has_match(pattern, name).ok_or("bad exec pattern")
        })?;
        let Some(program) = program else {
            return self.fail(NO_EMULATOR);
        };
        make_executable(to_path(&[folder, b"/", &program].concat()))
            .or_else(|_| self.fail(CANNOT_INSTALL))?;
        Ok(program)
    }

    fn install_files(&mut self, emulator: &Emulator, build: &Build) -> Result<Item, Failure> {
        let (id, name) = (emulator.id, emulator.name);
        let downloads = downloads_path(&self.host.place(Place::Cache));
        let file = emulator_download_path(&downloads, id, build.url);
        if !self.download(build.url, &file, name) {
            return self.fail(DOWNLOAD_FAILED);
        }
        self.show(CHECKING, name);
        let sum = Sha256::of_file(to_path(&file)).map(|sum| hex(&sum));
        if !sum.is_ok_and(|sum| build.sha256.eq_ignore_ascii_case(sum.as_bytes())) {
            let _ = fs::remove_file(to_path(&file));
            return self.fail(DAMAGED);
        }

        // next to the installed one, then in its place: a failure does not change it
        let emulators = self.host.place(Place::Emulators);
        let target = emulator_target_path(&emulators, id);
        let waiting = emulator_staging_path(&emulators, id);
        let _ = fs::remove_dir_all(to_path(&waiting));
        let _ = fs::create_dir_all(to_path(&waiting));
        self.show(EXTRACTING, name);
        let program = self
            .prepare(build, &file, &waiting, id)
            .and_then(|program| {
                let items = self.installer.installed(self.host);
                let is_known = items.emulators.contains_key(id);
                emulator_folder::replace(to_path(&target), to_path(&waiting), is_known)
                    .or_else(|_| self.fail(CANNOT_INSTALL))?;
                Ok(program)
            });
        if program.is_err() {
            let _ = fs::remove_dir_all(to_path(&waiting));
        }
        Ok(Item {
            command: vec![emulator_program_path(&target, &program?)],
            path: target,
            ..Item::default()
        })
    }

    /// The emulator can be used without the shortcut and without its systems: what is wrong is only for the log.
    fn add_to_games(&self, emulator: &Emulator, item: &Item) {
        let place = |place| self.host.place(place);
        let config = place(Place::Config);
        let (games, saves) = (place(Place::Games), place(Place::Saves));
        let (cache, bios) = (place(Place::Cache), place(Place::Bios));
        let places = Places {
            games: &games,
            configs: &[&config[..], b"/emulators"].concat(),
            saves: &saves,
            cache: &cache,
            bios: &bios,
        };
        let command = item.command();
        let warn = |what: &[u8], error: String| {
            let text: [&[u8]; 4] = [
                emulator.name,
                b" is installed, but ",
                what,
                error.as_bytes(),
            ];
            log(self.host, Level::Warning, &text);
        };
        if let Err(error) =
            emulator_shortcut::install(emulator.id, emulator.name, &command, &places)
        {
            warn(b"its shortcut could not be written: ", error);
        }

        let (main_file, games) = (place(Place::Systems), place(Place::PresentGames));
        let (program, folders) = (place(Place::Program), self.host.system_folders());
        let mut roots = vec![&config[..], &program];
        roots.extend(folders.iter().map(Vec::as_slice));
        let paths = system_config::Paths {
            config: &config,
            main_file: &main_file,
            games: &games,
            roots,
        };
        let emulator = system_config::Emulator {
            id: emulator.id,
            systems: emulator.systems.clone(),
            command,
        };
        if let Err(error) = system_config::install(&emulator, &paths) {
            warn(b"es_systems_*.cfg could not be written: ", error);
        }
    }

    pub(super) fn install_emulator(&mut self, id: &[u8]) -> Result<(), Failure> {
        let source = self.installer.current(self.host)?;
        let catalog = source.catalog()?;
        let Some(emulator) = catalog.emulators.iter().find(|other| other.id == id) else {
            return self.fail(NOT_IN_CATALOG);
        };
        let kinds: Vec<_> = emulator.builds.iter().map(|build| build.kind).collect();
        let build = preferred_build(&kinds, self.installer.has_flatpak(self.host));
        let Some(build) = build.and_then(|place| emulator.builds.get(place)) else {
            return self.fail(NEEDS_FLATPAK);
        };

        let mut item = if build.kind == Kind::Flatpak {
            self.install_flatpak(emulator, build)?
        } else {
            self.install_files(emulator, build)?
        };
        item.kind = type_name(build.kind).into();
        item.version = build.version.into();
        let mut items = self.installer.installed(self.host);
        items.emulators.insert(id.into(), item.clone());
        self.installer.save(self.host, &items)?;
        self.add_to_games(emulator, &item);
        Ok(())
    }

    fn remove_flatpak(&self, reference: &[u8]) -> Result<(), Failure> {
        if !is_safe_id(reference) {
            return Err(b"bad flatpak ref".into());
        }
        let command: [&[u8]; 6] = [
            b"flatpak",
            b"uninstall",
            b"--user",
            b"--noninteractive",
            b"-y",
            reference,
        ];
        let code = run(self.host, &command, &mut |_| {});
        if code != 0 && files::has_flatpak_application(self.host, reference) {
            return self.fail(FLATPAK_STAYS);
        }
        Ok(())
    }

    /// `keeps_own`: its settings and its saves stay.
    pub(super) fn uninstall_emulator(&mut self, id: &[u8], keeps_own: bool) -> Result<(), Failure> {
        let mut items = self.installer.installed(self.host);
        let Some(item) = items.emulators.remove(id) else {
            return self.fail(NOT_INSTALLED);
        };
        self.show(REMOVING, id);
        if item.kind == b"flatpak" {
            self.remove_flatpak(&item.reference)?;
        } else {
            // only ever in the folder of the emulators, whatever the file says
            let folder = emulator_target_path(&self.host.place(Place::Emulators), id);
            emulator_folder::uninstall(to_path(&folder), keeps_own)
                .map_err(|_| [&self.tr(CANNOT_REMOVE), &b" "[..], &folder].concat())?;
        }

        let warn = |what: &[u8], error: String| {
            let text: [&[u8]; 4] = [id, b" is removed, but ", what, error.as_bytes()];
            log(self.host, Level::Warning, &text);
        };
        if let Err(error) = emulator_shortcut::remove(id, &self.host.place(Place::Games)) {
            warn(b"its shortcut could not be removed: ", error);
        }
        self.installer.save(self.host, &items)?;
        if let Err(error) = system_config::uninstall(id, &self.host.place(Place::Config)) {
            warn(b"es_systems_*.cfg could not be updated: ", error);
        }
        Ok(())
    }
}
