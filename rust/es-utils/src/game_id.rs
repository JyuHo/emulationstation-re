//! The identifiers of games that the emulators put in the names of their saved states. They are read in the header of
//! the disc or of the cartridge. An empty text means that the game has none.

use crate::iso;
use std::fs::File;
use std::io;
use std::os::unix::fs::FileExt;
use std::path::Path;

/// As `isspace` of C: a vertical tab too
pub(crate) fn is_space(byte: u8) -> bool {
    byte.is_ascii_whitespace() || byte == 0x0B
}

pub(crate) fn read_at<const N: usize>(file: &File, start: u64) -> io::Result<[u8; N]> {
    let mut data = [0; N];
    file.read_exact_at(&mut data, start)?;
    Ok(data)
}

/// The identifier of a `GameCube` or Wii game for Dolphin: `GALE01`
pub fn dolphin(path: &Path) -> Vec<u8> {
    let start = match &iso::extension(path)[..] {
        // after the header of the file, that has the first bytes of the disc
        b".rvz" | b".wia" => 0x58,
        b".iso" | b".gcm" => 0,
        _ => return Vec::new(), // compressed
    };
    let id = File::open(path).and_then(|file| read_at::<6>(&file, start));
    let id = id
        .ok()
        .filter(|id| id.iter().all(u8::is_ascii_alphanumeric));
    id.map_or_else(Vec::new, |id| id.to_vec())
}

/// The program that the console starts, after `<key> = cdrom0:\` in any case
fn boot_program<'a>(text: &'a [u8], key: &str) -> Option<&'a [u8]> {
    fn skip<'a>(text: &'a [u8], start: &str) -> Option<&'a [u8]> {
        let (found, rest) = text.split_at_checked(start.len())?;
        found.eq_ignore_ascii_case(start.as_bytes()).then_some(rest)
    }
    fn trim(text: &[u8]) -> &[u8] {
        let start = text.iter().position(|&byte| !is_space(byte));
        &text[start.unwrap_or(text.len())..]
    }

    (0..text.len()).find_map(|start| {
        let after = trim(skip(&text[start..], key)?);
        let after = skip(trim(skip(after, "=")?), "cdrom")?;
        let name = skip(after, "0:").or_else(|| skip(after, ":"))?;
        let end = name
            .iter()
            .position(|byte| b";\r\n".contains(byte))
            .unwrap_or(name.len());
        let name = &name[..end];
        // a slash alone is the name
        let is_folder = name.len() > 1 && b"\\/".contains(&name[0]);
        let name = &name[usize::from(is_folder)..];
        (!name.is_empty()).then_some(name)
    })
}

/// `SLUS_214.23` in the file, `SLUS-21423` for the emulators
fn serial(system_cnf: &[u8], key: &str) -> Vec<u8> {
    let program = boot_program(system_cnf, key).unwrap_or_default().iter();
    program
        .filter(|&&byte| !is_space(byte) && byte != b'.')
        .map(|&byte| match byte {
            b'_' => b'-',
            byte => byte.to_ascii_uppercase(),
        })
        .collect()
}

fn system_cnf(path: &Path) -> Vec<u8> {
    let content = iso::read_file(path, &["SYSTEM.CNF"]);
    content.ok().flatten().unwrap_or_default()
}

/// The serial of a `PlayStation` game for `DuckStation`: `SLUS-00594`
pub fn playstation(path: &Path) -> Vec<u8> {
    serial(&system_cnf(path), "BOOT")
}

/// The serial of a `PlayStation` 2 game for PCSX2
pub fn playstation2(path: &Path) -> Vec<u8> {
    serial(&system_cnf(path), "BOOT2")
}

fn number(data: &[u8], start: usize) -> Option<usize> {
    let bytes = data.get(start..)?.first_chunk()?;
    usize::try_from(u32::from_le_bytes(*bytes)).ok()
}

/// The identifier and the version of a PSP game: `ULUS10041_1.00`
fn psp_id(sfo: &[u8]) -> Option<Vec<u8>> {
    let keys = number(sfo, 8)?;
    let values = number(sfo, 12)?;
    let count = number(sfo, 16)?;
    if !sfo.starts_with(b"\0PSF") || !(1..=4096).contains(&count) {
        return None;
    }
    let (keys, values) = (sfo.get(keys..)?, sfo.get(values..)?);
    let (mut id, mut version) = (Vec::new(), Vec::new());
    for entry in sfo[20..].chunks_exact(16).take(count) {
        let key = usize::from(u16::from_le_bytes([entry[0], entry[1]]));
        let key = keys.get(key..).unwrap_or_default();
        let Some(end) = key.iter().position(|&byte| byte == 0) else {
            continue;
        };
        let field = match &key[..end] {
            b"DISC_ID" => &mut id,
            b"DISC_VERSION" => &mut version,
            _ => continue,
        };
        let (length, start) = (number(entry, 4)?, number(entry, 12)?);
        let value = values.get(start..).and_then(|value| value.get(..length));
        if let Some(value) = value {
            *field = value.iter().copied().filter(|&byte| byte != 0).collect();
        }
    }
    if version.is_empty() {
        version = b"1.00".to_vec();
    }
    (!id.is_empty()).then(|| [id, version].join(&b'_'))
}

