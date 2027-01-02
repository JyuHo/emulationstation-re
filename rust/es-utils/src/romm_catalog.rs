//! The snapshot of a RomM library: one XML file per system, with one `<rom>` per game. The
//! attributes carry the RomM-only data (ids, parts, media URLs and cache files) that must not be
//! copied into the user's gamelist.xml; it is plain XML, so the file stays readable.

use crate::numbers;
use crate::replace::{replace, Kind};
use crate::romm_medias::{COUNT, MEDIAS};
use crate::xml;
use crate::xml_tree::{Tree, ROOT};
use std::borrow::Cow;
use std::path::Path;

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Part {
    pub id: i32,
    pub path: Vec<u8>,
    pub size: i64,
    pub rom_id: i32,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Record {
    pub rom_id: i32,
    pub platform_id: i32,
    pub file_id: i32,
    pub size: i64,
    pub system: Vec<u8>,
    pub file_name: Vec<u8>,
    pub updated_at: Vec<u8>,
    pub in_playlist: i32,
    pub kind: Vec<u8>,
    pub folder_name: Vec<u8>,
    pub parts: Vec<Part>,
    pub discs: Vec<Vec<u8>>,
    /// One for each `Romm::Media`, in the same order.
    pub media_url: [Vec<u8>; COUNT],
    pub media_file: [Vec<u8>; COUNT],
    pub media_size: [i64; COUNT],
    pub cheevos_id: i32,
    pub cheevos_hash: Vec<u8>,
    pub name: Vec<u8>,
    pub desc: Vec<u8>,
    pub release_date: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    pub genre: Vec<u8>,
    pub players: Vec<u8>,
    pub rating: Vec<u8>,
}

fn integer(text: &[u8], min: i64, max: i64) -> i64 {
    numbers::integer(text, min, max)
}

fn int_attribute(tree: &Tree, node: u32, name: &[u8]) -> i32 {
    let text = tree.attribute(node, name).unwrap_or_default();
    integer(text, i32::MIN.into(), i32::MAX.into()) as i32
}

fn long_attribute(tree: &Tree, node: u32, name: &[u8]) -> i64 {
    let text = tree.attribute(node, name).unwrap_or_default();
    integer(text, i64::MIN, i64::MAX)
}

fn text_child(tree: &Tree, node: u32, name: &[u8]) -> Vec<u8> {
    let child = tree.child(node, name);
    if child == ROOT {
        Vec::new()
    } else {
        tree.text(child).to_vec()
    }
}

fn add_text(tree: &mut Tree, node: u32, name: &[u8], value: &[u8]) {
    if !value.is_empty() {
        let child = tree.append(node, name);
        tree.set_text(child, value);
    }
}

/// The contents of one snapshot file.
pub fn snapshot_xml<'a>(system: &[u8], records: impl IntoIterator<Item = &'a Record>) -> Vec<u8> {
    let mut tree = Tree::default();
    let root = tree.append(ROOT, b"rommLibrary");
    tree.add_attribute(root, b"version", b"1");
    tree.add_attribute(root, b"system", system);

    for record in records {
        let rom = tree.append(root, b"rom");
        tree.add_attribute(rom, b"id", record.rom_id.to_string().as_bytes());
        tree.add_attribute(rom, b"platform", record.platform_id.to_string().as_bytes());
        tree.add_attribute(rom, b"fileId", record.file_id.to_string().as_bytes());
        tree.add_attribute(rom, b"file", &record.file_name);
        tree.add_attribute(rom, b"size", record.size.to_string().as_bytes());
        tree.add_attribute(rom, b"updated", &record.updated_at);

        if record.in_playlist > 0 {
            tree.add_attribute(
                rom,
                b"inPlaylist",
                record.in_playlist.to_string().as_bytes(),
            );
        }

        if !record.kind.is_empty() {
            tree.add_attribute(rom, b"kind", &record.kind);
            tree.add_attribute(rom, b"folder", &record.folder_name);

            for part in &record.parts {
                let node = tree.append(rom, b"part");
                tree.add_attribute(node, b"id", part.id.to_string().as_bytes());
                tree.add_attribute(node, b"path", &part.path);
                tree.add_attribute(node, b"size", part.size.to_string().as_bytes());
                if part.rom_id > 0 {
                    tree.add_attribute(node, b"rom", part.rom_id.to_string().as_bytes());
                }
            }

            for disc in &record.discs {
                let node = tree.append(rom, b"disc");
                tree.add_attribute(node, b"path", disc);
            }
        }

        for (index, media) in MEDIAS.iter().enumerate() {
            let key = media.key.as_bytes();
            if !record.media_url[index].is_empty() {
                tree.add_attribute(rom, key, &record.media_url[index]);
            }
            if !record.media_file[index].is_empty() {
                tree.add_attribute(rom, &[key, b"File"].concat(), &record.media_file[index]);
            }
            if record.media_size[index] > 0 {
                tree.add_attribute(
                    rom,
                    &[key, b"Size"].concat(),
                    record.media_size[index].to_string().as_bytes(),
                );
            }
        }

        if record.cheevos_id > 0 {
            tree.add_attribute(rom, b"cheevosId", record.cheevos_id.to_string().as_bytes());
        }
        if !record.cheevos_hash.is_empty() {
            tree.add_attribute(rom, b"cheevosHash", &record.cheevos_hash);
        }

        add_text(&mut tree, rom, b"name", &record.name);
        add_text(&mut tree, rom, b"desc", &record.desc);
        add_text(&mut tree, rom, b"releasedate", &record.release_date);
        add_text(&mut tree, rom, b"developer", &record.developer);
        add_text(&mut tree, rom, b"publisher", &record.publisher);
        add_text(&mut tree, rom, b"genre", &record.genre);
        add_text(&mut tree, rom, b"players", &record.players);
        add_text(&mut tree, rom, b"rating", &record.rating);
    }

    tree.to_xml(b"\t")
}

