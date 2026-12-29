//! The programs of a running game, found in `/proc`: the emulator can be far below the shell that ES started, or have
//! left it.

use crate::numbers::to_integer;
use std::collections::BTreeMap;
use std::fs;
use std::path::Path;

/// The folder where Linux describes the programs.
pub const PROC: &str = "/proc";

/// The shell line around the game has to go on while the game is paused: without its readers, the emulator would wait
/// when it writes.
const SHELLS: [&[u8]; 8] = [
    b"sh", b"bash", b"dash", b"head", b"read", b"cat", b"tee", b"sleep",
];

/// What a file says of a program. Empty when it has ended.
fn read(proc: &Path, id: i32, file: &str) -> Vec<u8> {
    fs::read(proc.join(id.to_string()).join(file)).unwrap_or_default()
}

fn ids(proc: &Path) -> Vec<i32> {
    let entries = fs::read_dir(proc).into_iter().flatten().flatten();
    let id = |entry: fs::DirEntry| {
        let name = entry.file_name();
        let name = name.to_str()?;
        let is_program = name.starts_with(|first: char| first.is_ascii_digit());
        is_program.then(|| to_integer(name.as_bytes()))
    };
    entries.filter_map(id).collect()
}

/// The value of a line of `status`
fn status(proc: &Path, id: i32, name: &[u8]) -> Option<Vec<u8>> {
    let status = read(proc, id, "status");
    let mut lines = status.split(|byte| *byte == b'\n');
    lines.find_map(|line| line.strip_prefix(name).map(<[u8]>::to_vec))
}

/// The first word of the name of a program.
pub fn name(proc: &Path, id: i32) -> Vec<u8> {
    let name = read(proc, id, "comm");
    let mut words = name.split(u8::is_ascii_whitespace);
    words
        .find(|word| !word.is_empty())
        .unwrap_or_default()
        .into()
}

/// False once it has ended, even if its parent has not read its code yet.
pub fn is_running(proc: &Path, id: i32) -> bool {
    status(proc, id, b"State:").is_some_and(|state| !state.contains(&b'Z'))
}

/// `root` and the programs below it.
pub fn tree(proc: &Path, root: i32) -> Vec<i32> {
    let parent = |id| Some((id, to_integer(status(proc, id, b"PPid:")?.trim_ascii())));
    let parents: BTreeMap<i32, i32> = ids(proc).into_iter().filter_map(parent).collect();
    let mut tree = vec![root];
    loop {
        let known = tree.len();
        for (id, parent) in &parents {
            if !tree.contains(id) && tree.contains(parent) {
                tree.push(*id);
            }
        }
        if tree.len() == known {
            return tree;
        }
    }
}

/// The programs, except `own`, whose command contains `game`, then those that ES started with this number and that left
/// the tree. An empty text finds nothing.
pub fn matching(proc: &Path, own: i32, game: &[u8], launch: &[u8]) -> Vec<i32> {
    let launch = match launch {
        [] => Vec::new(),
        launch => [b"ES_RE_LAUNCH_ID=", launch].concat(),
    };
    let mut found = Vec::new();
    for (file, wanted) in [("cmdline", game), ("environ", &launch)] {
        if wanted.is_empty() {
            continue;
        }
        for id in ids(proc) {
            let is_new = id != own && !found.contains(&id);
            let has = |text: &[u8]| text.windows(wanted.len()).any(|part| part == wanted);
            if is_new && has(&read(proc, id, file)) {
                found.push(id);
            }
        }
    }
    found
}

fn is_app_image(proc: &Path, id: i32) -> bool {
    let program = fs::read_link(proc.join(id.to_string()).join("exe"));
    program.is_ok_and(|program| {
        let is_image = program.as_os_str().to_string_lossy().ends_with(".AppImage");
        is_image || program.file_name().is_some_and(|name| name == "AppRun")
    })
}

/// The game itself among its programs: not the shell line around it, and what starts an `AppImage` only when there is
/// nothing else.
pub fn game(proc: &Path, programs: &[i32]) -> Vec<i32> {
    let mut programs = programs.to_vec();
    programs.retain(|id| !SHELLS.contains(&&name(proc, *id)[..]));
    let (images, game): (Vec<_>, Vec<_>) = programs.iter().partition(|id| is_app_image(proc, **id));
    if game.is_empty() {
        images
    } else {
        game
    }
}

#[cfg(all(test, unix))]
mod tests {
    use super::*;

    #[test]
    fn programs() {
        let proc = std::env::temp_dir().join(format!("es-proc-{}", std::process::id()));
        let add = |id: i32, parent: i32, name: &str, command: &str, launch: &str| {
            let folder = proc.join(id.to_string());
            fs::create_dir_all(&folder).unwrap();
            let status = format!("Name:\t{name}\nState:\tS (sleeping)\nPPid:\t{parent}\n");
            fs::write(folder.join("status"), status).unwrap();
            fs::write(folder.join("comm"), format!("{name}\n")).unwrap();
            fs::write(folder.join("cmdline"), command).unwrap();
            fs::write(
                folder.join("environ"),
                format!("A=1\0ES_RE_LAUNCH_ID={launch}\0"),
            )
            .unwrap();
            std::os::unix::fs::symlink(format!("/opt/{name}"), folder.join("exe")).unwrap();
        };
        add(10, 1, "sh", "sh\0-c\0retroarch /roms/a.zip", "7");
        add(30, 10, "AppRun", "retroarch", "7");
        add(20, 30, "retroarch", "retroarch\0/roms/a.zip", "7");
        add(40, 1, "escaped", "x", "7");
        add(50, 1, "other", "x", "77x");
        fs::create_dir_all(proc.join("self")).unwrap();

        assert_eq!(tree(&proc, 10), [10, 30, 20]);
        let sorted = |mut ids: Vec<i32>| {
            ids.sort_unstable();
            ids
        };
        assert_eq!(sorted(matching(&proc, 10, b"/roms/a.zip", b"")), [20]);
        assert_eq!(sorted(matching(&proc, 0, b"", b"7\0")), [10, 20, 30, 40]);
        assert!(matching(&proc, 0, b"", b"").is_empty());
        assert_eq!(game(&proc, &[10, 30, 20]), [20]);
        assert_eq!(game(&proc, &[10, 30]), [30]);
        assert!(is_running(&proc, 20) && !is_running(&proc, 99));
        fs::write(proc.join("20/status"), "State:\tZ (zombie)\n").unwrap();
        assert!(!is_running(&proc, 20));
        assert_eq!(name(&proc, 20), b"retroarch");
        fs::remove_dir_all(proc).unwrap();
    }
}