/// The start of the names of PPSSPP
pub fn psp(path: &Path) -> Vec<u8> {
    let sfo = iso::read_file(path, &["PSP_GAME", "PARAM.SFO"]);
    let sfo = sfo.ok().flatten().unwrap_or_default();
    psp_id(&sfo).unwrap_or_default()
}

/// The identifier of the program in a partition
fn partition_id(file: &File, start: u64) -> io::Result<Option<Vec<u8>>> {
    let header: [u8; 0x20] = read_at(file, start + 0x100)?;
    let id: Vec<u8> = header[0x18..].iter().rev().copied().collect();
    let id = crate::hex(&id).to_ascii_uppercase();
    Ok(header.starts_with(b"NCCH").then(|| id.into_bytes()))
}

fn read_nintendo_3ds(path: &Path) -> io::Result<Option<Vec<u8>>> {
    let file = File::open(path)?;
    let header: [u8; 0x200] = read_at(&file, 0)?;
    // `.cxi` and `.app` are a partition alone. The others have the place of the first one, in blocks of 512 bytes.
    if header[0x100..].starts_with(b"NCSD") {
        let start =
            u32::from_le_bytes([header[0x120], header[0x121], header[0x122], header[0x123]]);
        partition_id(&file, u64::from(start) * 512)
    } else {
        partition_id(&file, 0)
    }
}

/// The identifier of a Nintendo 3DS game for Azahar: `0004000000030600`
pub fn nintendo_3ds(path: &Path) -> Vec<u8> {
    read_nintendo_3ds(path).ok().flatten().unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn serials_of_playstation_games() {
        let ps1 = |text: &str| String::from_utf8(serial(text.as_bytes(), "BOOT")).unwrap();
        let ps2 = |text: &str| String::from_utf8(serial(text.as_bytes(), "BOOT2")).unwrap();
        assert_eq!(ps2("BOOT2 = cdrom0:\\SLUS_214.23;1\r\n"), "SLUS-21423");
        assert_eq!(ps2("BOOT2=cdrom0:\\SLES_500.78;1\n"), "SLES-50078");
        assert_eq!(ps2("VER=1.00\n"), "");
        assert_eq!(ps1("BOOT = cdrom:\\SLUS_005.94;1\r\n"), "SLUS-00594");
        assert_eq!(ps1("BOOT=cdrom0:\\SLES_012.34;1\n"), "SLES-01234");
        assert_eq!(ps1("BOOT2 = cdrom0:\\SLUS_214.23;1\n"), "");
        assert_eq!(ps1("boot =\ncdrom:\\;\nBOOT = CDROM:sces 1"), "\\");
    }

    fn sfo(id: &str, version: &str) -> Vec<u8> {
        let mut sfo = b"\0PSF\x01\x01\0\0".to_vec();
        for number in [52, 73, 2] {
            sfo.extend(u32::to_le_bytes(number));
        }
        for (key, length, start) in [(0u16, 16u32, 0u32), (8, 8, 16)] {
            sfo.extend(key.to_le_bytes());
            sfo.extend(0x0204u16.to_le_bytes());
            for number in [length, length, start] {
                sfo.extend(number.to_le_bytes());
            }
        }
        sfo.extend(b"DISC_ID\0DISC_VERSION\0");
        sfo.extend(format!("{id:\0<16}{version:\0<8}").bytes());
        sfo
    }

    #[test]
    fn identifier_of_a_psp_game() {
        assert_eq!(
            psp_id(&sfo("ULUS10041", "1.00")).unwrap(),
            b"ULUS10041_1.00"
        );
        assert_eq!(
            psp_id(&sfo("NPUH10001", "2.00")).unwrap(),
            b"NPUH10001_2.00"
        );
        assert_eq!(psp_id(&sfo("NPUH10001", "")).unwrap(), b"NPUH10001_1.00");
        assert_eq!(psp_id(&sfo("", "1.00")), None);
        assert_eq!(psp_id(b"not a SFO"), None);
    }
}