/// Reads a library snapshot. None if it cannot be read, is damaged or has no `rommLibrary` root.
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
    let root = tree.child(ROOT, b"rommLibrary");
    if root == ROOT {
        return None;
    }
    let system = tree.attribute(root, b"system").unwrap_or_default().to_vec();

    let mut records = Vec::new();
    let mut node = tree.first_child(root);
    while node != ROOT {
        if tree.name(node) == b"rom" {
            let mut record = Record {
                rom_id: int_attribute(&tree, node, b"id"),
                platform_id: int_attribute(&tree, node, b"platform"),
                file_id: int_attribute(&tree, node, b"fileId"),
                size: long_attribute(&tree, node, b"size"),
                file_name: tree.attribute(node, b"file").unwrap_or_default().to_vec(),
                updated_at: tree
                    .attribute(node, b"updated")
                    .unwrap_or_default()
                    .to_vec(),
                kind: tree.attribute(node, b"kind").unwrap_or_default().to_vec(),
                in_playlist: int_attribute(&tree, node, b"inPlaylist"),
                folder_name: tree.attribute(node, b"folder").unwrap_or_default().to_vec(),
                system: system.clone(),
                ..Record::default()
            };

            let mut child = tree.first_child(node);
            while child != ROOT {
                match tree.name(child) {
                    b"part" => record.parts.push(Part {
                        id: int_attribute(&tree, child, b"id"),
                        path: tree.attribute(child, b"path").unwrap_or_default().to_vec(),
                        size: long_attribute(&tree, child, b"size"),
                        rom_id: int_attribute(&tree, child, b"rom"),
                    }),
                    b"disc" => record
                        .discs
                        .push(tree.attribute(child, b"path").unwrap_or_default().to_vec()),
                    _ => {}
                }
                child = tree.next(child);
            }

            for (index, media) in MEDIAS.iter().enumerate() {
                let key = media.key.as_bytes();
                record.media_url[index] = tree.attribute(node, key).unwrap_or_default().to_vec();
                record.media_file[index] = tree
                    .attribute(node, &[key, b"File"].concat())
                    .unwrap_or_default()
                    .to_vec();
                record.media_size[index] = long_attribute(&tree, node, &[key, b"Size"].concat());
            }
            record.cheevos_id = int_attribute(&tree, node, b"cheevosId");
            record.cheevos_hash = tree
                .attribute(node, b"cheevosHash")
                .unwrap_or_default()
                .to_vec();
            record.name = text_child(&tree, node, b"name");
            record.desc = text_child(&tree, node, b"desc");
            record.release_date = text_child(&tree, node, b"releasedate");
            record.developer = text_child(&tree, node, b"developer");
            record.publisher = text_child(&tree, node, b"publisher");
            record.genre = text_child(&tree, node, b"genre");
            record.players = text_child(&tree, node, b"players");
            record.rating = text_child(&tree, node, b"rating");

            if record.rom_id > 0 && !record.file_name.is_empty() {
                records.push(record);
            }
        }
        node = tree.next(node);
    }
    Some(records)
}

/// Writes a library snapshot; the old file stays whole until the new one is complete.
pub fn write_snapshot(path: &Path, system: &[u8], records: &[Record]) -> bool {
    replace(path, &snapshot_xml(system, records), Kind::Temporary).is_ok()
}

