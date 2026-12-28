//! Runs another program without a shell: nothing in its arguments is ever read as a command.

use std::io::{BufRead, BufReader, Read};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::mpsc::{channel, Sender};

/// The program in `$PATH`.
#[must_use]
pub fn find(name: &Path) -> Option<PathBuf> {
    let folders = std::env::var_os("PATH")?;
    std::env::split_paths(&folders)
        .filter(|folder| !folder.as_os_str().is_empty())
        .flat_map(|folder| names(&folder.join(name)))
        .find(|file| is_program(file))
}

#[cfg(unix)]
fn names(file: &Path) -> Vec<PathBuf> {
    vec![file.to_path_buf()]
}

#[cfg(windows)]
fn names(file: &Path) -> Vec<PathBuf> {
    if file.extension().is_some() {
        vec![file.to_path_buf()]
    } else {
        vec![file.with_extension("exe")]
    }
}

#[cfg(unix)]
fn is_program(file: &Path) -> bool {
    use std::os::unix::fs::PermissionsExt;
    file.metadata()
        .is_ok_and(|data| data.is_file() && data.permissions().mode() & 0o111 != 0)
}

#[cfg(windows)]
fn is_program(file: &Path) -> bool {
    file.is_file() && crate::os::is_executable(file)
}

/// The command, without the black window Windows would open for it.
#[cfg(windows)]
fn hide_window(command: &mut Command) {
    use std::os::windows::process::CommandExt;
    const CREATE_NO_WINDOW: u32 = 0x0800_0000;
    command.creation_flags(CREATE_NO_WINDOW);
}

#[cfg(unix)]
fn hide_window(_command: &mut Command) {}

/// Sends the lines of an output. A program that draws its progress ends them with a `\r`.
fn read_lines(output: impl Read, lines: &Sender<Vec<u8>>) {
    let mut output = BufReader::new(output);
    let mut line = Vec::new();
    while output.read_until(b'\n', &mut line).is_ok_and(|n| n > 0) {
        for part in line.split(|&byte| byte == b'\r' || byte == b'\n') {
            if !part.is_empty() {
                let _ = lines.send(part.to_vec());
            }
        }
        line.clear();
    }
}

/// Runs a program and gives what it prints, line by line, with its errors if `has_errors`. Returns
/// its exit code, or nothing when it could not be started or was killed.
pub fn run(
    program: &Path,
    arguments: &[std::ffi::OsString],
    has_errors: bool,
    mut on_line: impl FnMut(&[u8]),
) -> Option<i32> {
    let mut command = Command::new(program);
    command
        .args(arguments)
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(if has_errors {
            Stdio::piped()
        } else {
            Stdio::null()
        });
    hide_window(&mut command);
    let mut child = command.spawn().ok()?;

    let (sender, lines) = channel();
    let output = child.stdout.take()?;
    let errors = child.stderr.take();
    std::thread::scope(|scope| {
        let error_sender = sender.clone();
        scope.spawn(move || read_lines(output, &sender));
        scope.spawn(move || errors.map(|errors| read_lines(errors, &error_sender)));
        for line in lines {
            on_line(&line);
        }
    });
    child.wait().ok()?.code()
}

/// Runs a program and gives what it writes, piece by piece, without its errors. Returns its exit code, or
/// nothing when it could not be started or was killed.
pub fn read(
    program: &Path,
    arguments: &[&std::ffi::OsStr],
    mut on_piece: impl FnMut(&[u8]),
) -> Option<i32> {
    let mut command = Command::new(program);
    command
        .args(arguments)
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::null());
    hide_window(&mut command);
    let mut child = command.spawn().ok()?;
    let mut output = child.stdout.take()?;
    let mut buffer = vec![0; 64 * 1024];
    let is_whole = loop {
        match output.read(&mut buffer) {
            Ok(0) => break true,
            Ok(length) => on_piece(&buffer[..length]),
            Err(error) if error.kind() == std::io::ErrorKind::Interrupted => {}
            Err(_) => break false,
        }
    };
    drop(output);
    let code = child.wait().ok()?.code()?;
    is_whole.then_some(code)
}

#[cfg(all(test, unix))]
mod tests {
    use super::*;

    fn shell(script: &str, has_errors: bool) -> (Option<i32>, Vec<String>) {
        let mut lines = Vec::new();
        let arguments = ["-c".into(), script.into()];
        let code = run(Path::new("sh"), &arguments, has_errors, |line| {
            lines.push(String::from_utf8_lossy(line).into_owned());
        });
        lines.sort();
        (code, lines)
    }

    #[test]
    fn programs() {
        assert!(find(Path::new("sh")).is_some());
        assert!(find(Path::new("no-such-program")).is_none());

        let script = "printf 'a\\r50%%\\n\\nlast'; echo error >&2; exit 3";
        assert_eq!(
            shell(script, true),
            (
                Some(3),
                ["50%", "a", "error", "last"].map(String::from).to_vec()
            )
        );
        assert_eq!(shell(script, false).1.len(), 3);
        assert_eq!(run(Path::new("no-such-program"), &[], false, |_| ()), None);

        let mut output = Vec::new();
        let arguments =
            ["-c", "printf 'a\\n\\n\\0b'; echo error >&2; exit 2"].map(std::ffi::OsStr::new);
        let code = read(Path::new("sh"), &arguments, |piece| output.extend(piece));
        assert_eq!((code, &output[..]), (Some(2), &b"a\n\n\0b"[..]));
        assert_eq!(read(Path::new("no-such-program"), &[], |_| ()), None);
    }
}
