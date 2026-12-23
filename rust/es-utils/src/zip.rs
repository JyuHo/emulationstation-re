//! Reads ZIP archives, ZIP64 included. Entries are stored or deflated; encrypted ones cannot be read.

use crate::crc32;
use crate::inflate::{damaged, inflate};
use std::cell::OnceCell;
use std::collections::HashMap;
use std::fs::File;
use std::io::{self, Read, Write};
use std::os::unix::fs::FileExt;
use std::path::Path;

const DIRECTORY_END: u32 = 0x0605_4b50;
const DIRECTORY_END_SIZE: usize = 22;
/// The end of the directory is searched in the end of the file: after it, there is only a comment of up to 64 KB.
const DIRECTORY_END_SEARCH: u64 = 68 * 1024;
const LOCATOR_64: u32 = 0x0706_4b50;
const LOCATOR_64_SIZE: u64 = 20;
const DIRECTORY_END_64: u32 = 0x0606_4b50;
const DIRECTORY_END_64_SIZE: u64 = 56;
const ENTRY: u32 = 0x0201_4b50;
const ENTRY_SIZE: usize = 46;
const FILE_HEADER: u32 = 0x0403_4b50;
const FILE_HEADER_SIZE: u64 = 30;

/// A size or a place that does not fit in 32 bits, and is in the additional fields.
const IN_FIELD_64: u64 = 0xffff_ffff;

const FLAG_ENCRYPTED: u16 = 1 | (1 << 6);
const FLAG_PATCH: u16 = 1 << 5;
const FLAG_UTF8: u16 = 1 << 11;
const FLAG_HIDDEN: u16 = 1 << 13;
const ATTRIBUTE_FOLDER: u32 = 0x10;

/// The characters of DOS, for the names of the archives that do not use UTF-8.
const DOS_LOW: &str = "\0☺☻♥♦♣♠•◘○◙♂♀♪♫☼►◄↕‼¶§▬↨↑↓→←∟↔▲▼";
const DOS_HIGH: &str = "⌂ÇüéâäàåçêëèïîìÄÅÉæÆôöòûùÿÖÜ¢£¥₧ƒáíóúñÑªº¿⌐¬½¼¡«»░▒▓│┤╡╢╖╕╣║╗╝╜╛┐└┴┬├─┼╞╟╚╔╩╦╠═╬╧╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀αßΓπΣσµτΦΘΩδ∞φε∩≡±≥≤⌠⌡÷≈°∙·√ⁿ²■\u{a0}";

fn from_dos(name: &[u8]) -> Vec<u8> {
    if name.iter().all(|byte| (0x20..0x7f).contains(byte)) {
        return name.to_vec();
    }
    let character = |byte: &u8| match byte {
        0..=0x1f => DOS_LOW.chars().nth(usize::from(*byte)),
        0x20..=0x7e => Some(char::from(*byte)),
        _ => DOS_HIGH.chars().nth(usize::from(*byte) - 0x7f),
    };
    name.iter().filter_map(character).collect::<String>().into()
}

fn u16_at(data: &[u8], place: usize) -> u16 {
    u16::from_le_bytes([data[place], data[place + 1]])
}

fn u32_at(data: &[u8], place: usize) -> u32 {
    u32::from(u16_at(data, place)) | (u32::from(u16_at(data, place + 2)) << 16)
}

fn u64_at(data: &[u8], place: usize) -> u64 {
    u64::from(u32_at(data, place)) | (u64::from(u32_at(data, place + 4)) << 32)
}

/// A file or a folder of an archive.
#[derive(Debug)]
pub struct Entry {
    /// In UTF-8, if the archive follows the rules
    pub name: Vec<u8>,
    raw_name: Vec<u8>,
    pub compressed_size: u64,
    pub size: u64,
    pub crc: u32,
    /// The date and the time of DOS, in local time
    pub date: u16,
    pub time: u16,
    place: u64,
    method: u16,
    flags: u16,
    is_folder: bool,
}

