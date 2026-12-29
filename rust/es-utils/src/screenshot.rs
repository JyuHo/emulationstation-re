//! A picture of the whole screen, with the first tool that can take it.

use crate::program;
use std::ffi::{OsStr, OsString};
use std::path::Path;
use std::thread::sleep;
use std::time::Duration;

/// What the tools need to know.
#[derive(Clone, Copy, Default)]
pub struct Screen<'a> {
    pub is_wayland: bool,
    /// `$DISPLAY`, or an empty text
    pub display: &'a str,
    pub size: (i32, i32),
}

/// The commands to try, and how long each picture may take to be written, in milliseconds.
fn commands(file: &OsStr, screen: Screen) -> Vec<(Vec<OsString>, u64)> {
    let command = |words: &[&str]| -> Vec<OsString> {
        let words = words.iter().map(|word| match *word {
            "FILE" => file.to_owned(),
            word => word.into(),
        });
        words.collect()
    };
    let mut commands = Vec::new();
    if screen.is_wayland {
        commands.push((command(&["grim", "FILE"]), 1000));
    }
    commands.push((
        command(&["spectacle", "-b", "-n", "-f", "-o", "FILE"]),
        2000,
    ));
    if !screen.display.is_empty() {
        let (width, height) = screen.size;
        let size = format!("{width}x{height}");
        let start = ["ffmpeg", "-loglevel", "error", "-f", "x11grab"];
        let mut words = start.to_vec();
        words.extend(["-video_size", &size, "-i", screen.display]);
        words.extend(["-frames:v", "1", "-y", "FILE"]);
        commands.push((command(&words), 2000));
    }
    commands.push((command(&["import", "-window", "root", "FILE"]), 2000));
    commands.push((command(&["scrot", "FILE"]), 1000));
    commands
}

/// Some tools end before their file is there.
fn wait_for(file: &Path, milliseconds: u64) -> bool {
    for _ in (0..milliseconds).step_by(100) {
        if file.exists() {
            return true;
        }
        sleep(Duration::from_millis(100));
    }
    file.exists()
}

/// Writes the picture in a file, whose extension says the format. False if no tool could.
pub fn take(file: &Path, screen: Screen) -> bool {
    let _ = std::fs::remove_file(file); // it must be a new one
    let mut commands = commands(file.as_os_str(), screen).into_iter();
    commands.any(|(command, delay)| {
        let program = program::find(Path::new(&command[0]));
        program.is_some_and(|program| {
            let end = program::run(&program, &command[1..], false, |_| {});
            end == Some(0) && wait_for(file, delay)
        })
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tools() {
        let names = |screen| {
            let commands = commands(OsStr::new("/a b.png"), screen);
            let names = commands.iter().map(|(command, _)| {
                assert!(command.iter().any(|word| word == "/a b.png"));
                command[0].to_str().unwrap().to_owned()
            });
            names.collect::<Vec<_>>().join(" ")
        };
        assert_eq!(names(Screen::default()), "spectacle import scrot");
        let screen = Screen {
            is_wayland: true,
            display: ":0",
            size: (1920, 1080),
        };
        assert_eq!(names(screen), "grim spectacle ffmpeg import scrot");
        let ffmpeg = &commands(OsStr::new("a.png"), screen)[2].0;
        let words =
            "ffmpeg -loglevel error -f x11grab -video_size 1920x1080 -i :0 -frames:v 1 -y a.png";
        assert_eq!(ffmpeg.join(OsStr::new(" ")), words);
    }
}
