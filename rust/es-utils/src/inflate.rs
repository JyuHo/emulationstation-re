//! Reads deflate data (RFC 1951), the compression of ZIP and gzip.

use std::io::{self, Read};

/// How far back a repeated part can be.
const WINDOW: usize = 32 * 1024;
/// The longest repeated part.
const LONGEST: usize = 258;
/// Codes up to this length are found in one step.
const FAST_BITS: usize = 10;
const LONGEST_CODE: usize = 15;

const LENGTHS: [(u16, u8); 29] = [
    (3, 0),
    (4, 0),
    (5, 0),
    (6, 0),
    (7, 0),
    (8, 0),
    (9, 0),
    (10, 0),
    (11, 1),
    (13, 1),
    (15, 1),
    (17, 1),
    (19, 2),
    (23, 2),
    (27, 2),
    (31, 2),
    (35, 3),
    (43, 3),
    (51, 3),
    (59, 3),
    (67, 4),
    (83, 4),
    (99, 4),
    (115, 4),
    (131, 5),
    (163, 5),
    (195, 5),
    (227, 5),
    (258, 0),
];

/// The order the lengths of the codes of lengths are written in.
const ORDER: [usize; 19] = [
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
];

pub(crate) fn damaged() -> io::Error {
    io::ErrorKind::InvalidData.into()
}

struct Bits<R> {
    input: R,
    buffer: Vec<u8>,
    position: usize,
    end: usize,
    bits: u64,
    count: usize,
    /// The bits after the end of the data. They are zeros, and must not be used.
    missing: usize,
}

impl<R: Read> Bits<R> {
    fn new(input: R) -> Self {
        Self {
            input,
            buffer: vec![0; 64 * 1024],
            position: 0,
            end: 0,
            bits: 0,
            count: 0,
            missing: 0,
        }
    }

    /// Makes at least 56 bits available: enough for a length, a distance, and their additional bits.
    #[inline]
    fn fill(&mut self) -> io::Result<()> {
        if let Some(next) = self.buffer[self.position..self.end].first_chunk::<8>() {
            self.bits |= u64::from_le_bytes(*next) << self.count;
            let bytes = (63 - self.count) / 8;
            self.position += bytes;
            self.count += bytes * 8;
            return Ok(());
        }
        self.fill_slowly()
    }

    #[cold]
    fn fill_slowly(&mut self) -> io::Result<()> {
        while self.count < 56 {
            if self.position == self.end && self.missing == 0 {
                self.position = 0;
                self.end = loop {
                    match self.input.read(&mut self.buffer) {
                        Err(error) if error.kind() == io::ErrorKind::Interrupted => {}
                        result => break result?,
                    }
                };
            }
            if self.position < self.end {
                self.bits |= u64::from(self.buffer[self.position]) << self.count;
                self.position += 1;
            } else {
                self.missing += 8;
            }
            self.count += 8;
        }
        Ok(())
    }

    #[inline]
    fn skip(&mut self, count: usize) {
        self.bits >>= count;
        self.count -= count;
    }

    /// Takes up to 32 bits that are available.
    #[inline]
    fn take(&mut self, count: usize) -> usize {
        let value = self.bits & ((1 << count) - 1);
        self.skip(count);
        value as usize
    }

    fn read(&mut self, count: usize) -> io::Result<usize> {
        self.fill()?;
        Ok(self.take(count))
    }

    fn check_end(&self) -> io::Result<()> {
        if self.missing > self.count {
            return Err(io::ErrorKind::UnexpectedEof.into());
        }
        Ok(())
    }
}

/// The codes of an alphabet.
struct Codes {
    /// For the next bits: the symbol * 16 + the length of its code, or 0 when the code is longer
    fast: [u16; 1 << FAST_BITS],
    /// How many codes there are of each length
    counts: [u16; LONGEST_CODE + 1],
    /// The symbols in the order of their codes
    symbols: Vec<u16>,
}

impl Codes {
    fn new(lengths: &[u8]) -> io::Result<Self> {
        let mut counts = [0_u16; LONGEST_CODE + 1];
        for length in lengths.iter().filter(|length| **length != 0) {
            counts[usize::from(*length)] += 1;
        }

        let mut free = 1_i32;
        let mut next = [0_u16; LONGEST_CODE + 2]; // the code after the ones of the length
        let mut place = [0_usize; LONGEST_CODE + 2];
        for length in 1..=LONGEST_CODE {
            free = free * 2 - i32::from(counts[length]);
            if free < 0 {
                return Err(damaged());
            }
            next[length + 1] = (next[length] + counts[length]) << 1;
            place[length + 1] = place[length] + usize::from(counts[length]);
        }
        let used = place[LONGEST_CODE + 1];
        if free != 0 && used > 1 {
            return Err(damaged());
        }

        let mut fast = [0; 1 << FAST_BITS];
        let mut symbols = vec![0; used];
        for (symbol, length) in lengths
            .iter()
            .enumerate()
            .filter(|(_, length)| **length != 0)
        {
            let length = usize::from(*length);
            symbols[place[length]] = symbol as u16;
            place[length] += 1;
            let code = next[length].reverse_bits() >> (16 - length);
            next[length] += 1;
            if length <= FAST_BITS {
                for entry in fast[usize::from(code)..].iter_mut().step_by(1 << length) {
                    *entry = (symbol * 16 + length) as u16;
                }
            }
        }
        Ok(Self {
            fast,
            counts,
            symbols,
        })
    }

