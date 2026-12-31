//! The commands that the scripts of the events run: how their arguments are written.

use crate::case;
use crate::path;

/// The command that starts `script` with `event` and the arguments, each one quoted when it has a space.
/// An empty argument ends the list. Quotes inside an argument are removed.
pub fn command(script: &[u8], event: &[u8], args: &[&[u8]]) -> Vec<u8> {
    let mut command = Vec::new();
    if script.contains(&b' ') {
        command.push(b'"');
        command.extend_from_slice(script);
        command.push(b'"');
    } else {
        command.extend_from_slice(script);
    }
    if !event.is_empty() {
        command.push(b' ');
        command.extend_from_slice(event);
    }
    for arg in args {
        if arg.is_empty() {
            break;
        }
        let inner = if arg.first() == Some(&b'"') && arg.last() == Some(&b'"') {
            if arg.len() >= 2 {
                &arg[1..arg.len() - 1]
            } else {
                &b""[..]
            }
        } else {
            *arg
        };
        let data: Vec<u8> = inner.iter().copied().filter(|byte| *byte != b'"').collect();
        command.push(b' ');
        if data.contains(&b' ') {
            command.push(b'"');
            command.extend_from_slice(&data);
            command.push(b'"');
        } else {
            command.extend_from_slice(&data);
        }
    }
    command
}

/// Whether a script of an event can be run, from its extension.
pub fn is_supported(path: &[u8]) -> bool {
    let extension = case::lower(path::extension(path, true));
    matches!(
        &extension[..],
        b".exe" | b".cmd" | b".bat" | b".ps1" | b".sh" | b".py"
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn arguments_are_quoted_and_cleaned() {
        assert_eq!(
            command(b"/usr/bin/my script.sh", b"game-start", &[b"a b", b"x"]),
            b"\"/usr/bin/my script.sh\" game-start \"a b\" x"
        );
        assert_eq!(
            command(b"/bin/run", b"", &[b"\"a\"b\"", b"plain", b""]),
            b"/bin/run ab plain"
        );
        assert_eq!(command(b"/bin/run", b"quit", &[b""]), b"/bin/run quit");
        assert_eq!(command(b"/bin/run", b"event", &[b"\""]), b"/bin/run event ");
    }

    #[test]
    fn scripts_have_supported_extensions() {
        for path in [
            "/a/b.sh",
            "C:\\a\\B.PY",
            "/x/tool.exe",
            "/x/a.bat",
            "/x/a.ps1",
            "/x/a.cmd",
        ] {
            assert!(is_supported(path.as_bytes()), "{path}");
        }
        for path in ["/a/b.txt", "/a/noext", "/a/sh"] {
            assert!(!is_supported(path.as_bytes()), "{path}");
        }
    }
}
