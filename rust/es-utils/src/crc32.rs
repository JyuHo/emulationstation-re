//! CRC-32, as in ZIP files. Emulators and scrapers recognise games with it.

use std::fs::File;
use std::io::{self, Read};
use std::path::Path;

const fn tables() -> [[u32; 256]; 8] {
    let mut tables = [[0; 256]; 8];
    let mut i = 0;
    while i < 256 {
        let mut crc = i as u32;
        let mut bit = 0;
        while bit < 8 {
            crc = (crc >> 1) ^ (0xedb8_8320 * (crc & 1));
            bit += 1;
        }
        tables[0][i] = crc;
        i += 1;
    }
    let mut table = 1;
    while table < 8 {
        let mut i = 0;
        while i < 256 {
            let previous = tables[table - 1][i];
            tables[table][i] = (previous >> 8) ^ tables[0][(previous & 0xff) as usize];
            i += 1;
        }
        table += 1;
    }
    tables
}

/// The effect of a byte that is followed by 0 to 7 others.
static TABLES: [[u32; 256]; 8] = tables();

/// The CRC and the size of a file
pub fn of_file(path: &Path) -> io::Result<(u32, u64)> {
    let mut file = File::open(path)?;
    let mut block = vec![0; 256 * 1024];
    let (mut crc, mut size) = (0, 0);
    loop {
        let count = file.read(&mut block)?;
        if count == 0 {
            return Ok((crc, size));
        }
        crc = update(crc, &block[..count]);
        size += count as u64;
    }
}

/// The CRC of the data that gave `crc`, followed by `data`. It starts at 0.
pub fn update(crc: u32, data: &[u8]) -> u32 {
    let mut crc = !crc;
    let mut blocks = data.chunks_exact(8);
    for block in &mut blocks {
        let mut bytes = [0; 8];
        bytes.copy_from_slice(block);
        let value = u64::from_le_bytes(bytes) ^ u64::from(crc);
        crc = value
            .to_le_bytes()
            .iter()
            .zip(TABLES.iter().rev())
            .fold(0, |crc, (byte, table)| crc ^ table[usize::from(*byte)]);
    }
    for byte in blocks.remainder() {
        crc = (crc >> 8) ^ TABLES[0][usize::from(crc as u8 ^ byte)];
    }
    !crc
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn known_values() {
        assert_eq!(update(0, b""), 0);
        assert_eq!(update(0, b"123456789"), 0xcbf4_3926);
        let text = b"The quick brown fox jumps over the lazy dog";
        assert_eq!(update(0, text), 0x414f_a339);
        for cut in 0..text.len() {
            assert_eq!(update(update(0, &text[..cut]), &text[cut..]), 0x414f_a339);
        }
    }
}
