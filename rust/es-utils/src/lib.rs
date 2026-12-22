//! Helpers of EmulationStation-RE. No C++ here, and no unsafe code: `es-ffi` does the bridging.
#![forbid(unsafe_code)]

mod blocks;
pub mod case;
mod case_tables;
pub mod md5;
pub mod sha256;
pub mod text;

/// Lowercase hexadecimal, as the known digests are written.
#[cfg(test)]
fn hex(bytes: &[u8]) -> String {
    use std::fmt::Write;
    bytes.iter().fold(String::new(), |mut hex, byte| {
        write!(hex, "{byte:02x}").expect("a String can always grow");
        hex
    })
}
