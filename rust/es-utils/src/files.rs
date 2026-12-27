//! The content of files, and what the disk knows about them.

use crate::crc32;
use std::fs::{self, File};
use std::io::{self, Read};
use std::os::unix::fs::MetadataExt;
use std::path::Path;

/// `RetroArch` only looks at the start of a file, and so must ES to find the same CRC.
const CRC_LIMIT: u64 = 64 * 1024 * 1024;

/// The whole file, without the mark some editors put before UTF-8. Empty if it cannot be read.
pub fn read_text(path: &Path) -> Vec<u8> {
    let mut text = Vec::new();
    if let Ok(mut file) = File::open(path) {
        // what was read before an error is kept
        let _ = file.read_to_end(&mut text);
    }
    if text.starts_with(b"\xEF\xBB\xBF") {
        text.drain(..3);
    }
    text
}

/// The lines of a text, without their `\n`. There is no line after the last one.
pub fn lines(text: &[u8]) -> impl Iterator<Item = &[u8]> {
    text.split_inclusive(|byte| *byte == b'\n')
        .map(|line| line.strip_suffix(b"\n").unwrap_or(line))
}

/// The whole file as it is. Empty if it cannot be read, or if its size is not known, as in `/proc`.
pub fn read_bytes(path: &Path) -> Vec<u8> {
    let read = || -> io::Result<Vec<u8>> {
        let mut file = File::open(path)?;
        let size = file.metadata()?.len();
        let mut bytes = vec![0; usize::try_from(size).unwrap_or_default()];
        file.read_exact(&mut bytes)?;
        Ok(bytes)
    };
    match fs::metadata(path) {
        Ok(info) if info.is_file() => read().unwrap_or_default(),
        _ => Vec::new(),
    }
}

/// Replaces the content of `to`, or creates it with the default rights. A file copied to itself is left alone.
pub fn copy(from: &Path, to: &Path) -> io::Result<()> {
    let mut source = File::open(from)?;
    let info = source.metadata()?;
    if info.is_dir() {
        return Err(io::ErrorKind::InvalidInput.into());
    }
    if fs::metadata(to).is_ok_and(|other| other.dev() == info.dev() && other.ino() == info.ino()) {
        return Ok(());
    }
    io::copy(&mut source, &mut File::create(to)?).map(|_| ())
}

/// The CRC of the first 64 MB of a file.
pub fn crc32_of_file(path: &Path) -> io::Result<u32> {
    let mut file = File::open(path)?.take(CRC_LIMIT);
    let mut buffer = vec![0; 1024 * 1024];
    let mut crc = 0;
    loop {
        match file.read(&mut buffer) {
            Ok(0) => return Ok(crc),
            Ok(length) => crc = crc32::update(crc, &buffer[..length]),
            Err(error) if error.kind() == io::ErrorKind::Interrupted => {}
            Err(_) => return Ok(crc), // the CRC of what could be read
        }
    }
}

/// What the disk says about a file, or about the one a link points to.
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Info {
    pub size: u64,
    /// The last change of the file or of its rights, in seconds since 1970
    pub changed: i64,
    /// The last change of its content
    pub modified: i64,
}

pub fn info(path: &Path) -> io::Result<Info> {
    let info = fs::metadata(path)?;
    Ok(Info {
        size: info.len(),
        changed: info.ctime(),
        modified: info.mtime(),
    })
}

/// A size with two decimals, in the largest unit that fits. `unit` is the one of `size`: 0 for KB, 1 for MB.
pub fn size_text(mut size: u64, unit: usize) -> String {
    const UNITS: [&str; 5] = ["KB", "MB", "GB", "TB", "PB"];
    let mut unit = unit.min(UNITS.len() - 1);
    let mut rest = 0;
    while size >= 1024 && unit + 1 < UNITS.len() {
        rest = size % 1024;
        size /= 1024;
        unit += 1;
    }
    let size = f64::from(size as f32) + rest as f64 / 1024.0;
    format!("{size:.2} {}", UNITS[unit])
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn texts_and_lines() {
        let folder = std::env::temp_dir().join(format!("es-files-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let (a, b) = (folder.join("a"), folder.join("b"));

        // files of one or two bytes used to be empty
        for (content, text) in [
            (&b"5\n"[..], &b"5\n"[..]),
            (b"7", b"7"),
            (b"", b""),
            (b"\xEF\xBB\xBFabc", b"abc"),
            (b"\xEF\xBB", b"\xEF\xBB"),
        ] {
            fs::write(&a, content).unwrap();
            assert_eq!(read_text(&a), text);
            assert_eq!(read_bytes(&a), content);
        }

        fs::write(&a, "content").unwrap();
        copy(&a, &b).unwrap();
        copy(&b, &b).unwrap();
        assert_eq!(read_text(&b), b"content");
        assert_eq!(crc32_of_file(&b).unwrap(), crc32::update(0, b"content"));
        assert_eq!(info(&b).unwrap().size, 7);

        assert!(copy(&folder, &b).is_err());
        assert_eq!(read_text(&b), b"content");
        assert!(copy(&folder.join("none"), &b).is_err());
        assert!(read_text(&folder).is_empty() && read_bytes(&folder).is_empty());
        assert!(read_text(&folder.join("none")).is_empty());
        fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn full_disk() {
        if Path::new("/dev/full").exists() {
            assert!(copy(Path::new("/proc/self/exe"), Path::new("/dev/full")).is_err());
        }
    }

    #[test]
    fn lines_of_a_text() {
        let cut = |text: &'static str| lines(text.as_bytes()).collect::<Vec<_>>();
        assert_eq!(cut("a\r\n\nb"), [&b"a\r"[..], b"", b"b"]);
        assert_eq!(cut("a\n"), [b"a"]);
        assert_eq!(cut("\n"), [b""]);
        assert!(cut("").is_empty());
    }

    #[test]
    fn sizes() {
        assert_eq!(size_text(0, 0), "0.00 KB");
        assert_eq!(size_text(1536, 0), "1.50 MB");
        assert_eq!(size_text(1536, 1), "1.50 GB");
        assert_eq!(size_text(3 << 40, 1), "3072.00 PB");
    }
}
