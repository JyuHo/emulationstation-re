//! The configuration of the system: lines `key=value`, some of them turned off with a `#` or a `;`. Other
//! programs read and write this file too, so what ES does not change stays as it is.

use std::fs::{self, OpenOptions};
use std::io::{self, Write};
use std::os::unix::ffi::OsStrExt;
use std::os::unix::fs::{OpenOptionsExt, PermissionsExt};
use std::path::{Path, PathBuf};

/// Keys whose line is kept even when the value is the automatic one.
const ALWAYS_WRITTEN: [&[u8]; 1] = [b"audio.device"];

/// The file has passwords: only its owner can read it.
const RIGHTS: u32 = 0o600;

fn is_off(line: &[u8]) -> bool {
    line.starts_with(b"#") || line.starts_with(b";")
}

/// The keys and their values, without the empty ones. The last value of a key is the right one.
pub fn values(text: &[u8]) -> impl Iterator<Item = (&[u8], &[u8])> {
    crate::files::lines(text).filter_map(|line| {
        let equals = line.iter().position(|byte| *byte == b'=')?;
        let (key, value) = (&line[..equals], &line[equals + 1..]);
        (!is_off(line) && !key.is_empty() && !value.is_empty()).then_some((key, value))
    })
}

/// Whether the line gives a value to the key, even if it is turned off.
fn has_key(line: &[u8], key: &[u8]) -> bool {
    let is = |line: &[u8]| {
        line.strip_prefix(key)
            .is_some_and(|rest| rest.starts_with(b"="))
    };
    line.len() > 2 && (is(line) || is_off(line) && is(&line[1..]))
}

/// The text with new values. A key without a value, or with the automatic one, loses its line.
pub fn with_changes(text: &[u8], changes: &[(&[u8], &[u8])]) -> Vec<u8> {
    let mut lines: Vec<Option<Vec<u8>>> = crate::files::lines(text)
        .map(|line| Some(line.to_vec()))
        .collect();
    for (key, value) in changes {
        let is_automatic = value.is_empty() || *value == b"auto";
        let line = [key, &b"="[..], value].concat();
        let written = (!is_automatic || ALWAYS_WRITTEN.contains(key)).then_some(&line);
        let mut found = false;
        for old in &mut lines {
            if old.as_ref().is_some_and(|old| has_key(old, key)) {
                *old = written.cloned();
                found = true;
            }
        }
        if !found && !is_automatic {
            lines.push(Some(line));
        }
    }
    let mut out = Vec::with_capacity(text.len());
    for line in lines.into_iter().flatten() {
        out.extend(line);
        out.push(b'\n');
    }
    out
}

/// The content of the file, that nobody else can read any more.
pub fn read(path: &Path) -> io::Result<Vec<u8>> {
    let text = fs::read(path)?;
    let _ = fs::set_permissions(path, fs::Permissions::from_mode(RIGHTS));
    Ok(text)
}

/// Writes the new values in a file that exists.
pub fn save(path: &Path, changes: &[(&[u8], &[u8])]) -> io::Result<()> {
    replace(path, &with_changes(&read(path)?, changes))
}

/// Writes a file that only its owner can read. The old one stays whole until the new one is complete.
pub fn replace(path: &Path, text: &[u8]) -> io::Result<()> {
    let path = &fs::canonicalize(path).unwrap_or(path.into()); // a link stays a link
    let new_path = PathBuf::from(std::ffi::OsStr::from_bytes(
        &[path.as_os_str().as_bytes(), b".tmp"].concat(),
    ));

    let _ = fs::remove_file(&new_path); // left by an interrupted writing, with other rights perhaps
    let write_new = || -> io::Result<()> {
        let mut file = OpenOptions::new()
            .write(true)
            .create_new(true)
            .mode(RIGHTS)
            .open(&new_path)?;
        file.write_all(text)?;
        file.sync_all()
    };
    let result = write_new().and_then(|()| {
        // a file mounted alone cannot be replaced, only written
        fs::rename(&new_path, path).or_else(|_| fs::write(path, text))
    });
    let _ = fs::remove_file(&new_path);
    result
}

#[cfg(test)]
mod tests {
    use super::*;

    const TEXT: &[u8] = b"# comment\n\nwifi.enabled=1\n#system.language=fr_FR\n;kodi.enabled=0\n=x\nempty=\nglobal.a=b=c\r\nwifi.enabled=0";

    #[test]
    fn reading() {
        let expected: [(&[u8], &[u8]); 3] = [
            (b"wifi.enabled", b"1"),
            (b"global.a", b"b=c\r"),
            (b"wifi.enabled", b"0"),
        ];
        assert!(values(TEXT).eq(expected));
    }

    #[test]
    fn changing() {
        let change = |text: &[u8], key: &str, value: &str| {
            let text = with_changes(text, &[(key.as_bytes(), value.as_bytes())]);
            String::from_utf8(text).unwrap()
        };
        assert_eq!(change(b"a=1\n#ab=2\n", "ab", "3"), "a=1\nab=3\n");
        assert_eq!(change(b"ab=1\n\nab=2", "ab", "auto"), "\n");
        assert_eq!(change(b"x=1", "ab", "3"), "x=1\nab=3\n");
        assert_eq!(change(b"x=1\n", "ab", ""), "x=1\n");
        assert_eq!(change(b"# ab=1\n", "ab", "2"), "# ab=1\nab=2\n");
        let device = "audio.device";
        assert_eq!(
            change(b"audio.device=x\n", device, "auto"),
            "audio.device=auto\n"
        );
        assert_eq!(change(b"", device, "auto"), "");
        assert_eq!(with_changes(TEXT, &[]), [TEXT, b"\n"].concat());
    }

    #[test]
    fn saving() {
        let folder = std::env::temp_dir().join(format!("es-config-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let (file, link) = (folder.join("conf"), folder.join("link"));
        assert!(save(&file, &[]).is_err() && !file.exists());
        fs::write(&file, "a=1\n").unwrap();
        fs::write(folder.join("conf.tmp"), "old").unwrap();
        std::os::unix::fs::symlink("conf", &link).unwrap();

        save(&link, &[(b"password", b"x")]).unwrap();
        assert_eq!(fs::read(&file).unwrap(), b"a=1\npassword=x\n");
        assert!(fs::symlink_metadata(&link).unwrap().is_symlink());
        let rights = fs::metadata(&file).unwrap().permissions().mode();
        assert_eq!(rights & 0o777, 0o600);
        assert_eq!(fs::read_dir(&folder).unwrap().count(), 2);
        fs::remove_dir_all(&folder).unwrap();
    }
}