impl Entry {
    fn is_supported(&self) -> bool {
        matches!(self.method, 0 | 8) && self.flags & (FLAG_ENCRYPTED | FLAG_PATCH) == 0
    }

    /// `header` is the whole header, with the name and the fields.
    fn new(header: &[u8]) -> io::Result<Self> {
        let names = &header[ENTRY_SIZE..];
        let (raw_name, rest) = names.split_at(usize::from(u16_at(header, 28)));
        let fields = &rest[..usize::from(u16_at(header, 30))];

        let mut compressed_size = u64::from(u32_at(header, 20));
        let mut size = u64::from(u32_at(header, 24));
        let mut place = u64::from(u32_at(header, 42));
        if [compressed_size, size, place].contains(&IN_FIELD_64) {
            if let Some(field) = field_64(fields)? {
                let mut values = field.chunks_exact(8).map(|value| u64_at(value, 0));
                for value in [&mut size, &mut compressed_size, &mut place] {
                    if *value == IN_FIELD_64 {
                        *value = values.next().ok_or_else(damaged)?;
                    }
                }
            }
        }

        let flags = u16_at(header, 8);
        let is_folder = raw_name.ends_with(b"/") || u32_at(header, 38) & ATTRIBUTE_FOLDER != 0;
        let raw_name = raw_name.split(|byte| *byte == 0).next().unwrap_or_default();
        Ok(Self {
            name: if flags & FLAG_UTF8 != 0 {
                raw_name.to_vec()
            } else {
                from_dos(raw_name)
            },
            raw_name: raw_name.to_vec(),
            compressed_size,
            size,
            crc: u32_at(header, 16),
            date: u16_at(header, 14),
            time: u16_at(header, 12),
            place,
            method: u16_at(header, 10),
            flags,
            is_folder,
        })
    }
}

/// The additional field with the sizes that do not fit in 32 bits.
fn field_64(mut fields: &[u8]) -> io::Result<Option<&[u8]>> {
    while !fields.is_empty() {
        let (header, rest) = fields.split_at_checked(4).ok_or_else(damaged)?;
        let size = usize::from(u16_at(header, 2));
        let (field, rest) = rest.split_at_checked(size).ok_or_else(damaged)?;
        if u16_at(header, 0) == 1 {
            return Ok(Some(field));
        }
        fields = rest;
    }
    Ok(None)
}

/// Where the headers of the entries are.
struct Directory {
    entries: u64,
    size: u64,
    place: u64,
    disk: u32,
}

impl Directory {
    fn find(file: &File, file_size: u64) -> io::Result<Self> {
        let search = file_size.min(DIRECTORY_END_SEARCH);
        let mut end = vec![0; search as usize];
        file.read_exact_at(&mut end, file_size - search)?;
        let place = (0..=end
            .len()
            .checked_sub(DIRECTORY_END_SIZE)
            .ok_or_else(damaged)?)
            .rev()
            .find(|place| u32_at(&end, *place) == DIRECTORY_END)
            .ok_or_else(damaged)?;
        let record = &end[place..];

        let end_place = file_size - search + place as u64;
        if let Some(directory) = Self::find_64(file, file_size, end_place)? {
            return Ok(directory);
        }
        Self {
            entries: u64::from(u16_at(record, 10)),
            size: u64::from(u32_at(record, 12)),
            place: u64::from(u32_at(record, 16)),
            disk: u32::from(u16_at(record, 4)),
        }
        .checked(
            u64::from(u16_at(record, 8)),
            u32::from(u16_at(record, 6)),
            file_size,
        )
    }

