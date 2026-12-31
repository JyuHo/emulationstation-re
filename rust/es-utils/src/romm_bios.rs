//! The BIOS files that miss, as `batocera-systems` lists them, and the file of `RomM` to use for each.

use crate::case::lower;
use crate::json_view::View;
use crate::numbers;
use crate::path::{file_name, generic, stays_in_folder};
use crate::replace::{replace, Kind};
use crate::text::trim;
use crate::xml;
use crate::xml_tree::{Tree, ROOT};
use std::borrow::Cow;
use std::path::Path;
use std::sync::{Mutex, MutexGuard, PoisonError};

/// A BIOS file that is not there
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Missing {
    pub system: Vec<u8>,
    /// In the folder of the BIOS files: `bios/5200.rom` or `5200.rom`
    pub path: Vec<u8>,
    /// Its known checksums, in lower case. Empty when any file will do.
    pub md5s: Vec<Vec<u8>>,
}

/// A BIOS file on the server
pub struct Firmware<'a> {
    /// The system of ES for its platform, or an empty text
    pub system: &'a [u8],
    pub name: &'a [u8],
    pub md5: &'a [u8],
}

/// A BIOS file as the server describes it
pub struct ServerFile<'a> {
    pub id: i32,
    pub platform: i32,
    pub name: &'a [u8],
    pub md5: Vec<u8>,
    pub size: i64,
}

fn server_file(item: View) -> Option<ServerFile> {
    let small = |name| {
        item.get(name)
            .whole()
            .and_then(|value| value.try_into().ok())
    };
    let file = ServerFile {
        id: small("id").unwrap_or(0),
        platform: small("platform_id").unwrap_or(0),
        name: file_name(item.field("file_name")),
        md5: lower(item.field("md5_hash")),
        size: item.get("file_size_bytes").whole().unwrap_or(0),
    };
    let is_there = !item.get("missing_from_fs").is_true();
    (is_there && file.id > 0 && !file.name.is_empty()).then_some(file)
}

/// The files that the server can send
pub fn server_files(list: View) -> impl Iterator<Item = ServerFile> {
    list.items().filter_map(server_file)
}

fn is_md5(word: &[u8]) -> bool {
    word.len() == 32 && word.iter().all(u8::is_ascii_hexdigit)
}

/// What a line tells after `MISSING`: `-`, or checksums with `or` between them, then the path
fn missing(system: &[u8], words: &[&[u8]]) -> Option<Missing> {
    let mut md5s = Vec::new();
    let mut rest = words;
    if let [b"-", after @ ..] = rest {
        rest = after;
    } else {
        while let [md5, after @ ..] = rest {
            if !is_md5(md5) {
                break;
            }
            md5s.push(lower(md5));
            rest = after;
            match after {
                [b"or", next @ ..] if next.first().is_some_and(|word| is_md5(word)) => rest = next,
                _ => break,
            }
        }
    }
    (words.len() > 1 && !rest.is_empty()).then(|| Missing {
        system: system.to_vec(),
        path: rest.join(&b' '), // it can have spaces
        md5s,
    })
}

/// The files that miss. `UNTESTED` is a file with another checksum: it is never replaced.
pub fn report(lines: &[&[u8]]) -> Vec<Missing> {
    let mut found = Vec::new();
    let mut system: &[u8] = b"";
    for line in lines.iter().map(|line| trim(line)) {
        if let Some(name) = line.strip_prefix(b"> ") {
            system = trim(name);
            continue;
        }
        let words = line.split(|byte| *byte == b' ');
        let words: Vec<_> = words.filter(|word| !word.is_empty()).collect();
        match words[..] {
            // before the first system, there are only messages
            [b"MISSING", ref rest @ ..] if !system.is_empty() => {
                found.extend(missing(system, rest));
            }
            _ => {}
        }
    }
    found
}