    #[inline]
    fn read<R: Read>(&self, bits: &mut Bits<R>) -> io::Result<usize> {
        let entry = usize::from(self.fast[bits.bits as usize & ((1 << FAST_BITS) - 1)]);
        if entry != 0 {
            bits.skip(entry % 16);
            return Ok(entry / 16);
        }
        self.read_slowly(bits)
    }

    fn read_slowly<R: Read>(&self, bits: &mut Bits<R>) -> io::Result<usize> {
        let (mut code, mut first, mut place) = (0, 0, 0);
        for length in 1..=LONGEST_CODE {
            code = code * 2 + ((bits.bits >> (length - 1)) & 1) as usize;
            let count = usize::from(self.counts[length]);
            if code < first + count {
                bits.skip(length);
                return Ok(usize::from(self.symbols[place + code - first]));
            }
            place += count;
            first = (first + count) * 2;
        }
        Err(damaged())
    }
}

struct Output<W> {
    write: W,
    /// The last 32 KB that were written, then what was not written yet
    buffer: Vec<u8>,
    written: usize,
    position: usize,
}

impl<W: FnMut(&[u8]) -> io::Result<()>> Output<W> {
    fn flush(&mut self) -> io::Result<()> {
        if self.written < self.position {
            (self.write)(&self.buffer[self.written..self.position])?;
        }
        self.written = self.position;
        Ok(())
    }

    /// Makes room for at least the longest repeated part.
    #[inline]
    fn make_room(&mut self) -> io::Result<()> {
        if self.buffer.len() - self.position < LONGEST {
            self.flush()?;
            self.buffer
                .copy_within(self.position - WINDOW..self.position, 0);
            self.position = WINDOW;
            self.written = WINDOW;
        }
        Ok(())
    }

    #[inline]
    fn repeat(&mut self, distance: usize, length: usize) -> io::Result<()> {
        let start = self.position.checked_sub(distance).ok_or_else(damaged)?;
        if distance >= length {
            self.buffer
                .copy_within(start..start + length, self.position);
        } else {
            // the part repeats itself
            for i in start..start + length {
                self.buffer[i + distance] = self.buffer[i];
            }
        }
        self.position += length;
        Ok(())
    }
}

/// Gives the content piece by piece to `write`. What follows the end of the compressed data is ignored.
pub fn inflate(input: impl Read, write: impl FnMut(&[u8]) -> io::Result<()>) -> io::Result<()> {
    let mut bits = Bits::new(input);
    let mut output = Output {
        write,
        buffer: vec![0; 4 * WINDOW],
        written: 0,
        position: 0,
    };
    loop {
        let last = bits.read(1)? == 1;
        match bits.take(2) {
            0 => copy_block(&mut bits, &mut output)?,
            1 => {
                let mut lengths = [8; 288];
                lengths[144..256].fill(9);
                lengths[256..280].fill(7);
                compressed_block(&mut bits, &mut output, &lengths, &[5; 32])?;
            }
            2 => {
                let (lengths, literals) = read_lengths(&mut bits)?;
                compressed_block(
                    &mut bits,
                    &mut output,
                    &lengths[..literals],
                    &lengths[literals..],
                )?;
            }
            _ => return Err(damaged()),
        }
        bits.check_end()?;
        if last {
            return output.flush();
        }
    }
}

fn copy_block<R: Read, W: FnMut(&[u8]) -> io::Result<()>>(
    bits: &mut Bits<R>,
    output: &mut Output<W>,
) -> io::Result<()> {
    bits.skip(bits.count % 8);
    let length = bits.read(16)?;
    if bits.read(16)? != length ^ 0xffff {
        return Err(damaged());
    }
    for _ in 0..length {
        output.make_room()?;
        output.buffer[output.position] = bits.read(8)? as u8;
        output.position += 1;
        bits.check_end()?;
    }
    Ok(())
}

/// The lengths of the codes of a block, and how many of them are for the literals.
fn read_lengths<R: Read>(bits: &mut Bits<R>) -> io::Result<(Vec<u8>, usize)> {
    let literals = bits.read(5)? + 257;
    let distances = bits.read(5)? + 1;
    let count = bits.read(4)? + 4;
    if literals > 286 {
        return Err(damaged());
    }
    let mut lengths = [0; 19];
    for place in &ORDER[..count] {
        lengths[*place] = bits.read(3)? as u8;
    }
    let codes = Codes::new(&lengths)?;

    let total = literals + distances;
    let mut lengths = Vec::with_capacity(total);
    while lengths.len() < total {
        bits.fill()?;
        let (value, count) = match codes.read(bits)? {
            16 => (*lengths.last().ok_or_else(damaged)?, 3 + bits.take(2)),
            17 => (0, 3 + bits.take(3)),
            18 => (0, 11 + bits.take(7)),
            length => (length as u8, 1),
        };
        lengths.resize(lengths.len() + count, value);
        bits.check_end()?;
    }
    if lengths.len() != total {
        return Err(damaged());
    }
    Ok((lengths, literals))
}

