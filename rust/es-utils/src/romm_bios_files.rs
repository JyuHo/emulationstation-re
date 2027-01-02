//! Downloads the BIOS files that the server of `RomM` has: the ones that miss, or all of them.

use crate::disk::{state, to_path};
use crate::os::OsStrExt;
use crate::path::{file_name, generic, parent};
use crate::program;
use crate::romm_account::Config;
use crate::romm_bios::{
    consume_launch_checked, destination, find, missing_firmware, read_snapshot_file,
    report_for_system, Firmware, Missing, Record,
};
use crate::romm_download::firmware_request;
use crate::romm_server::{Client, Host, Level, Query};
use std::ffi::OsStr;
use std::path::Path;

/// Tells the BIOS files that miss, on Batocera.
const REPORT: &str = "batocera-systems";

/// What became of the files that were asked
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Outcome {
    pub downloaded: i32,
    pub unavailable: i32,
    pub failed: i32,
}

/// Which files to download
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Wanted<'a> {
    All,
    /// The ones that miss for a system, or for all of them if it is empty
    Missing {
        system: &'a [u8],
        /// Batocera knows them. If not, they are the ones of the server that are not on this device
        has_report: bool,
    },
}

/// The files of the server, as the last synchronization found them.
fn on_server(host: &dyn Host, config: &Config) -> Vec<Record> {
    let list = [&config.cache_folder(host)[..], b"/firmware.xml"].concat();
    read_snapshot_file(to_path(&list)).unwrap_or_default()
}

fn exists(path: &[u8]) -> bool {
    state(path).exists
}

fn firmware(file: &Record) -> Firmware {
    Firmware {
        system: &file.system,
        name: &file.file_name,
        md5: &file.md5,
    }
}

fn reported(system: &[u8]) -> Vec<Missing> {
    let filter = [OsStr::new("--filter"), OsStr::from_bytes(system)];
    let arguments = if system.is_empty() {
        &[][..]
    } else {
        &filter[..]
    };
    let mut text = Vec::new();
    program::read(Path::new(REPORT), arguments, |piece| {
        text.extend_from_slice(piece);
    });
    let lines: Vec<&[u8]> = text.split(|byte| *byte == b'\n').collect();
    report_for_system(&lines, system)
}

/// How many files the server has.
pub fn count(host: &dyn Host) -> usize {
    on_server(host, &Config::load(host)).len()
}

/// Whether to look for the BIOS files before a game starts. Not twice: the launch begins again once it is done.
pub fn must_check(host: &dyn Host, game: &[u8], system: &[u8], is_on: bool, report: bool) -> bool {
    if consume_launch_checked(game) || !is_on {
        return false;
    }
    let config = Config::load(host);
    if !config.is_usable() {
        return false;
    }
    let files = on_server(host, &config);
    if report {
        return !files.is_empty();
    }
    let files = files.iter().map(firmware);
    !missing_firmware(files, system, &host.bios_folder(), exists).is_empty()
}

/// `progress` is told of each file that is downloaded.
pub fn download(host: &dyn Host, wanted: Wanted, progress: &mut dyn FnMut(&[u8])) -> Outcome {
    let config = Config::load(host);
    let files = on_server(host, &config);
    let folder = host.bios_folder();
    let missing = match wanted {
        Wanted::All => Vec::new(),
        Wanted::Missing {
            system,
            has_report: true,
        } => reported(system),
        Wanted::Missing { system, .. } => {
            missing_firmware(files.iter().map(firmware), system, &folder, exists)
        }
    };
    let mut outcome = Outcome::default();
    if !config.is_usable() || files.is_empty() {
        let count = if wanted == Wanted::All {
            files.len()
        } else {
            missing.len()
        };
        outcome.unavailable = i32::try_from(count).unwrap_or(i32::MAX);
        return outcome;
    }

    let mut download = Download {
        host,
        client: config.client(host),
        name: "BIOS",
        progress,
        outcome,
    };
    if wanted == Wanted::All {
        download.name = "firmware";
        for file in &files {
            let name = file_name(&file.file_name);
            if matches!(name, b"" | b"." | b"..") {
                download.outcome.failed += 1;
            } else {
                let to = generic(&[&folder[..], b"/", name].concat()).into_owned();
                download.file(file, &to, name);
            }
        }
    } else {
        let views: Vec<Firmware> = files.iter().map(firmware).collect();
        for item in &missing {
            let to = destination(&item.path, &folder);
            if to.is_empty() {
                download.outcome.failed += 1;
            } else if let Some(file) = find(item, &views) {
                download.file(&files[file], &to, &item.path);
            } else {
                download.outcome.unavailable += 1;
            }
        }
    }
    download.outcome
}

struct Download<'a> {
    host: &'a dyn Host,
    client: Client<'a>,
    /// For the log
    name: &'static str,
    progress: &'a mut dyn FnMut(&[u8]),
    outcome: Outcome,
}