/// Where a BIOS file of the report goes, under the folder of the BIOS files. Nothing if it would leave it.
pub fn destination(path: &[u8], bios_folder: &[u8]) -> Vec<u8> {
    let mut relative: Vec<u8> = path
        .iter()
        .map(|byte| if *byte == b'\\' { b'/' } else { *byte })
        .collect();
    if relative.starts_with(b"/userdata/bios/") {
        relative.drain(..b"/userdata/bios/".len());
    } else if relative.starts_with(b"bios/") {
        relative.drain(..b"bios/".len());
    }
    if relative.is_empty() || relative[0] == b'/' || !stays_in_folder(&relative) {
        return Vec::new();
    }
    let full = [bios_folder, b"/", &relative].concat();
    generic(&full).into_owned()
}

/// The firmware files of `system` that are not in the BIOS folder.
pub fn missing_firmware<'a>(
    firmware: impl IntoIterator<Item = Firmware<'a>>,
    system: &[u8],
    bios_folder: &[u8],
    exists: impl Fn(&[u8]) -> bool,
) -> Vec<Missing> {
    let mut missing = Vec::new();
    for file in firmware {
        if !system.is_empty() && file.system != system {
            continue;
        }
        let name = file_name(file.name);
        if name.is_empty() {
            continue;
        }
        let full = [bios_folder, b"/", name].concat();
        if exists(&full) {
            continue;
        }
        let mut md5s = Vec::new();
        if !file.md5.is_empty() {
            md5s.push(lower(file.md5));
        }
        missing.push(Missing {
            system: file.system.to_vec(),
            path: [b"bios/", name].concat(),
            md5s,
        });
    }
    missing
}

/// The file of the server to use. The checksum decides when there is one, whatever the platform; the same name is only
/// better. Without checksum, the file has the same name on the same system.
pub fn find(missing: &Missing, firmware: &[Firmware]) -> Option<usize> {
    let name = missing.path.rsplit(|byte| b"/\\".contains(byte)).next();
    let name = lower(name.unwrap_or_default());
    let has_name = |file: &&Firmware| lower(file.name) == name;
    let has_content = |file: &&Firmware| match missing.md5s[..] {
        [] => file.system == missing.system && has_name(file),
        _ => missing.md5s.contains(&lower(file.md5)),
    };
    let found = |is_right: &dyn Fn(&&Firmware) -> bool| {
        let mut files = firmware.iter();
        files.position(|file| is_right(&file))
    };
    found(&|file| has_content(file) && has_name(file)).or_else(|| found(&has_content))
}

/// A BIOS file of the cache of a server: the record kept in `firmware.xml`.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Record {
    pub id: i32,
    pub platform_id: i32,
    pub system: Vec<u8>,
    pub file_name: Vec<u8>,
    pub md5: Vec<u8>,
    pub size: i64,
}

/// The contents of `firmware.xml`.
pub fn snapshot_xml(firmware: &[Record]) -> Vec<u8> {
    let mut tree = Tree::default();
    let root = tree.append(ROOT, b"rommFirmware");
    tree.add_attribute(root, b"version", b"1");
    for file in firmware {
        let node = tree.append(root, b"firmware");
        tree.add_attribute(node, b"id", file.id.to_string().as_bytes());
        tree.add_attribute(node, b"platform", file.platform_id.to_string().as_bytes());
        tree.add_attribute(node, b"system", &file.system);
        tree.add_attribute(node, b"file", &file.file_name);
        tree.add_attribute(node, b"md5", &file.md5);
        tree.add_attribute(node, b"size", file.size.to_string().as_bytes());
    }
    tree.to_xml(b"\t")
}

fn attribute_integer(text: &[u8], min: i64, max: i64) -> i64 {
    numbers::integer(text, min, max)
}

