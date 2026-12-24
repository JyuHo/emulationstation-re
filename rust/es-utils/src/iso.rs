//! Reads the small files of a disc image that name the game. Only the needed sectors are read, never the whole image.

use std::fs::File;
use std::io;
use std::os::unix::ffi::OsStrExt;
use std::os::unix::fs::FileExt;
use std::path::Path;

/// The data of a sector
const SECTOR: usize = 2048;
/// More than any disc has: a damaged image can announce 4 GB
const MAX_FOLDER: u32 = 64 * 1024 * 1024;
const MAX_FILE: u32 = 1024 * 1024 - 1;

/// The end of the path from its last dot, in lowercase
pub fn extension(path: &Path) -> Vec<u8> {
    let path = path.as_os_str().as_bytes();
    let dot = path.iter().rposition(|&byte| byte == b'.');
    dot.map_or_else(Vec::new, |dot| path[dot..].to_ascii_lowercase())
}

fn number(bytes: &[u8]) -> u32 {
    u32::from_le_bytes([bytes[0], bytes[1], bytes[2], bytes[3]])
}

/// A file or a folder of the disc
#[derive(Clone, Copy)]
struct Entry {
    sector: u32,
    size: u32,
}

impl Entry {
    /// `record` has at least 33 bytes
    fn new(record: &[u8]) -> Self {
        Self {
            sector: number(&record[2..]),
            size: number(&record[10..]),
        }
    }
}

struct Image {
    file: File,
    /// With what a raw image has around the data
    sector_size: u64,
    data_offset: u64,
}

impl Image {
    fn open(path: &Path) -> io::Result<Option<Self>> {
        let extension = extension(path);
        if ![&b".iso"[..], b".img", b".bin"].contains(&&extension[..]) {
            return Ok(None); // CHD, CSO and CUE need more than this
        }
        let file = File::open(path)?;
        let size = file.metadata()?.len();
        let (sector_size, data_offset) = match &extension[..] {
            b".bin" if size % 2352 == 0 => (2352, 16),
            b".bin" if size % 2048 != 0 => return Ok(None),
            _ => (2048, 0),
        };
        Ok(Some(Self {
            file,
            sector_size,
            data_offset,
        }))
    }

    fn read_sector(&self, sector: u64, data: &mut [u8]) -> io::Result<()> {
        let start = sector * self.sector_size + self.data_offset;
        self.file.read_exact_at(data, start)
    }

    fn root(&self) -> io::Result<Option<Entry>> {
        let mut volume = [0; SECTOR];
        self.read_sector(16, &mut volume)?;
        let root = Entry::new(&volume[156..]);
        let is_right = &volume[1..6] == b"CD001" && root.size >= 34;
        Ok(is_right.then_some(root))
    }

    /// The first entry of the folder whose name starts with `name`, that is in uppercase
    fn find(&self, folder: Entry, name: &[u8]) -> io::Result<Option<Entry>> {
        if folder.size > MAX_FOLDER {
            return Ok(None);
        }
        let mut records = Vec::new();
        for sector in 0..folder.size.div_ceil(SECTOR as u32) {
            let left = folder.size as usize - records.len();
            let mut data = [0; SECTOR];
            let data = &mut data[..left.min(SECTOR)];
            self.read_sector(u64::from(folder.sector) + u64::from(sector), data)?;
            records.extend_from_slice(data);
        }
        Ok(records
            .chunks(SECTOR)
            .find_map(|sector| find_record(sector, name)))
    }

    fn read(&self, entry: Entry) -> io::Result<Vec<u8>> {
        let mut content = Vec::new();
        for sector in 0..entry.size.div_ceil(SECTOR as u32) {
            let mut data = [0; SECTOR];
            self.read_sector(u64::from(entry.sector) + u64::from(sector), &mut data)?;
            content.extend_from_slice(&data);
        }
        content.truncate(entry.size as usize);
        Ok(content)
    }
}

/// A record never goes on in the next sector: what is left of this one is empty
fn find_record(mut sector: &[u8], name: &[u8]) -> Option<Entry> {
    while sector.len() > 33 {
        let length = usize::from(sector[0]);
        if length < 33 || length > sector.len() {
            return None;
        }
        let (record, next) = sector.split_at(length);
        let end = 33 + usize::from(record[32]);
        let found = record.get(33..end).map(<[u8]>::to_ascii_uppercase);
        if found.is_some_and(|found| found.starts_with(name)) {
            return Some(Entry::new(record));
        }
        sector = next;
    }
    None
}

/// The content of a small file of the disc, from its folders and its name. None when it is not there.
pub fn read_file(image: &Path, names: &[&str]) -> io::Result<Option<Vec<u8>>> {
    let Some(image) = Image::open(image)? else {
        return Ok(None);
    };
    let mut entry = image.root()?;
    for name in names {
        let Some(folder) = entry else {
            return Ok(None);
        };
        entry = image.find(folder, name.as_bytes())?;
    }
    match entry.filter(|entry| (1..=MAX_FILE).contains(&entry.size)) {
        Some(entry) => image.read(entry).map(Some),
        None => Ok(None),
    }
}
