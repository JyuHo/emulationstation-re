//! The cores of RetroArch: one library for each, with the files that describe all of them.

use super::files::{extract_zip, move_file};
use super::{
    Failure, Item, Job, Label, Place, DOWNLOAD_FAILED, EXTRACTING, NOT_INSTALLED, NOT_IN_CATALOG,
    REMOVING,
};
use crate::catalog::{
    core_archive_entry, core_download_path, core_extra_dir, core_found, core_info_archive,
    core_info_entry, core_info_path, core_staging_path, core_target_path, downloads_path, Core,
};
use crate::disk::to_path;
use crate::os::path_bytes;
use crate::settings_page::tr;
use std::fs;
use std::io::ErrorKind;

const NO_CORE: Label = tr("The archive does not contain the core");
const CANNOT_INSTALL: Label = tr("Cannot install the core");
const CANNOT_REMOVE: Label = tr("Cannot remove the core");

/// Whether the system installed this library of a core
pub fn is_on_system(library: &[u8]) -> bool {
    let mut folders: Vec<Vec<u8>> = vec![
        b"/usr/lib/libretro".into(),
        b"/usr/lib64/libretro".into(),
        b"/usr/local/lib/libretro".into(),
    ];
    // Debian and Armbian: /usr/lib/<triplet>/libretro
    let entries = fs::read_dir("/usr/lib").into_iter().flatten().flatten();
    folders.extend(entries.filter_map(|entry| core_extra_dir(&path_bytes(&entry.path()))));
    let folders: Vec<_> = folders.iter().map(Vec::as_slice).collect();
    core_found(library, &folders, |file| to_path(file).exists())
}

impl Job<'_> {
    /// Extracts the core next to where it goes, then puts it in its place: a failure never leaves a part of it.
    fn place_core(&mut self, core: &Core, downloads: &[u8], target: &[u8]) -> Result<(), Failure> {
        let file = self.host.core_library(core.id);
        let archive = core_download_path(downloads, &file);
        if !self.download(core.url, &archive, core.name) {
            return self.fail(DOWNLOAD_FAILED);
        }
        let waiting = core_staging_path(downloads, core.id);
        let _ = fs::remove_dir_all(to_path(&waiting));
        self.show(EXTRACTING, core.name);
        let is_library = |name: &[u8]| core_archive_entry(name, &file);
        let result = extract_zip(&archive, &waiting, &is_library);
        let _ = fs::remove_file(to_path(&archive));

        let extracted = core_target_path(&waiting, &file);
        let is_there = result.is_ok() && to_path(&extracted).exists();
        if is_there {
            let _ = fs::create_dir_all(to_path(crate::path::parent(target)));
            let _ = move_file(to_path(&extracted), to_path(target));
        }
        let _ = fs::remove_dir_all(to_path(&waiting));
        if !is_there {
            return self.fail(NO_CORE);
        }
        if !to_path(target).exists() {
            return self.fail(CANNOT_INSTALL);
        }
        Ok(())
    }

    /// RetroArch needs the `.info` files to know what a core can do: they are downloaded with the first core.
    fn add_core_info(&mut self, address: &[u8], downloads: &[u8], cores: &[u8]) {
        let archive = core_info_archive(downloads);
        if self.download(address, &archive, b"core info") {
            let folder = [cores, b"/info"].concat();
            let _ = extract_zip(&archive, &folder, &core_info_entry);
        }
        let _ = fs::remove_file(to_path(&archive));
    }

    pub(super) fn install_core(&mut self, id: &[u8]) -> Result<(), Failure> {
        let source = self.installer.current(self.host)?;
        let catalog = source.catalog()?;
        let Some(core) = catalog.cores.iter().find(|core| core.id == id) else {
            return self.fail(NOT_IN_CATALOG);
        };
        let cores = self.host.place(Place::Cores);
        let downloads = downloads_path(&self.host.place(Place::Cache));
        let target = core_target_path(&cores, &self.host.core_library(id));
        self.place_core(core, &downloads, &target)?;
        if !catalog.core_info.is_empty() && !to_path(&core_info_path(&cores, id)).exists() {
            self.add_core_info(catalog.core_info, &downloads, &cores);
        }

        let mut items = self.installer.installed(self.host);
        let item = Item {
            kind: b"core".into(),
            version: core.version.into(),
            path: target,
            ..Item::default()
        };
        items.cores.insert(id.into(), item);
        self.installer.save(self.host, &items)
    }

    pub(super) fn uninstall_core(&mut self, id: &[u8]) -> Result<(), Failure> {
        let mut items = self.installer.installed(self.host);
        if items.cores.remove(id).is_none() {
            return self.fail(NOT_INSTALLED);
        }
        self.show(REMOVING, id);
        let library = self.host.core_library(id);
        let file = core_target_path(&self.host.place(Place::Cores), &library);
        match fs::remove_file(to_path(&file)) {
            Err(error) if error.kind() != ErrorKind::NotFound => self.fail(CANNOT_REMOVE),
            _ => self.installer.save(self.host, &items),
        }
    }
}