fn compressed_block<R: Read, W: FnMut(&[u8]) -> io::Result<()>>(
    bits: &mut Bits<R>,
    output: &mut Output<W>,
    literals: &[u8],
    distances: &[u8],
) -> io::Result<()> {
    let literals = Codes::new(literals)?;
    let distances = Codes::new(distances)?;
    loop {
        output.make_room()?;
        bits.fill()?;
        let symbol = literals.read(bits)?;
        if symbol < 256 {
            output.buffer[output.position] = symbol as u8;
            output.position += 1;
            if bits.missing > 0 {
                bits.check_end()?;
            }
            continue;
        }
        if symbol == 256 {
            return Ok(());
        }
        let (base, more) = *LENGTHS.get(symbol - 257).ok_or_else(damaged)?;
        let length = usize::from(base) + bits.take(usize::from(more));

        let distance = match distances.read(bits)? {
            symbol @ 0..=3 => symbol + 1,
            symbol @ 4..=29 => {
                let more = symbol / 2 - 1;
                ((2 + symbol % 2) << more) + 1 + bits.take(more)
            }
            _ => return Err(damaged()),
        };
        output.repeat(distance, length)?;
        if bits.missing > 0 {
            bits.check_end()?;
        }
    }
}

/// The content of gzip data (RFC 1952), or nothing if it is damaged. The checksum at the end is not compared.
pub fn gunzip(data: &[u8]) -> Option<Vec<u8>> {
    if data.len() < 18 || !data.starts_with(&[0x1f, 0x8b, 8]) {
        return None;
    }
    let flags = data[3];
    let mut start = 10;
    if flags & 4 != 0 {
        start += 2 + usize::from(u16::from_le_bytes([data[10], data[11]]));
    }
    // the name of the file, then a comment
    for flag in [8, 16] {
        if flags & flag != 0 {
            start += data.get(start..)?.iter().position(|byte| *byte == 0)? + 1;
        }
    }
    if flags & 2 != 0 {
        start += 2;
    }
    let mut content = Vec::new();
    let write = |part: &[u8]| {
        content.extend_from_slice(part);
        Ok(())
    };
    inflate(data.get(start..data.len() - 8)?, write).ok()?;
    Some(content)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn content(data: &[u8]) -> Option<Vec<u8>> {
        let mut content = Vec::new();
        let write = |part: &[u8]| {
            content.extend_from_slice(part);
            Ok(())
        };
        inflate(data, write).ok().map(|()| content)
    }

    #[test]
    fn blocks() {
        // written by zlib
        assert_eq!(content(&[3, 0]).unwrap(), b"");
        let copied = [1, 5, 0, 0xfa, 0xff, b'h', b'e', b'l', b'l', b'o'];
        assert_eq!(content(&copied).unwrap(), b"hello");
        let fixed = [0x4b, 0x4c, 0x4a, 0x4e, 0x49, 0x4d, 0x4b, 0x4c, 4, 0x53, 0];
        assert_eq!(content(&fixed).unwrap(), b"abcdefaabcdef");
        let ignored = [&copied[..], b"what follows"].concat();
        assert_eq!(content(&ignored).unwrap(), b"hello");
    }

    #[test]
    fn damaged_data() {
        assert_eq!(content(&[]), None);
        assert_eq!(content(&[7]), None);
        assert_eq!(content(&[1, 5, 0, 0xfa, 0xfe, b'h']), None);
        assert_eq!(
            content(&[1, 5, 0, 0xfa, 0xff, b'h', b'e', b'l', b'l']),
            None
        );
        assert_eq!(content(&[0x4b, 0x4c, 0x4a]), None);
        // a repeated part that starts before the content
        assert_eq!(content(&[0x03, 0x02, 0x00]), None);
    }

    #[test]
    fn codes() {
        assert!(Codes::new(&[1, 1, 1]).is_err());
        assert!(Codes::new(&[1, 2]).is_err());
        assert!(Codes::new(&[0, 1]).is_ok());
        assert!(Codes::new(&[0, 0]).is_ok());
    }

    #[test]
    fn gzip() {
        let header = [0x1f, 0x8b, 8, 4 | 8 | 16 | 2, 0, 0, 0, 0, 0, 3];
        let fields = [2, 0, 1, 2, b'n', 0, b'c', 0, 9, 9];
        let data = [
            &header[..],
            &fields,
            &[1, 2, 0, 0xfd, 0xff, b'o', b'k'],
            &[0; 8],
        ]
        .concat();
        assert_eq!(gunzip(&data).unwrap(), b"ok");
        for end in 0..data.len() {
            assert_eq!(gunzip(&data[..end]), None);
        }
    }
}
