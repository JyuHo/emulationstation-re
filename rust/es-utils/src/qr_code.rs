//! QR Code generation, from Nayuki's qrcodegen library (MIT License).
//!
//! Copyright (c) Project Nayuki. https://www.nayuki.io/page/qr-code-generator-library
//!
//! Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
//! documentation files (the "Software"), to deal in the Software without restriction, including without limitation
//! the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software,
//! and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
//!
//! The above copyright notice and this permission notice shall be included in all copies or substantial portions
//! of the Software.
//!
//! THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED
//! TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
//! THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
//! CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
//! IN THE SOFTWARE.

pub const MIN_VERSION: usize = 1;
pub const MAX_VERSION: usize = 40;

/// The error correction level in a QR Code symbol.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Ecc {
    /// Can tolerate about 7% erroneous codewords.
    Low = 0,
    /// Can tolerate about 15% erroneous codewords.
    Medium = 1,
    /// Can tolerate about 25% erroneous codewords.
    Quartile = 2,
    /// Can tolerate about 30% erroneous codewords.
    High = 3,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Error {
    /// The text does not fit in any QR Code version.
    DataTooLong,
    /// A character is not allowed in the chosen segment mode.
    InvalidCharacter,
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Mode {
    Numeric,
    Alphanumeric,
    Byte,
}

impl Mode {
    fn mode_bits(self) -> u32 {
        match self {
            Mode::Numeric => 1,
            Mode::Alphanumeric => 2,
            Mode::Byte => 4,
        }
    }

    fn char_count_bits(self, version: usize) -> usize {
        match self {
            Mode::Numeric => [10, 12, 14][(version + 7) / 17],
            Mode::Alphanumeric => [9, 11, 13][(version + 7) / 17],
            Mode::Byte => [8, 16, 16][(version + 7) / 17],
        }
    }
}

struct Segment {
    mode: Mode,
    num_chars: usize,
    data: Vec<bool>,
}

/// A QR Code symbol, made of dark and light modules.
#[derive(Clone, Debug)]
pub struct QrCode {
    version: usize,
    size: usize,
    error_correction: Ecc,
    mask: usize,
    modules: Vec<bool>,
}

impl QrCode {
    /// Its version, from 1 to 40.
    pub fn version(&self) -> usize {
        self.version
    }

    /// Its width and height in modules.
    pub fn size(&self) -> usize {
        self.size
    }

    /// The error correction level it uses, after boosting it when possible.
    pub fn error_correction(&self) -> Ecc {
        self.error_correction
    }

    /// The mask pattern it uses, from 0 to 7.
    pub fn mask(&self) -> usize {
        self.mask
    }

    /// The color of the module at this place. Light is false and out of the code is light too.
    pub fn module(&self, x: i32, y: i32) -> bool {
        if x < 0 || y < 0 || x >= self.size as i32 || y >= self.size as i32 {
            return false;
        }
        self.modules[y as usize * self.size + x as usize]
    }

    /// All the modules, row by row.
    pub fn modules(&self) -> &[bool] {
        &self.modules
    }
}

fn append_bits(bits: &mut Vec<bool>, value: u32, length: usize) {
    debug_assert!(length <= 31);
    if length == 0 {
        debug_assert_eq!(value, 0);
        return;
    }
    debug_assert!(value >> length == 0);
    for i in (0..length).rev() {
        bits.push((value >> i) & 1 != 0);
    }
}

fn is_numeric(text: &[u8]) -> bool {
    text.iter().all(u8::is_ascii_digit)
}

const ALPHANUMERIC: &[u8] = b"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

fn is_alphanumeric(text: &[u8]) -> bool {
    text.iter().all(|byte| ALPHANUMERIC.contains(byte))
}

fn make_bytes(text: &[u8]) -> Segment {
    let mut data = Vec::with_capacity(text.len() * 8);
    for &byte in text {
        append_bits(&mut data, u32::from(byte), 8);
    }
    Segment {
        mode: Mode::Byte,
        num_chars: text.len(),
        data,
    }
}

fn make_numeric(text: &[u8]) -> Result<Segment, Error> {
    let mut data = Vec::new();
    let mut accum_data = 0u32;
    let mut accum_count = 0usize;
    for &byte in text {
        if !byte.is_ascii_digit() {
            return Err(Error::InvalidCharacter);
        }
        accum_data = accum_data * 10 + u32::from(byte - b'0');
        accum_count += 1;
        if accum_count == 3 {
            append_bits(&mut data, accum_data, 10);
            accum_data = 0;
            accum_count = 0;
        }
    }
    if accum_count > 0 {
        append_bits(&mut data, accum_data, accum_count * 3 + 1);
    }
    Ok(Segment {
        mode: Mode::Numeric,
        num_chars: text.len(),
        data,
    })
}

fn make_alphanumeric(text: &[u8]) -> Result<Segment, Error> {
    let mut data = Vec::new();
    let mut accum_data = 0u32;
    let mut accum_count = 0usize;
    for &byte in text {
        let index = ALPHANUMERIC
            .iter()
            .position(|&allowed| allowed == byte)
            .ok_or(Error::InvalidCharacter)?;
        accum_data = accum_data * 45 + index as u32;
        accum_count += 1;
        if accum_count == 2 {
            append_bits(&mut data, accum_data, 11);
            accum_data = 0;
            accum_count = 0;
        }
    }
    if accum_count > 0 {
        append_bits(&mut data, accum_data, 6);
    }
    Ok(Segment {
        mode: Mode::Alphanumeric,
        num_chars: text.len(),
        data,
    })
}

fn make_segments(text: &[u8]) -> Result<Vec<Segment>, Error> {
    if text.is_empty() {
        Ok(Vec::new())
    } else if is_numeric(text) {
        Ok(vec![make_numeric(text)?])
    } else if is_alphanumeric(text) {
        Ok(vec![make_alphanumeric(text)?])
    } else {
        Ok(vec![make_bytes(text)])
    }
}

fn total_bits(segments: &[Segment], version: usize) -> Option<usize> {
    let mut result = 0usize;
    for segment in segments {
        let count_bits = segment.mode.char_count_bits(version);
        if segment.num_chars >= 1usize << count_bits {
            return None;
        }
        result += 4 + count_bits;
        result += segment.data.len();
    }
    Some(result)
}

/// Encodes text as a QR Code with the requested error correction level. The level can be raised when the text
/// still fits in the same version.
pub fn encode_text(text: &[u8], ecl: Ecc) -> Result<QrCode, Error> {
    let segments = make_segments(text)?;
    let mut version = MIN_VERSION;
    let data_used_bits;
    loop {
        let capacity = num_data_codewords(version, ecl) as usize * 8;
        if let Some(bits) = total_bits(&segments, version) {
            if bits <= capacity {
                data_used_bits = bits;
                break;
            }
        }
        if version >= MAX_VERSION {
            return Err(Error::DataTooLong);
        }
        version += 1;
    }

    let mut error_correction = ecl;
    for new_ecl in [Ecc::Medium, Ecc::Quartile, Ecc::High] {
        if data_used_bits <= num_data_codewords(version, new_ecl) as usize * 8 {
            error_correction = new_ecl;
        }
    }

    let mut bits = Vec::new();
    for segment in &segments {
        append_bits(&mut bits, segment.mode.mode_bits(), 4);
        append_bits(
            &mut bits,
            segment.num_chars as u32,
            segment.mode.char_count_bits(version),
        );
        bits.extend_from_slice(&segment.data);
    }
    let data_capacity_bits = num_data_codewords(version, error_correction) as usize * 8;
    let terminator = 4.min(data_capacity_bits - bits.len());
    append_bits(&mut bits, 0, terminator);
    let to_byte = (8 - bits.len() % 8) % 8;
    append_bits(&mut bits, 0, to_byte);
    let mut pad_byte = 0xECu8;
    while bits.len() < data_capacity_bits {
        append_bits(&mut bits, u32::from(pad_byte), 8);
        pad_byte ^= 0xEC ^ 0x11;
    }

    let mut data_codewords = vec![0u8; bits.len() / 8];
    for (index, &bit) in bits.iter().enumerate() {
        if bit {
            data_codewords[index >> 3] |= 1 << (7 - (index & 7));
        }
    }
    Ok(QrCode::new(version, error_correction, &data_codewords))
}

impl QrCode {
    fn new(version: usize, error_correction: Ecc, data_codewords: &[u8]) -> Self {
        assert!((MIN_VERSION..=MAX_VERSION).contains(&version));
        assert_eq!(
            data_codewords.len(),
            num_data_codewords(version, error_correction) as usize
        );
        let size = version * 4 + 17;
        let mut builder = Builder {
            size,
            version,
            error_correction,
            modules: vec![false; size * size],
            is_function: vec![false; size * size],
        };
        builder.draw_function_patterns();
        let all_codewords = builder.add_ecc_and_interleave(data_codewords);
        builder.draw_codewords(&all_codewords);

        let mut mask = 0usize;
        let mut min_penalty = i64::MAX;
        for candidate in 0..8 {
            builder.apply_mask(candidate);
            builder.draw_format_bits(candidate);
            let penalty = builder.penalty_score();
            if penalty < min_penalty {
                mask = candidate;
                min_penalty = penalty;
            }
            builder.apply_mask(candidate);
        }
        builder.apply_mask(mask);
        builder.draw_format_bits(mask);

        QrCode {
            version,
            size,
            error_correction,
            mask,
            modules: builder.modules,
        }
    }
}

struct Builder {
    size: usize,
    version: usize,
    error_correction: Ecc,
    modules: Vec<bool>,
    is_function: Vec<bool>,
}

impl Builder {
    fn module(&self, x: usize, y: usize) -> bool {
        self.modules[y * self.size + x]
    }

    fn set_function_module(&mut self, x: usize, y: usize, is_dark: bool) {
        let index = y * self.size + x;
        self.modules[index] = is_dark;
        self.is_function[index] = true;
    }

    fn draw_function_patterns(&mut self) {
        for i in 0..self.size {
            self.set_function_module(6, i, i % 2 == 0);
            self.set_function_module(i, 6, i % 2 == 0);
        }
        self.draw_finder_pattern(3, 3);
        self.draw_finder_pattern(self.size - 4, 3);
        self.draw_finder_pattern(3, self.size - 4);

        let positions = self.alignment_pattern_positions();
        let count = positions.len();
        for i in 0..count {
            for j in 0..count {
                if (i == 0 && (j == 0 || j == count - 1)) || (i == count - 1 && j == 0) {
                    continue;
                }
                self.draw_alignment_pattern(positions[i], positions[j]);
            }
        }
        self.draw_format_bits(0);
        self.draw_version();
    }

    fn draw_format_bits(&mut self, mask: usize) {
        let data = (format_bits(self.error_correction) << 3) | mask as i32;
        let mut rem = data;
        for _ in 0..10 {
            rem = (rem << 1) ^ ((rem >> 9) * 0x537);
        }
        let bits = ((data << 10) | rem) ^ 0x5412;
        debug_assert_eq!(bits as u32 >> 15, 0);
        debug_assert!(bits >= 0);

        for i in 0..=5 {
            self.set_function_module(8, i, get_bit(i64::from(bits), i));
        }
        self.set_function_module(8, 7, get_bit(i64::from(bits), 6));
        self.set_function_module(8, 8, get_bit(i64::from(bits), 7));
        self.set_function_module(7, 8, get_bit(i64::from(bits), 8));
        for i in 9..15 {
            self.set_function_module(14 - i, 8, get_bit(i64::from(bits), i));
        }
        for i in 0..8 {
            self.set_function_module(self.size - 1 - i, 8, get_bit(i64::from(bits), i));
        }
        for i in 8..15 {
            self.set_function_module(8, self.size - 15 + i, get_bit(i64::from(bits), i));
        }
        self.set_function_module(8, self.size - 8, true);
    }

    fn draw_version(&mut self) {
        if self.version < 7 {
            return;
        }
        let mut rem = self.version as i32;
        for _ in 0..12 {
            rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        }
        let bits = ((self.version as i64) << 12) | i64::from(rem);
        for i in 0..18 {
            let bit = get_bit(bits, i);
            let a = self.size - 11 + i % 3;
            let b = i / 3;
            self.set_function_module(a, b, bit);
            self.set_function_module(b, a, bit);
        }
    }

    fn draw_finder_pattern(&mut self, x: usize, y: usize) {
        for dy in -4i32..=4 {
            for dx in -4i32..=4 {
                let distance = dx.abs().max(dy.abs());
                let xx = x as i32 + dx;
                let yy = y as i32 + dy;
                if xx >= 0 && xx < self.size as i32 && yy >= 0 && yy < self.size as i32 {
                    self.set_function_module(
                        xx as usize,
                        yy as usize,
                        distance != 2 && distance != 4,
                    );
                }
            }
        }
    }

    fn draw_alignment_pattern(&mut self, x: usize, y: usize) {
        for dy in -2i32..=2 {
            for dx in -2i32..=2 {
                self.set_function_module(
                    (x as i32 + dx) as usize,
                    (y as i32 + dy) as usize,
                    dx.abs().max(dy.abs()) != 1,
                );
            }
        }
    }

    fn alignment_pattern_positions(&self) -> Vec<usize> {
        if self.version == 1 {
            return Vec::new();
        }
        let num_align = self.version / 7 + 2;
        let step = (self.version * 8 + num_align * 3 + 5) / (num_align * 4 - 4) * 2;
        let mut result = Vec::with_capacity(num_align);
        let mut pos = self.size as i32 - 7;
        for _ in 0..num_align - 1 {
            result.insert(0, pos as usize);
            pos -= step as i32;
        }
        result.insert(0, 6);
        result
    }

    fn add_ecc_and_interleave(&self, data: &[u8]) -> Vec<u8> {
        assert_eq!(
            data.len(),
            num_data_codewords(self.version, self.error_correction) as usize
        );
        let level = self.error_correction as usize;
        let num_blocks = usize::from(NUM_ERROR_CORRECTION_BLOCKS[level][self.version]);
        let block_ecc_len = usize::from(ECC_CODEWORDS_PER_BLOCK[level][self.version]);
        let raw_codewords = (num_raw_data_modules(self.version) / 8) as usize;
        let num_short_blocks = num_blocks - raw_codewords % num_blocks;
        let short_block_len = raw_codewords / num_blocks;
        let rs_divisor = reed_solomon_compute_divisor(block_ecc_len);

        let mut blocks = Vec::with_capacity(num_blocks);
        let mut offset = 0usize;
        for block_index in 0..num_blocks {
            let data_len =
                short_block_len - block_ecc_len + usize::from(block_index >= num_short_blocks);
            let mut block = data[offset..offset + data_len].to_vec();
            offset += data_len;
            let ecc = reed_solomon_compute_remainder(&block, &rs_divisor);
            if block_index < num_short_blocks {
                block.push(0);
            }
            block.extend_from_slice(&ecc);
            blocks.push(block);
        }

        let mut result = Vec::with_capacity(raw_codewords);
        for i in 0..blocks[0].len() {
            for (block_index, block) in blocks.iter().enumerate() {
                if i != short_block_len - block_ecc_len || block_index >= num_short_blocks {
                    result.push(block[i]);
                }
            }
        }
        assert_eq!(result.len(), raw_codewords);
        result
    }

    fn draw_codewords(&mut self, data: &[u8]) {
        assert_eq!(
            data.len(),
            (num_raw_data_modules(self.version) / 8) as usize
        );
        let mut bit_index = 0usize;
        let size = self.size;
        let mut right = size as isize - 1;
        while right >= 1 {
            if right == 6 {
                right = 5;
            }
            for vertical in 0..size {
                for offset in 0..2 {
                    let x = (right - offset as isize) as usize;
                    let upward = ((right + 1) & 2) == 0;
                    let y = if upward {
                        size - 1 - vertical
                    } else {
                        vertical
                    };
                    let index = y * size + x;
                    if !self.is_function[index] && bit_index < data.len() * 8 {
                        self.modules[index] =
                            get_bit(i64::from(data[bit_index >> 3]), 7 - (bit_index & 7));
                        bit_index += 1;
                    }
                }
            }
            right -= 2;
        }
        assert_eq!(bit_index, data.len() * 8);
    }

    fn apply_mask(&mut self, mask: usize) {
        assert!(mask <= 7);
        let size = self.size;
        for y in 0..size {
            for x in 0..size {
                let invert = match mask {
                    0 => (x + y) % 2 == 0,
                    1 => y % 2 == 0,
                    2 => x % 3 == 0,
                    3 => (x + y) % 3 == 0,
                    4 => (x / 3 + y / 2) % 2 == 0,
                    5 => (x * y) % 2 + (x * y) % 3 == 0,
                    6 => ((x * y) % 2 + (x * y) % 3) % 2 == 0,
                    _ => ((x + y) % 2 + (x * y) % 3) % 2 == 0,
                };
                let index = y * size + x;
                if invert && !self.is_function[index] {
                    self.modules[index] = !self.modules[index];
                }
            }
        }
    }

    fn finder_penalty_count_patterns(&self, history: &[i32; 7]) -> i64 {
        let n = history[1];
        let core =
            n > 0 && history[2] == n && history[3] == n * 3 && history[4] == n && history[5] == n;
        let first = core && history[0] >= n * 4 && history[6] >= n;
        let second = core && history[6] >= n * 4 && history[0] >= n;
        i64::from(first) + i64::from(second)
    }

    fn finder_penalty_add_history(&self, mut run_length: i32, history: &mut [i32; 7]) {
        if history[0] == 0 {
            run_length += self.size as i32;
        }
        for i in (1..7).rev() {
            history[i] = history[i - 1];
        }
        history[0] = run_length;
    }

    fn finder_penalty_terminate_and_count(
        &self,
        current_color: bool,
        mut run_length: i32,
        history: &mut [i32; 7],
    ) -> i64 {
        if current_color {
            self.finder_penalty_add_history(run_length, history);
            run_length = 0;
        }
        run_length += self.size as i32;
        self.finder_penalty_add_history(run_length, history);
        self.finder_penalty_count_patterns(history)
    }

    fn penalty_score(&self) -> i64 {
        const N1: i64 = 3;
        const N2: i64 = 3;
        const N3: i64 = 40;
        const N4: i64 = 10;
        let size = self.size;
        let mut result = 0i64;

        for y in 0..size {
            let mut run_color = false;
            let mut run_x = 0i32;
            let mut history = [0i32; 7];
            for x in 0..size {
                let color = self.module(x, y);
                if color == run_color {
                    run_x += 1;
                    if run_x >= 5 {
                        result += if run_x == 5 { N1 } else { 1 };
                    }
                } else {
                    self.finder_penalty_add_history(run_x, &mut history);
                    if !run_color {
                        result += self.finder_penalty_count_patterns(&history) * N3;
                    }
                    run_color = color;
                    run_x = 1;
                }
            }
            result += self.finder_penalty_terminate_and_count(run_color, run_x, &mut history) * N3;
        }

        for x in 0..size {
            let mut run_color = false;
            let mut run_y = 0i32;
            let mut history = [0i32; 7];
            for y in 0..size {
                let color = self.module(x, y);
                if color == run_color {
                    run_y += 1;
                    if run_y >= 5 {
                        result += if run_y == 5 { N1 } else { 1 };
                    }
                } else {
                    self.finder_penalty_add_history(run_y, &mut history);
                    if !run_color {
                        result += self.finder_penalty_count_patterns(&history) * N3;
                    }
                    run_color = color;
                    run_y = 1;
                }
            }
            result += self.finder_penalty_terminate_and_count(run_color, run_y, &mut history) * N3;
        }

        for y in 0..size - 1 {
            for x in 0..size - 1 {
                let color = self.module(x, y);
                if color == self.module(x + 1, y)
                    && color == self.module(x, y + 1)
                    && color == self.module(x + 1, y + 1)
                {
                    result += N2;
                }
            }
        }

        let dark = self.modules.iter().filter(|&&module| module).count() as i64;
        let total = (size * size) as i64;
        let k = ((dark * 20 - total * 10).abs() + total - 1) / total - 1;
        result += k * N4;
        debug_assert!((0..=9).contains(&k));
        result
    }
}

fn format_bits(ecl: Ecc) -> i32 {
    match ecl {
        Ecc::Low => 1,
        Ecc::Medium => 0,
        Ecc::Quartile => 3,
        Ecc::High => 2,
    }
}

fn get_bit(value: i64, index: usize) -> bool {
    ((value >> index) & 1) != 0
}

fn num_raw_data_modules(version: usize) -> i32 {
    assert!((MIN_VERSION..=MAX_VERSION).contains(&version));
    let mut result = (16 * version as i32 + 128) * version as i32 + 64;
    if version >= 2 {
        let num_align = version as i32 / 7 + 2;
        result -= (25 * num_align - 10) * num_align - 55;
        if version >= 7 {
            result -= 36;
        }
    }
    result
}

fn num_data_codewords(version: usize, ecl: Ecc) -> i32 {
    let level = ecl as usize;
    (num_raw_data_modules(version) / 8)
        - i32::from(ECC_CODEWORDS_PER_BLOCK[level][version])
            * i32::from(NUM_ERROR_CORRECTION_BLOCKS[level][version])
}

fn reed_solomon_compute_divisor(degree: usize) -> Vec<u8> {
    assert!((1..=255).contains(&degree));
    let mut result = vec![0u8; degree];
    result[degree - 1] = 1;
    let mut root = 1u8;
    for _ in 0..degree {
        let len = result.len();
        for j in 0..len {
            let mut value = reed_solomon_multiply(result[j], root);
            if j + 1 < len {
                value ^= result[j + 1];
            }
            result[j] = value;
        }
        root = reed_solomon_multiply(root, 0x02);
    }
    result
}

fn reed_solomon_compute_remainder(data: &[u8], divisor: &[u8]) -> Vec<u8> {
    let mut result = vec![0u8; divisor.len()];
    for &byte in data {
        let factor = byte ^ result[0];
        result.remove(0);
        result.push(0);
        for i in 0..result.len() {
            result[i] ^= reed_solomon_multiply(divisor[i], factor);
        }
    }
    result
}

fn reed_solomon_multiply(x: u8, y: u8) -> u8 {
    let mut z = 0i32;
    for i in (0..8).rev() {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((i32::from(y) >> i) & 1) * i32::from(x);
    }
    debug_assert_eq!(z >> 8, 0);
    z as u8
}

/// Index 0 is unused.
const ECC_CODEWORDS_PER_BLOCK: [[u8; 41]; 4] = [
    [
        0, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28, 28,
        30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
    ],
    [
        0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28,
        28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    ],
    [
        0, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30, 28, 30,
        30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
    ],
    [
        0, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28, 30, 24,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
    ],
];

/// Index 0 is unused.
const NUM_ERROR_CORRECTION_BLOCKS: [[u8; 41]; 4] = [
    [
        0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13,
        14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25,
    ],
    [
        0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21,
        23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49,
    ],
    [
        0, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29,
        34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68,
    ],
    [
        0, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32,
        35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81,
    ],
];

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn finds_the_patterns_of_a_qr_code() {
        let qr = encode_text(b"HELLO", Ecc::Medium).expect("it fits");
        assert_eq!(qr.version(), 1);
        assert_eq!(qr.size(), 21);
        // The top left finder pattern is a 7 by 7 square
        for y in 0..7 {
            for x in 0..7 {
                let outer = x == 0 || y == 0 || x == 6 || y == 6;
                let inner = (2..=4).contains(&x) && (2..=4).contains(&y);
                assert_eq!(qr.module(x, y), outer || inner, "{x},{y}");
            }
        }
        assert!(!qr.module(-1, 0));
        assert!(!qr.module(21, 0));
        assert!(!qr.module(0, 21));
        assert_eq!(qr.modules().len(), 21 * 21);
    }

    #[test]
    fn boosts_the_error_correction_when_it_fits() {
        let qr = encode_text(b"123", Ecc::Low).expect("it fits");
        assert_eq!(qr.error_correction(), Ecc::High);
        assert_eq!(qr.version(), 1);
    }

    #[test]
    fn refuses_texts_that_are_too_long() {
        assert_eq!(
            encode_text(&vec![b'a'; 4000], Ecc::Medium).unwrap_err(),
            Error::DataTooLong
        );
        assert_eq!(
            encode_text(&vec![b'0'; 8000], Ecc::Medium).unwrap_err(),
            Error::DataTooLong
        );
        assert_eq!(
            encode_text(&vec![b'A'; 5000], Ecc::Medium).unwrap_err(),
            Error::DataTooLong
        );
        assert!(encode_text(&b"x".repeat(2331), Ecc::Medium).is_ok());
        assert!(encode_text(&b"x".repeat(2332), Ecc::Medium).is_err());
    }

    #[test]
    fn encodes_every_kind_of_text() {
        for text in [
            b"".as_slice(),
            b"1234567890",
            b"HELLO WORLD",
            b"hello world",
            "éàü日本語".as_bytes(),
        ] {
            let qr = encode_text(text, Ecc::Medium).expect("it fits");
            assert!(MIN_VERSION <= qr.version() && qr.version() <= MAX_VERSION);
            assert_eq!(qr.size(), qr.version() * 4 + 17);
            assert!(qr.mask() < 8);
        }
    }
}