/// Reads `firmware.xml`. None if it cannot be read or is damaged.
pub fn read_snapshot(data: &[u8]) -> Option<Vec<Record>> {
    let owned;
    let text = match xml::to_utf8(data) {
        Cow::Owned(text) => {
            owned = text;
            &owned[..]
        }
        Cow::Borrowed(text) => text,
    };
    let (tree, error) = Tree::parse(text.to_vec(), false);
    if error.is_some() {
        return None;
    }
    let root = tree.child(ROOT, b"rommFirmware");
    let mut firmware = Vec::new();
    let mut node = tree.first_child(root);
    while node != ROOT {
        if tree.name(node) == b"firmware" {
            let attribute = |name: &[u8]| tree.attribute(node, name).unwrap_or_default();
            let id = attribute_integer(attribute(b"id"), i32::MIN.into(), i32::MAX.into()) as i32;
            let file_name = attribute(b"file").to_vec();
            if id > 0 && !file_name.is_empty() {
                firmware.push(Record {
                    id,
                    platform_id: attribute_integer(
                        attribute(b"platform"),
                        i32::MIN.into(),
                        i32::MAX.into(),
                    ) as i32,
                    system: attribute(b"system").to_vec(),
                    file_name,
                    md5: attribute(b"md5").to_vec(),
                    size: attribute_integer(attribute(b"size"), i64::MIN, i64::MAX),
                });
            }
        }
        node = tree.next(node);
    }
    Some(firmware)
}

/// Writes `firmware.xml`; the old file stays whole until the new one is complete.
pub fn write_snapshot(path: &Path, firmware: &[Record]) -> bool {
    replace(path, &snapshot_xml(firmware), Kind::Temporary).is_ok()
}

/// Reads `firmware.xml` from its file.
pub fn read_snapshot_file(path: &Path) -> Option<Vec<Record>> {
    read_snapshot(&std::fs::read(path).ok()?)
}

/// The missing files of `system` only, as `--filter` of `batocera-systems` matches by substring.
pub fn report_for_system(lines: &[&[u8]], system: &[u8]) -> Vec<Missing> {
    let mut missing = report(lines);
    if !system.is_empty() {
        missing.retain(|item| item.system == system);
    }
    missing
}

/// A firmware file of the server, with the fields needed to choose and download it.
pub struct Source<'a> {
    pub id: i32,
    pub system: &'a [u8],
    pub name: &'a [u8],
    pub md5: &'a [u8],
}

/// One step of the download of firmware files, in the order of the lists: a file to fetch (the index of its source,
/// where it goes and what is shown as progress), a file that fails, or a missing file the server does not have.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum DownloadStep {
    Job {
        source: usize,
        destination: Vec<u8>,
        display: Vec<u8>,
    },
    Failed,
    NotAvailable,
}

pub struct DownloadPlan {
    pub steps: Vec<DownloadStep>,
    /// When RomM is not usable or has no firmware, every file is unavailable at once.
    pub unavailable: usize,
}

/// Plans the downloads of every firmware file (`only_missing` false) or of the missing BIOS files.
/// `exists` receives the destination of a file: existing files are skipped. The order of the steps is the order of the
/// lists, so that a cancellation stops at the same file as before.
pub fn download_plan(
    usable: bool,
    firmware: &[Source],
    only_missing: bool,
    missing: Option<&[Missing]>,
    bios_folder: &[u8],
    exists: impl Fn(&[u8]) -> bool,
) -> DownloadPlan {
    if !usable || firmware.is_empty() {
        let count = if only_missing {
            missing.map_or(0, <[Missing]>::len)
        } else {
            firmware.len()
        };
        return DownloadPlan {
            steps: Vec::new(),
            unavailable: count,
        };
    }

    let mut steps = Vec::new();
    if !only_missing {
        for (index, file) in firmware.iter().enumerate() {
            let name = file_name(file.name);
            if name.is_empty() || name == b"." || name == b".." {
                steps.push(DownloadStep::Failed);
                continue;
            }
            let destination = generic(&[bios_folder, b"/", name].concat()).into_owned();
            if exists(&destination) {
                continue;
            }
            steps.push(DownloadStep::Job {
                source: index,
                destination,
                display: name.to_vec(),
            });
        }
        return DownloadPlan {
            steps,
            unavailable: 0,
        };
    }

    let views: Vec<Firmware> = firmware
        .iter()
        .map(|file| Firmware {
            system: file.system,
            name: file.name,
            md5: file.md5,
        })
        .collect();
    for item in missing.unwrap_or_default() {
        let destination = destination(&item.path, bios_folder);
        if destination.is_empty() {
            steps.push(DownloadStep::Failed);
            continue;
        }
        let Some(source) = find(item, &views) else {
            steps.push(DownloadStep::NotAvailable);
            continue;
        };
        if exists(&destination) {
            continue;
        }
        steps.push(DownloadStep::Job {
            source,
            destination,
            display: item.path.clone(),
        });
    }
    DownloadPlan {
        steps,
        unavailable: 0,
    }
}