/// Reads a library snapshot from its file.
pub fn read_snapshot_file(path: &Path) -> Option<Vec<Record>> {
    read_snapshot(&std::fs::read(path).ok()?)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn media(index: usize, url: &[u8], file: &[u8], size: i64) -> Record {
        let mut record = Record::default();
        record.media_url[index] = url.to_vec();
        record.media_file[index] = file.to_vec();
        record.media_size[index] = size;
        record
    }

    #[test]
    fn snapshot_round_trip() {
        let mut first = media(0, b"/media/cover.png", b"cover.png", 1200);
        first.rom_id = 7;
        first.platform_id = 2;
        first.file_id = 9;
        first.size = 5_000_000_000;
        first.system = b"snes".to_vec();
        first.file_name = b"Game & Co.zip".to_vec();
        first.updated_at = b"2026-12-31T08:00:00Z".to_vec();
        first.in_playlist = 12;
        first.kind = b"m3u".to_vec();
        first.folder_name = b"Game".to_vec();
        first.parts = vec![
            Part {
                id: 1,
                path: b"disc 1.chd".to_vec(),
                size: 100,
                rom_id: 0,
            },
            Part {
                id: 2,
                path: b"disc 2.chd".to_vec(),
                size: 200,
                rom_id: 13,
            },
        ];
        first.discs = vec![b"disc 1.chd".to_vec(), b"disc 2.chd".to_vec()];
        first.media_size[2] = 42;
        first.media_url[2] = b"/media/walkthrough.pdf".to_vec();
        first.cheevos_id = 55;
        first.cheevos_hash = b"0123456789abcdef0123456789abcdef".to_vec();
        first.name = b"Game <1>".to_vec();
        first.desc = b"A & B".to_vec();
        first.release_date = b"1991-01-01".to_vec();
        first.developer = b"Dev".to_vec();
        first.publisher = b"Pub".to_vec();
        first.genre = b"Platform".to_vec();
        first.players = b"2".to_vec();
        first.rating = b"0.8".to_vec();

        let mut second = media(17, b"/media/large.png", b"large.png", 0);
        second.rom_id = 8;
        second.file_name = b"Other.zip".to_vec();
        second.system = b"snes".to_vec();

        let records = [first, second];
        let xml = snapshot_xml(b"snes", &records);
        let text = String::from_utf8(xml.clone()).unwrap();
        assert!(text.starts_with("<?xml version=\"1.0\"?>\n<rommLibrary version=\"1\" system=\"snes\">\n\t<rom id=\"7\" platform=\"2\" fileId=\"9\" file=\"Game &amp; Co.zip\" size=\"5000000000\" updated=\"2026-12-31T08:00:00Z\" inPlaylist=\"12\" kind=\"m3u\" folder=\"Game\" "));
        assert!(text.contains("\t\t<part id=\"1\" path=\"disc 1.chd\" size=\"100\" />"));
        assert!(text.contains("\t\t<part id=\"2\" path=\"disc 2.chd\" size=\"200\" rom=\"13\" />"));
        assert!(text.contains("\t\t<disc path=\"disc 2.chd\" />"));
        assert!(
            text.contains(" cover=\"/media/cover.png\" coverFile=\"cover.png\" coverSize=\"1200\"")
        );
        assert!(text.contains(" walkthrough=\"/media/walkthrough.pdf\" walkthroughSize=\"42\""));
        assert!(text.contains(" cheevosId=\"55\" cheevosHash=\"0123456789abcdef0123456789abcdef\""));
        assert!(text.contains("\t\t<name>Game &lt;1&gt;</name>\n\t\t<desc>A &amp; B</desc>\n"));
        assert!(text.contains(" coverlarge=\"/media/large.png\" coverlargeFile=\"large.png\""));
        assert_eq!(read_snapshot(&xml), Some(records.to_vec()));
    }

    #[test]
    fn partial_and_damaged_files() {
        let skipped = br#"<rommLibrary version="1" system="nes"><rom id="0" file="a.nes"/><rom id="3" file=""/><rom id="4" platform="0x10" file="b.nes" size="abc"><part id="1" path="p"/><disc path="d"/><name>B</name></rom></rommLibrary>"#;
        let records = read_snapshot(skipped).unwrap();
        assert_eq!(records.len(), 1);
        assert_eq!(records[0].rom_id, 4);
        assert_eq!(records[0].platform_id, 16);
        assert_eq!(records[0].file_name, b"b.nes");
        assert_eq!(records[0].size, 0);
        assert_eq!(records[0].system, b"nes");
        assert_eq!(
            records[0].parts,
            [Part {
                id: 1,
                path: b"p".to_vec(),
                size: 0,
                rom_id: 0,
            }]
        );
        assert_eq!(records[0].discs, [b"d".to_vec()]);
        assert_eq!(records[0].name, b"B");

        assert_eq!(read_snapshot(b"<other/>"), None);
        assert_eq!(read_snapshot(b"<rommLibrary>"), None);
        assert_eq!(read_snapshot(b"<rommLibrary/>"), Some(Vec::new()));
    }

    #[test]
    fn snapshot_file() {
        let folder = std::env::temp_dir().join(format!("es-catalog-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let path = folder.join("snes.xml");
        let record = media(0, b"/media/cover.png", b"cover.png", 12);
        let records = [Record {
            rom_id: 1,
            system: b"snes".to_vec(),
            file_name: b"a.zip".to_vec(),
            ..record
        }];
        assert!(write_snapshot(&path, b"snes", &records));
        assert_eq!(read_snapshot_file(&path), Some(records.to_vec()));
        assert!(!write_snapshot(&folder, b"snes", &records));
        assert_eq!(read_snapshot_file(&folder.join("missing.xml")), None);
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