    /// The directory of a ZIP64 archive: another record tells where it is, just before `end`.
    fn find_64(file: &File, file_size: u64, end: u64) -> io::Result<Option<Self>> {
        if end < LOCATOR_64_SIZE + DIRECTORY_END_64_SIZE {
            return Ok(None);
        }
        let mut locator = [0; LOCATOR_64_SIZE as usize];
        file.read_exact_at(&mut locator, end - LOCATOR_64_SIZE)?;
        if u32_at(&locator, 0) != LOCATOR_64 {
            return Ok(None);
        }
        let place = u64_at(&locator, 8);
        if place > file_size - DIRECTORY_END_64_SIZE {
            return Err(damaged());
        }
        let mut record = [0; DIRECTORY_END_64_SIZE as usize];
        file.read_exact_at(&mut record, place)?;
        if u32_at(&record, 0) != DIRECTORY_END_64 {
            return Ok(None);
        }
        let disks = u32_at(&locator, 16);
        if u64_at(&record, 4) < DIRECTORY_END_64_SIZE - 12 || disks != 1 {
            return Err(damaged());
        }
        Self {
            entries: u64_at(&record, 32),
            size: u64_at(&record, 40),
            place: u64_at(&record, 48),
            disk: u32_at(&record, 16),
        }
        .checked(u64_at(&record, 24), u32_at(&record, 20), file_size)
        .map(Some)
    }

    /// Refuses what does not fit in the file, and the archives in several files.
    fn checked(self, entries_here: u64, first_disk: u32, file_size: u64) -> io::Result<Self> {
        let one_disk = matches!((self.disk, first_disk), (0, 0) | (1, 1));
        let fits = self
            .place
            .checked_add(self.size)
            .is_some_and(|end| end <= file_size);
        let enough = self.entries <= self.size / ENTRY_SIZE as u64;
        if self.entries == entries_here && one_disk && fits && enough {
            Ok(self)
        } else {
            Err(damaged())
        }
    }
}

/// The entries by their names.
struct Names {
    exact: HashMap<Vec<u8>, usize>,
    /// The names as they are in the archive, in lower case
    lower: HashMap<Vec<u8>, usize>,
}

pub struct Archive {
    file: File,
    file_size: u64,
    entries: Vec<Entry>,
    names: OnceCell<Names>,
}

impl Archive {
    pub fn open(path: &Path) -> io::Result<Self> {
        let file = File::open(path)?;
        let file_size = file.metadata()?.len();
        let directory = Directory::find(&file, file_size)?;
        let mut headers = vec![0; usize::try_from(directory.size).map_err(|_| damaged())?];
        file.read_exact_at(&mut headers, directory.place)?;

        let mut entries = Vec::new();
        let mut rest = &headers[..];
        let mut has_field_64 = false;
        for _ in 0..directory.entries {
            let size = check_header(rest, directory.disk, file_size, &mut has_field_64)?;
            let (header, next) = rest.split_at(size);
            entries.extend(Entry::new(header).ok());
            rest = next;
        }
        Ok(Self {
            file,
            file_size,
            entries,
            names: OnceCell::new(),
        })
    }

    pub fn entries(&self) -> &[Entry] {
        &self.entries
    }

    /// The entry with this name or, if there is none, with a name that only differs by the case.
    pub fn find(&self, name: &[u8]) -> Option<&Entry> {
        let names = self.names.get_or_init(|| {
            let mut exact = HashMap::with_capacity(self.entries.len());
            let mut lower = HashMap::with_capacity(self.entries.len());
            for (i, entry) in self.entries.iter().enumerate() {
                exact.insert(entry.name.clone(), i);
                lower
                    .entry(entry.raw_name.to_ascii_lowercase())
                    .or_insert(i);
            }
            Names { exact, lower }
        });
        let found = names.exact.get(name);
        let place = found.or_else(|| names.lower.get(&name.to_ascii_lowercase()))?;
        self.entries.get(*place)
    }

