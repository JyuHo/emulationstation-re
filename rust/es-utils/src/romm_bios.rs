//! The BIOS files that miss, as `batocera-systems` lists them, and the file of `RomM` to use for each.

use crate::case::lower;
use crate::json_view::View;
use crate::path::file_name;
use crate::text::trim;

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
}
