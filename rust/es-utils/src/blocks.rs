//! What MD5 and SHA-256 share: both work on blocks of 64 bytes, and end with a 1 bit, zeros and the
//! length of the data.

use std::fs::File;
use std::io::{self, ErrorKind, Read};
use std::path::Path;

pub const BLOCK_SIZE: usize = 64;

/// Adds `data` after the `length` bytes already seen, whose incomplete last block is in `buffer`.
/// Calls `transform` with every complete block.
pub fn update(
    buffer: &mut [u8; BLOCK_SIZE],
    length: &mut u64,
    mut data: &[u8],
    mut transform: impl FnMut(&[u8; BLOCK_SIZE]),
) {
    let used = (*length % BLOCK_SIZE as u64) as usize;
    *length = length.wrapping_add(data.len() as u64);

    if used > 0 {
        let taken = data.len().min(BLOCK_SIZE - used);
        buffer[used..used + taken].copy_from_slice(&data[..taken]);
        data = &data[taken..];

        if used + taken < BLOCK_SIZE {
            return;
        }
        transform(buffer);
    }

    let mut blocks = data.chunks_exact(BLOCK_SIZE);
    for block in &mut blocks {
        transform(block.try_into().expect("chunks_exact gives whole blocks"));
    }

    let rest = blocks.remainder();
    buffer[..rest.len()].copy_from_slice(rest);
}

/// The end of the data: the padding and `length_field`, the number of bits in the order of the hash.
pub fn finish(
    buffer: &[u8; BLOCK_SIZE],
    length: u64,
    length_field: [u8; 8],
    mut transform: impl FnMut(&[u8; BLOCK_SIZE]),
) {
    let used = (length % BLOCK_SIZE as u64) as usize;
    let mut block = [0; BLOCK_SIZE];
    block[..used].copy_from_slice(&buffer[..used]);
    block[used] = 0x80;

    if used + 1 > BLOCK_SIZE - length_field.len() {
        transform(&block);
        block = [0; BLOCK_SIZE];
    }

    block[BLOCK_SIZE - length_field.len()..].copy_from_slice(&length_field);
    transform(&block);
}

/// Reads a file piece by piece: it does not have to fit in memory.
pub fn read_file(path: &Path, mut update: impl FnMut(&[u8])) -> io::Result<()> {
    let mut file = File::open(path)?;
    let mut buffer = vec![0; 1 << 16];
    loop {
        match file.read(&mut buffer) {
            Ok(0) => return Ok(()),
            Ok(count) => update(&buffer[..count]),
            Err(error) if error.kind() == ErrorKind::Interrupted => {}
            Err(error) => return Err(error),
        }
    }
}
