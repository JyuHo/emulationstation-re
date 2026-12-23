//! MD5 (RFC 1321). ES only uses it to recognise files, never to protect anything.

use crate::blocks::{self, BLOCK_SIZE};
use std::io;
use std::path::Path;

/// 2^32 * |sin(i + 1)|
#[rustfmt::skip]
const K: [u32; 64] = [
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
];

/// Rotations of the four rounds, used in turn by the steps of a round.
const SHIFTS: [[u32; 4]; 4] = [
    [7, 12, 17, 22],
    [5, 9, 14, 20],
    [4, 11, 16, 23],
    [6, 10, 15, 21],
];

/// A hash being computed. The layout is part of the C interface (`EsMd5` in es_rust.h).
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Md5 {
    length: u64,
    state: [u32; 4],
    buffer: [u8; BLOCK_SIZE],
}

impl Default for Md5 {
    fn default() -> Self {
        Self::new()
    }
}

impl Md5 {
    pub const fn new() -> Self {
        Self {
            length: 0,
            state: [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476],
            buffer: [0; BLOCK_SIZE],
        }
    }

    pub fn update(&mut self, data: &[u8]) {
        let state = &mut self.state;
        blocks::update(&mut self.buffer, &mut self.length, data, |block| {
            transform(state, block);
        });
    }

    /// The digest of what was added so far. More data can still be added after it.
    pub fn digest(&self) -> [u8; 16] {
        let mut state = self.state;
        let bits = self.length.wrapping_mul(8);
        blocks::finish(&self.buffer, self.length, bits.to_le_bytes(), |block| {
            transform(&mut state, block);
        });

        let mut digest = [0; 16];
        for (bytes, word) in digest.chunks_exact_mut(4).zip(state) {
            bytes.copy_from_slice(&word.to_le_bytes());
        }
        digest
    }

    /// The digest of a file, read piece by piece: it does not have to fit in memory.
    pub fn of_file(path: &Path) -> io::Result<[u8; 16]> {
        let mut md5 = Self::new();
        blocks::read_file(path, |piece| md5.update(piece))?;
        Ok(md5.digest())
    }
}

fn transform(state: &mut [u32; 4], block: &[u8; BLOCK_SIZE]) {
    let mut words = [0u32; 16];
    for (word, bytes) in words.iter_mut().zip(block.chunks_exact(4)) {
        *word = u32::from_le_bytes([bytes[0], bytes[1], bytes[2], bytes[3]]);
    }

    let [mut a, mut b, mut c, mut d] = *state;
    let mut step = |i: usize, mixed: u32, word: usize| {
        let sum = a
            .wrapping_add(mixed)
            .wrapping_add(words[word % 16])
            .wrapping_add(K[i]);
        let next = b.wrapping_add(sum.rotate_left(SHIFTS[i / 16][i % 4]));
        (a, d, c, b) = (d, c, b, next);
        (b, c, d)
    };

    let (mut x, mut y, mut z) = (state[1], state[2], state[3]);
    for i in 0..16 {
        (x, y, z) = step(i, (x & y) | (!x & z), i);
    }
    for i in 16..32 {
        (x, y, z) = step(i, (x & z) | (y & !z), 5 * i + 1);
    }
    for i in 32..48 {
        (x, y, z) = step(i, x ^ y ^ z, 3 * i + 5);
    }
    for i in 48..64 {
        (x, y, z) = step(i, y ^ (x | !z), 7 * i);
    }

    for (value, added) in state.iter_mut().zip([a, b, c, d]) {
        *value = value.wrapping_add(added);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::hex;

    fn md5_hex(data: &[u8]) -> String {
        let mut md5 = Md5::new();
        md5.update(data);
        hex(&md5.digest())
    }

    // the test suite of RFC 1321
    #[test]
    fn known_digests() {
        assert_eq!(md5_hex(b""), "d41d8cd98f00b204e9800998ecf8427e");
        assert_eq!(md5_hex(b"abc"), "900150983cd24fb0d6963f7d28e17f72");
        assert_eq!(
            md5_hex(b"message digest"),
            "f96b697d7cb7938d525a2f31aaf161d0"
        );
        assert_eq!(
            md5_hex(
                b"12345678901234567890123456789012345678901234567890123456789012345678901234567890"
            ),
            "57edf4a22be3c955ac49da2e2107b67a"
        );
    }

    #[test]
    fn pieces_give_the_same_digest() {
        let data: Vec<u8> = (0..300u32).map(|i| (i * 7) as u8).collect();
        for size in 1..=130 {
            let mut md5 = Md5::new();
            data.chunks(size).for_each(|piece| md5.update(piece));
            let mut whole = Md5::new();
            whole.update(&data);
            assert_eq!(md5.digest(), whole.digest(), "pieces of {size}");
        }
    }
}