impl Download<'_> {
    fn file(&mut self, file: &Record, to: &[u8], shown: &[u8]) {
        // a file of the player, or one that is in the list twice
        if exists(to) {
            return;
        }
        (self.progress)(shown);
        let disk = self.host.disk();
        let _ = disk.create_folder(parent(to));
        let query = Query {
            path: &firmware_request(file.id, &file.file_name),
            file: to,
            ..Query::default()
        };
        let reply = self.client.ask(&query, None, None);
        disk.forget(to);
        let (level, what, end) = if reply.is_ok() && exists(to) {
            self.outcome.downloaded += 1;
            let end = format!(" (firmware {})", file.id).into_bytes();
            (Level::Info, "downloaded", end)
        } else {
            self.outcome.failed += 1;
            let end = [b" : ", &reply.detail()[..]].concat();
            (Level::Warning, "download failed", end)
        };
        let start = format!("RomM: {} {what} ", self.name);
        self.host
            .log(level, &[start.as_bytes(), shown, &end[..]].concat());
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_bios::{mark_launch_checked, snapshot_xml};
    use crate::romm_server::fake::FakeHost;
    use std::fs;

    fn host(name: &str) -> FakeHost {
        let host = FakeHost::paired(name, &[]);
        let file = |id, system: &str, name: &str, md5: &str| Record {
            id,
            system: system.into(),
            file_name: name.into(),
            md5: md5.into(),
            ..Record::default()
        };
        let files = [
            file(1, "psx", "here.bin", "aa"),
            file(2, "psx", "far away.bin", "bb"),
            file(3, "snes", "sub/twice.bin", ""),
            file(4, "nes", "twice.bin", ""),
            file(5, "nes", "..", ""),
        ];
        let list = Config::load(&host).cache_folder(&host);
        fs::create_dir_all(to_path(&list)).unwrap();
        let list = [&list[..], b"/firmware.xml"].concat();
        fs::write(to_path(&list), snapshot_xml(&files)).unwrap();
        host.write("bios/here.bin", "mine");
        host
    }

    fn get(host: &FakeHost, wanted: Wanted) -> (i32, i32, i32, Vec<String>) {
        let mut shown = Vec::new();
        let outcome = download(host, wanted, &mut |file| {
            shown.push(String::from_utf8(file.to_vec()).unwrap());
        });
        assert!(host.answers.lock().unwrap().is_empty());
        let Outcome {
            downloaded,
            unavailable,
            failed,
        } = outcome;
        (downloaded, unavailable, failed, shown)
    }

    #[test]
    fn all_of_them() {
        let host = host("bios-all");
        assert_eq!(count(&host), 5);
        host.answer(200, "far");
        host.answer(500, "no");
        host.answer(200, "once");
        let shown = ["far away.bin", "twice.bin", "twice.bin"].map(String::from);
        assert_eq!(get(&host, Wanted::All), (2, 0, 2, shown.to_vec()));
        assert_eq!(
            host.asked(),
            [
                "/api/firmware/2/content/far%20away.bin",
                "/api/firmware/3/content/sub%2Ftwice.bin",
                "/api/firmware/4/content/twice.bin",
            ]
        );
        assert_eq!(
            host.files("bios"),
            [
                "bios/far away.bin: far",
                "bios/here.bin: mine",
                "bios/twice.bin: once",
            ]
        );
        let lines = FakeHost::taken(&host.lines);
        for line in [
            "Info RomM: firmware downloaded far away.bin (firmware 2)",
            "Warning RomM: firmware download failed twice.bin : no",
        ] {
            assert!(lines.iter().any(|found| found == line), "{line}: {lines:?}");
        }
        assert_eq!(get(&host, Wanted::All), (0, 0, 1, Vec::new()));
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn the_missing_ones() {
        let host = host("bios-missing");
        let missing = |system: &'static str| Wanted::Missing {
            system: system.as_bytes(),
            has_report: false,
        };
        host.answer(200, "far");
        let shown = vec!["bios/far away.bin".to_string()];
        assert_eq!(get(&host, missing("psx")), (1, 0, 0, shown));
        assert_eq!(get(&host, missing("psx")), (0, 0, 0, Vec::new()));
        assert!(FakeHost::taken(&host.lines)
            .iter()
            .any(|line| line.contains("BIOS downloaded")));
        // the server has "sub/twice.bin", which is another file
        host.answer(200, "once");
        let shown = vec!["bios/twice.bin".to_string()];
        assert_eq!(get(&host, missing("")), (1, 1, 0, shown));

        fs::remove_file(host.folder.join("credentials.json")).unwrap();
        fs::remove_file(host.folder.join("bios/twice.bin")).unwrap();
        assert_eq!(get(&host, missing("nes")), (0, 1, 0, Vec::new()));
        assert_eq!(get(&host, Wanted::All), (0, 5, 0, Vec::new()));
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn before_a_game() {
        let host = host("bios-check");
        let game = b"/roms/a game of the bios test";
        let check =
            |system: &str, is_on, report| must_check(&host, game, system.as_bytes(), is_on, report);
        assert!(check("psx", true, false));
        assert!(!check("psx", false, false));
        assert!(!check("none", true, false));
        assert!(check("none", true, true), "the report knows");
        host.write("bios/far away.bin", "mine");
        assert!(!check("psx", true, false));

        mark_launch_checked(game);
        assert!(!check("nes", true, false));
        assert!(check("nes", true, false), "only once");
        fs::remove_file(host.folder.join("credentials.json")).unwrap();
        assert!(!check("nes", true, false));
        fs::remove_dir_all(&host.folder).unwrap();
    }
}