    /// Gives the content piece by piece to `write`, with the place of the piece. There is never more than
    /// the size of the entry. An error at the end tells that what was given is wrong.
    pub fn read(
        &self,
        entry: &Entry,
        mut write: impl FnMut(u64, &[u8]) -> io::Result<()>,
    ) -> io::Result<()> {
        if entry.is_folder || entry.compressed_size == 0 {
            return Ok(());
        }
        if !entry.is_supported() {
            return Err(io::ErrorKind::Unsupported.into());
        }

        let mut header = [0; FILE_HEADER_SIZE as usize];
        self.file.read_exact_at(&mut header, entry.place)?;
        if u32_at(&header, 0) != FILE_HEADER {
            return Err(damaged());
        }
        let names = u64::from(u16_at(&header, 26)) + u64::from(u16_at(&header, 28));
        let place = entry.place.saturating_add(FILE_HEADER_SIZE + names);
        if self.file_size.saturating_sub(place) < entry.compressed_size {
            return Err(damaged());
        }

        let mut crc = 0;
        let mut done = 0;
        let mut check = |piece: &[u8]| {
            let end = done + piece.len() as u64;
            if end > entry.size {
                return Err(damaged());
            }
            crc = crc32::update(crc, piece);
            write(done, piece)?;
            done = end;
            Ok(())
        };
        let mut input = Part {
            file: &self.file,
            place,
            left: entry.compressed_size,
        };
        if entry.method == 0 {
            let mut buffer = vec![0; 64 * 1024];
            while input.left > 0 {
                let length = input.read(&mut buffer)?;
                if length == 0 {
                    return Err(io::ErrorKind::UnexpectedEof.into());
                }
                check(&buffer[..length])?;
            }
        } else {
            inflate(input, check)?;
        }

        if done == entry.size && crc == entry.crc {
            Ok(())
        } else {
            Err(damaged())
        }
    }

    /// Writes an entry in a file, which is not removed after an error.
    pub fn extract(&self, entry: &Entry, path: &Path) -> io::Result<()> {
        if entry.is_folder || !entry.is_supported() {
            return Err(io::ErrorKind::Unsupported.into());
        }
        let mut file = File::create(path)?;
        self.read(entry, |_, piece| file.write_all(piece))
    }
}

/// The size of the first header of `headers`, once it is known to be right.
fn check_header(
    headers: &[u8],
    disk: u32,
    file_size: u64,
    has_field_64: &mut bool,
) -> io::Result<usize> {
    if headers.len() < ENTRY_SIZE || u32_at(headers, 0) != ENTRY {
        return Err(damaged());
    }
    let length = |place| usize::from(u16_at(headers, place));
    let fields_place = ENTRY_SIZE + length(28);
    let fields_end = fields_place + length(30);
    let size = fields_end + length(32);
    if size > headers.len() {
        return Err(damaged());
    }

    let compressed_size = u64::from(u32_at(headers, 20));
    let content_size = u64::from(u32_at(headers, 24));
    let place = u64::from(u32_at(headers, 42));
    if !*has_field_64 && [compressed_size, content_size, place].contains(&IN_FIELD_64) {
        *has_field_64 = field_64(&headers[fields_place..fields_end])?.is_some();
    }
    if compressed_size != IN_FIELD_64 {
        let stored = u32_at(headers, 10) == 0; // with no time either: some archives are wrong but can be read
        let same_size = compressed_size == content_size;
        let empty = compressed_size == 0 && content_size != 0;
        if content_size != IN_FIELD_64 && (stored && !same_size || empty) {
            return Err(damaged());
        }
        if place + FILE_HEADER_SIZE + compressed_size > file_size {
            return Err(damaged());
        }
    }
    let entry_disk = u32::from(u16_at(headers, 34));
    let other_disk = entry_disk == 0xffff || entry_disk != disk && entry_disk != 1;
    if other_disk || u16_at(headers, 8) & FLAG_HIDDEN != 0 {
        return Err(damaged());
    }
    Ok(size)
}

/// A part of a file.
struct Part<'a> {
    file: &'a File,
    place: u64,
    left: u64,
}