static CHECKED: Mutex<Option<Vec<u8>>> = Mutex::new(None);

fn checked_lock() -> MutexGuard<'static, Option<Vec<u8>>> {
    CHECKED.lock().unwrap_or_else(PoisonError::into_inner)
}

/// Remembers the game whose BIOS files were just checked.
pub fn mark_launch_checked(path: &[u8]) {
    *checked_lock() = Some(path.to_vec());
}

/// Consumes the mark of this game: true when its BIOS files were already checked.
pub fn consume_launch_checked(path: &[u8]) -> bool {
    let mut checked = checked_lock();
    let is_same = checked
        .as_deref()
        .is_some_and(|other| !other.is_empty() && other == path);
    if is_same {
        *checked = None;
    }
    is_same
}

/// The missing firmware files of `system` from `firmware.xml`. Empty if the file cannot be read.
pub fn missing_firmware_from_snapshot_file(
    path: &Path,
    system: &[u8],
    bios_folder: &[u8],
    exists: impl Fn(&[u8]) -> bool,
) -> Vec<Missing> {
    std::fs::read(path)
        .ok()
        .and_then(|data| missing_firmware_from_snapshot(&data, system, bios_folder, exists))
        .unwrap_or_default()
}

/// The missing firmware files of `system` from the contents of `firmware.xml`. None if the file cannot be read.
pub fn missing_firmware_from_snapshot(
    data: &[u8],
    system: &[u8],
    bios_folder: &[u8],
    exists: impl Fn(&[u8]) -> bool,
) -> Option<Vec<Missing>> {
    let firmware = read_snapshot(data)?;
    let views = firmware.iter().map(|file| Firmware {
        system: &file.system,
        name: &file.file_name,
        md5: &file.md5,
    });
    Some(missing_firmware(views, system, bios_folder, exists))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_the_missing_files() {
        let md5 = "0123456789abcdef0123456789ABCDEF";
        let lines = [
            format!("MISSING {md5} before any system"),
            " > snes ".to_string(),
            format!("MISSING {md5} or {md5} bios/with  space.bin"),
            format!("UNTESTED {md5} bios/other.bin"),
            "MISSING - any.bin".to_string(),
            "MISSING -".to_string(),
        ];
        let lines: Vec<_> = lines.iter().map(|line| line.as_bytes()).collect();
        let found = report(&lines);
        assert_eq!(found.len(), 2);
        assert_eq!(found[0].system, b"snes");
        assert_eq!(found[0].path, b"bios/with space.bin");
        assert_eq!(found[0].md5s, vec![lower(md5.as_bytes()); 2]);
        assert_eq!(found[1].path, b"any.bin");
        assert!(found[1].md5s.is_empty());
    }

    #[test]
    fn checksum_before_name() {
        let file = |system: &'static str, name: &'static str, md5: &'static str| Firmware {
            system: system.as_bytes(),
            name: name.as_bytes(),
            md5: md5.as_bytes(),
        };
        let files = [
            file("nes", "a.bin", "11"),
            file("gb", "B.bin", "AA"),
            file("gb", "c.bin", "aa"),
        ];
        let find = |path: &str, md5s: &[&[u8]]| {
            let missing = Missing {
                system: b"gb".to_vec(),
                path: path.as_bytes().to_vec(),
                md5s: md5s.iter().map(|md5| md5.to_vec()).collect(),
            };
            super::find(&missing, &files)
        };
        assert_eq!(find("bios/c.bin", &[b"aa"]), Some(2));
        assert_eq!(find("bios/x.bin", &[b"aa"]), Some(1));
        assert_eq!(find("bios/a.bin", &[b"22"]), None);
        assert_eq!(find("bios/b.bin", &[]), Some(1));
        assert_eq!(find("bios/a.bin", &[]), None);
    }

    #[test]
    fn files_of_the_server() {
        let json = br#"[
            {"id": 1, "platform_id": 2, "file_name": "a/b.bin", "md5_hash": "AB", "file_size_bytes": 5000000000},
            {"id": 2, "file_name": "gone.bin", "missing_from_fs": true},
            {"id": 0, "file_name": "a.bin"}, {"id": 3, "file_name": ""}, 5,
            {"id": 4, "file_name": "c.bin", "missing_from_fs": null}]"#;
        let json = crate::json::Json::parse(json).unwrap();
        let files: Vec<_> = server_files(View::root(&json))
            .map(|file| (file.id, file.platform, file.name, file.md5, file.size))
            .collect();
        let first = (1, 2, &b"b.bin"[..], b"ab".to_vec(), 5_000_000_000);
        assert_eq!(files, [first, (4, 0, b"c.bin", Vec::new(), 0)]);
    }

    #[test]
    fn firmware_snapshot() {
        let firmware = [
            Record {
                id: 7,
                platform_id: 2,
                system: b"snes".to_vec(),
                file_name: b"bios/a & b.bin".to_vec(),
                md5: b"0123456789abcdef0123456789abcdef".to_vec(),
                size: 5_000_000_000,
            },
            Record {
                id: 9,
                platform_id: 0,
                system: Vec::new(),
                file_name: b"c.bin".to_vec(),
                md5: Vec::new(),
                size: 0,
            },
        ];
        let xml = snapshot_xml(&firmware);
        let text = String::from_utf8(xml.clone()).unwrap();
        assert!(text.starts_with("<?xml version=\"1.0\"?>\n<rommFirmware version=\"1\">\n\t<firmware id=\"7\" platform=\"2\" system=\"snes\" file=\"bios/a &amp; b.bin\" md5=\"0123456789abcdef0123456789abcdef\" size=\"5000000000\" />\n"));
        assert_eq!(read_snapshot(&xml), Some(firmware.to_vec()));

        let skipped = br#"<rommFirmware version="1"><firmware id="0" file="a.bin"/><firmware id="3" file=""/><firmware id="4" platform="0x10" file="d.bin" size="abc"/></rommFirmware>"#;
        assert_eq!(
            read_snapshot(skipped),
            Some(vec![Record {
                id: 4,
                platform_id: 16,
                system: Vec::new(),
                file_name: b"d.bin".to_vec(),
                md5: Vec::new(),
                size: 0,
            }])
        );
        assert_eq!(read_snapshot(b"<other/>"), Some(Vec::new()));
        assert_eq!(read_snapshot(b"<rommFirmware>"), None);

        let folder = std::env::temp_dir().join(format!("es-firmware-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let path = folder.join("firmware.xml");
        assert!(write_snapshot(&path, &firmware));
        assert_eq!(read_snapshot_file(&path), Some(firmware.to_vec()));
        assert!(!write_snapshot(&folder, &firmware)); // a folder cannot be replaced
        std::fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn bios_paths_and_missing_files() {
        let bios = b"/data/es/bios";
        assert_eq!(
            destination(b"/userdata/bios/sub/x.bin", bios),
            b"/data/es/bios/sub/x.bin"
        );
        assert_eq!(destination(b"bios/nes.zip", bios), b"/data/es/bios/nes.zip");
        assert_eq!(
            destination(b"sub/a\\b.bin", bios),
            b"/data/es/bios/sub/a/b.bin"
        );
        for bad in [&b""[..], b"/etc/passwd", b"../x", b"bios/../x", b"bios/"] {
            assert_eq!(destination(bad, bios), Vec::<u8>::new(), "{bad:?}");
        }

        let file = |system: &'static str, name: &'static str, md5: &'static str| Firmware {
            system: system.as_bytes(),
            name: name.as_bytes(),
            md5: md5.as_bytes(),
        };
        let firmware = [
            file("snes", "bios/snes/a.bin", "ABCD"),
            file("snes", "bios/snes/b.bin", ""),
            file("nes", "bios/nes.zip", "ef"),
        ];
        let missing = missing_firmware(firmware, b"snes", bios, |path| {
            path == b"/data/es/bios/a.bin"
        });
        assert_eq!(
            missing,
            [Missing {
                system: b"snes".to_vec(),
                path: b"bios/b.bin".to_vec(),
                md5s: Vec::new(),
            }]
        );
        let all = missing_firmware(
            [
                file("snes", "bios/a.bin", "ABCD"),
                file("nes", "bios/sub/nes.zip", ""),
            ],
            b"",
            bios,
            |_| false,
        );
        assert_eq!(all.len(), 2);
        assert_eq!(all[0].path, b"bios/a.bin");
        assert_eq!(all[0].md5s, [b"abcd".to_vec()]);
        assert_eq!(all[1].path, b"bios/nes.zip");
    }

    #[test]
    fn filters_and_plans_downloads() {
        let lines = [
            &b"> snes"[..],
            b"MISSING - bios/snes.bin",
            b"> snes-msu1",
            b"MISSING - bios/msu.bin",
        ];
        let all = report_for_system(&lines, b"");
        assert_eq!(all.len(), 2);
        let snes = report_for_system(&lines, b"snes");
        assert_eq!(snes.len(), 1);
        assert_eq!(snes[0].path, b"bios/snes.bin");
        assert!(report_for_system(&lines, b"nes").is_empty());

        let firmware = [
            Source {
                id: 1,
                system: b"snes",
                name: b"bios/snes.bin",
                md5: b"AA",
            },
            Source {
                id: 2,
                system: b"nes",
                name: b"bios/nes.bin",
                md5: b"BB",
            },
        ];
        let bios = b"/bios";
        let exists = |path: &[u8]| path == b"/bios/nes.bin";
        let plan = download_plan(true, &firmware, false, None, bios, exists);
        assert_eq!(plan.unavailable, 0);
        assert_eq!(
            plan.steps,
            [DownloadStep::Job {
                source: 0,
                destination: b"/bios/snes.bin".to_vec(),
                display: b"snes.bin".to_vec(),
            }]
        );

        let missing = [
            Missing {
                system: b"snes".to_vec(),
                path: b"/userdata/bios/snes.bin".to_vec(),
                md5s: vec![b"aa".to_vec()],
            },
            Missing {
                system: b"snes".to_vec(),
                path: b"bios/unknown.bin".to_vec(),
                md5s: Vec::new(),
            },
            Missing {
                system: b"snes".to_vec(),
                path: b"bios/..".to_vec(),
                md5s: Vec::new(),
            },
        ];
        let plan = download_plan(true, &firmware, true, Some(&missing), bios, |path| {
            path == b"/bios/nes.bin"
        });
        assert_eq!(
            plan.steps,
            [
                DownloadStep::Job {
                    source: 0,
                    destination: b"/bios/snes.bin".to_vec(),
                    display: b"/userdata/bios/snes.bin".to_vec(),
                },
                DownloadStep::NotAvailable,
                DownloadStep::Failed,
            ]
        );

        let inactive = download_plan(false, &firmware, true, Some(&missing), bios, |_| false);
        assert!(inactive.steps.is_empty());
        assert_eq!(inactive.unavailable, missing.len());
        let no_files = download_plan(false, &firmware, false, None, bios, |_| false);
        assert_eq!(no_files.unavailable, firmware.len());
    }

    #[test]
    fn launch_check_mark() {
        mark_launch_checked(b"/roms/a.sfc");
        assert!(!consume_launch_checked(b"/roms/b.sfc"));
        assert!(consume_launch_checked(b"/roms/a.sfc"));
        assert!(!consume_launch_checked(b"/roms/a.sfc"));
        mark_launch_checked(b"");
        assert!(!consume_launch_checked(b""));
    }

    #[test]
    fn missing_from_snapshot() {
        let data = br#"<rommFirmware version="1"><firmware id="1" platform="2" system="snes" file="bios/a.bin" md5="aa" size="7"/></rommFirmware>"#;
        let missing = missing_firmware_from_snapshot(data, b"snes", b"/bios", |_| false).unwrap();
        assert_eq!(missing.len(), 1);
        assert_eq!(missing[0].path, b"bios/a.bin");
        assert!(missing_firmware_from_snapshot(b"<bad", b"snes", b"/bios", |_| false).is_none());
    }
}
