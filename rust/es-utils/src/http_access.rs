//! Who can use the file manager of the web API, and where it can go.

use crate::case;
use crate::os::{self, OsStrExt};
use crate::text::{split_any, starts_with, trim};
use std::ffi::OsStr;
use std::path::Path;

/// The full path of a file of a folder. None if it leaves the folder, by `..` or by a link.
/// With `must_exist` false, the file can be a new one, but not its folder.
pub fn resolve(root: &[u8], relative: &[u8], must_exist: bool) -> Option<Vec<u8>> {
    if root.is_empty() || relative.contains(&0) {
        return None;
    }
    let root = os::canonicalize(OsStr::from_bytes(root)).ok()?;
    let mut target = root.clone();
    let mut leaves = false;
    split_any(relative, b"/\\", true, |part| match part {
        b"." => {}
        b".." => leaves = true,
        // another disk, or a stream hidden in a file
        _ if cfg!(windows) && part.contains(&b':') => leaves = true,
        _ => target.push(OsStr::from_bytes(part)),
    });
    if leaves {
        return None;
    }
    if target == root {
        return Some(os::path_bytes(&root).into_owned());
    }

    if target.symlink_metadata().is_ok() {
        // the real place must be in the folder, whatever the links
        if let Ok(real) = os::canonicalize(&target) {
            // the link itself, so that to delete it does not delete its target
            let is_inside = real.starts_with(&root);
            return is_inside.then(|| os::path_bytes(&target).into_owned());
        }
        // a link to nothing: only its folder is checked, as for a new file
    }
    if must_exist {
        return None;
    }
    let parent = os::canonicalize(target.parent()?).ok()?;
    let path = parent.join(Path::new(target.file_name()?));
    parent
        .starts_with(&root)
        .then(|| os::path_bytes(&path).into_owned())
}

/// `HttpFileAccess::Access`
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Access {
    Granted,
    /// From the network, and ES has no password
    NoPassword,
    /// From the network, without a password
    MissingPassword,
    WrongPassword,
}

fn is_local(address: &[u8]) -> bool {
    matches!(address, b"127.0.0.1" | b"::1" | b"::ffff:127.0.0.1")
}

fn host_without_port(host: &[u8]) -> Vec<u8> {
    let host = case::lower(trim(host));
    let end = |byte| host.iter().position(|other| *other == byte);
    if host.first() == Some(&b'[') {
        return end(b']').map_or(host.clone(), |end| host[1..end].to_vec());
    }
    host[..end(b':').unwrap_or(host.len())].to_vec()
}

fn base64_value(byte: u8) -> Option<u32> {
    let value = match byte {
        b'A'..=b'Z' => byte - b'A',
        b'a'..=b'z' => byte - b'a' + 26,
        b'0'..=b'9' => byte - b'0' + 52,
        b'+' => 62,
        b'/' => 63,
        _ => return None,
    };
    Some(value.into())
}

/// What is not base64 is skipped.
fn base64(text: &[u8]) -> Vec<u8> {
    let mut result = Vec::with_capacity(text.len() / 4 * 3);
    let (mut value, mut bits) = (0u32, 0);
    let text = text.iter().take_while(|byte| **byte != b'=');
    for digit in text.filter_map(|byte| base64_value(*byte)) {
        value = (value << 6) | digit;
        bits += 6;
        if bits >= 8 {
            bits -= 8;
            result.push(((value >> bits) & 0xFF) as u8);
        }
    }
    result
}

/// Takes the same time whatever the first difference is, so that it does not help to guess.
fn is_same_secret(given: &[u8], secret: &[u8]) -> bool {
    let secret_bytes = secret.iter().chain(std::iter::repeat(&0));
    let differences = given.iter().zip(secret_bytes);
    let difference = differences.fold(0, |all, (a, b)| std::hint::black_box(all | (a ^ b)));
    difference == 0 && given.len() == secret.len()
}

/// From this computer, the name of the host must be local, so that a web page cannot use the API by giving its own
/// name to this computer (DNS rebinding). From the network, the password is needed, with any user name.
pub fn check(address: &[u8], host: &[u8], authorization: &[u8], password: &[u8]) -> Access {
    let is_local_host = || {
        matches!(
            &host_without_port(host)[..],
            b"localhost" | b"127.0.0.1" | b"::1"
        )
    };
    if is_local(address) && is_local_host() {
        return Access::Granted;
    }
    if password.is_empty() {
        return Access::NoPassword;
    }
    if !starts_with(authorization, b"Basic ") {
        return Access::MissingPassword;
    }
    let credentials = base64(&authorization[6..]);
    let colon = credentials.iter().position(|byte| *byte == b':');
    match colon {
        Some(colon) if is_same_secret(&credentials[colon + 1..], password) => Access::Granted,
        _ => Access::WrongPassword,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    #[test]
    fn access() {
        assert_eq!(check(b"::1", b" [::1]:1234", b"", b"pw"), Access::Granted);
        assert_eq!(
            check(b"127.0.0.1", b"LOCALHOST:1", b"", b""),
            Access::Granted
        );
        assert_eq!(
            check(b"127.0.0.1", b"evil.example", b"", b""),
            Access::NoPassword
        );
        assert_eq!(
            check(b"192.168.1.2", b"localhost", b"", b"pw"),
            Access::MissingPassword
        );
        let given = b"Basic dXNlcjpwdw==";
        assert_eq!(check(b"192.168.1.2", b"es", given, b"pw"), Access::Granted);
        for wrong in ["p", "pw2", "pW"] {
            assert_eq!(
                check(b"192.168.1.2", b"es", given, wrong.as_bytes()),
                Access::WrongPassword
            );
        }
    }

    #[test]
    fn paths() {
        let folder = std::env::temp_dir().join(format!("es-http-access-{}", std::process::id()));
        fs::create_dir_all(folder.join("root/sub")).unwrap();
        let folder = os::canonicalize(folder).unwrap();
        os::symlink(&folder, folder.join("root/out")).unwrap();
        let root = folder.join("root");
        let resolve = |path: &str, must_exist| {
            let path = resolve(root.as_os_str().as_bytes(), path.as_bytes(), must_exist)?;
            Some(
                String::from_utf8(path)
                    .unwrap()
                    .replace(root.to_str().unwrap(), "R"),
            )
        };
        assert_eq!(resolve("", true).as_deref(), Some("R"));
        assert_eq!(resolve("./sub//new", false).as_deref(), Some("R/sub/new"));
        for wrong in ["..", "sub\\..\\..", "out", "out/new", "missing/new", "a\0"] {
            assert_eq!(resolve(wrong, false), None, "{wrong}");
        }
        assert_eq!(resolve("new", true), None);
        fs::remove_dir_all(folder).unwrap();
    }
}