impl Read for Part<'_> {
    fn read(&mut self, buffer: &mut [u8]) -> io::Result<usize> {
        let length = buffer
            .len()
            .min(usize::try_from(self.left).unwrap_or(usize::MAX));
        let length = self.file.read_at(&mut buffer[..length], self.place)?;
        self.place += length as u64;
        self.left -= length as u64;
        Ok(length)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn names_of_dos() {
        assert_eq!(DOS_LOW.chars().count(), 0x20);
        assert_eq!(DOS_HIGH.chars().count(), 0x81);
        assert_eq!(from_dos(b"Pok\x82mon.txt"), "Pokémon.txt".as_bytes());
        assert_eq!(from_dos(b"\x01\x7f\x80\xff"), "☺⌂Ç\u{a0}".as_bytes());
        assert_eq!(from_dos(b""), b"");
    }

    /// An archive with stored files, all of them with the same header but their name and flags.
    fn archive(files: &[(&[u8], &[u8], u16)]) -> Vec<u8> {
        let mut data = Vec::new();
        let mut directory = Vec::new();
        for (name, content, flags) in files {
            let place = data.len() as u32;
            let size = (content.len() as u32).to_le_bytes();
            let mut header = Vec::new();
            header.extend([20, 0]);
            header.extend(flags.to_le_bytes());
            header.extend([0; 2]);
            header.extend([0x21, 0x43, 0x65, 0x57]);
            header.extend(crc32::update(0, content).to_le_bytes());
            header.extend([size, size].concat());
            header.extend((name.len() as u16).to_le_bytes());
            header.extend([0; 2]);
            data.extend([&FILE_HEADER.to_le_bytes()[..], &header, name, content].concat());
            directory.extend([&ENTRY.to_le_bytes()[..], &[20, 0], &header, &[0; 10]].concat());
            directory.extend([&place.to_le_bytes()[..], name].concat());
        }
        let place = data.len() as u32;
        let count = (files.len() as u16).to_le_bytes();
        data.extend(&directory);
        data.extend([&DIRECTORY_END.to_le_bytes()[..], &[0; 4], &count, &count].concat());
        data.extend((directory.len() as u32).to_le_bytes());
        data.extend(place.to_le_bytes());
        data.extend([0; 2]);
        data
    }

    #[test]
    fn archives() {
        let folder = std::env::temp_dir().join(format!("es-zip-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        let path = folder.join("a.zip");
        let data = archive(&[
            (b"Game.txt", b"content", 0),
            (b"game.txt", b"other", 0),
            (b"\x82t\x82", b"dos", 0),
            ("été".as_bytes(), b"utf-8", FLAG_UTF8),
            (b"folder/", b"", 0),
            (b"secret", b"?", 1),
        ]);
        std::fs::write(&path, &data).unwrap();
        let zip = Archive::open(&path).unwrap();
        assert_eq!(zip.entries().len(), 6);
        assert_eq!(
            (zip.entries()[0].time, zip.entries()[0].date),
            (0x4321, 0x5765)
        );

        let content = |name: &str| {
            let mut content = Vec::new();
            let entry = zip.find(name.as_bytes())?;
            let result = zip.read(entry, |place, piece| {
                assert_eq!(place, content.len() as u64);
                content.extend_from_slice(piece);
                Ok(())
            });
            result.ok().map(|()| content)
        };
        assert_eq!(content("Game.txt").unwrap(), b"content");
        assert_eq!(content("game.txt").unwrap(), b"other");
        assert_eq!(content("GAME.TXT").unwrap(), b"content");
        assert_eq!(content("été").unwrap(), b"utf-8");
        assert_eq!(content("folder/").unwrap(), b"");
        assert_eq!(content("secret"), None);
        assert_eq!(content("none"), None);

        let out = folder.join("out");
        zip.extract(&zip.entries()[0], &out).unwrap();
        assert_eq!(std::fs::read(&out).unwrap(), b"content");
        assert!(zip.extract(&zip.entries()[4], &out).is_err());

        // no part of an archive makes it panic
        for end in 0..data.len() {
            std::fs::write(&path, &data[..end]).unwrap();
            assert!(Archive::open(&path).is_err());
        }
        std::fs::remove_dir_all(&folder).unwrap();
    }
}
