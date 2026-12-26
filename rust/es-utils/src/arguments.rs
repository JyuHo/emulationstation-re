//! The command line of ES: what each argument changes.

use crate::numbers;

/// What to do with an option.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Target {
    /// A setting that is true or false: 1 or 0
    Bool,
    Int,
    Text,
    /// Plays a video, then stops
    Video,
    VideoDuration,
    /// Shows the pages that check the display
    Demo,
    /// The same, and writes their pictures in a folder
    DemoFolder,
    ShowHiddenFiles,
    NoStartupGame,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Change<'a> {
    pub target: Target,
    /// Of the setting, else empty
    pub name: &'static str,
    pub number: i32,
    pub text: &'a [u8],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Outcome {
    Run,
    /// ES tells what is wrong, and stops
    Wrong,
    Help,
}

/// The settings that an option turns on or off.
fn switches(option: &[u8]) -> &'static [(&'static str, bool)] {
    match option {
        b"--fullscreen-borderless" => &[("FullscreenBorderless", true)],
        b"--fullscreen" => &[("FullscreenBorderless", false)],
        b"--windowed" => &[("Windowed", true)],
        b"--gamelist-only" => &[("ParseGamelistOnly", true)],
        b"--ignore-gamelist" => &[("IgnoreGamelist", true)],
        b"--draw-framerate" => &[("DrawFramerate", true)],
        b"--no-exit" => &[("ShowExit", false)],
        b"--exit-on-reboot-required" => &[("ExitOnRebootRequired", true)],
        b"--no-splash" => &[("SplashScreen", false)],
        b"--debug" => &[("Debug", true), ("HideConsole", false)],
        b"--force-kiosk" => &[("ForceKiosk", true)],
        b"--force-kid" => &[("ForceKid", true)],
        b"--force-disable-filters" => &[("ForceDisableFilters", true)],
        _ => &[],
    }
}

/// The settings that take the numbers after an option.
fn number_settings(option: &[u8]) -> &'static [&'static str] {
    match option {
        b"--monitor" => &["MonitorID"],
        b"--resolution" => &["WindowWidth", "WindowHeight"],
        b"--screensize" => &["ScreenWidth", "ScreenHeight"],
        b"--screenoffset" => &["ScreenOffsetX", "ScreenOffsetY"],
        b"--screenrotate" => &["ScreenRotate"],
        b"--max-vram" => &["MaxVRAM"],
        b"--anti-aliasing" => &["AntiAliasing"],
        _ => &[],
    }
}

fn number(text: &[u8]) -> i32 {
    numbers::integer(text, i64::from(i32::MIN), i64::from(i32::MAX)) as i32
}

/// The folder of ES, that is read before the settings.
pub fn home<'a>(arguments: &[&'a [u8]]) -> Option<&'a [u8]> {
    let option = arguments.iter().position(|text| *text == b"--home")?;
    let folder = *arguments.get(option + 1)?;
    (!folder.starts_with(b"-")).then_some(folder)
}

/// Gives what the arguments change, without the name of the program. `wrong` takes what is wrong.
pub fn read<'a>(
    arguments: &[&'a [u8]],
    mut change: impl FnMut(Change<'a>),
    wrong: &mut Vec<u8>,
) -> Outcome {
    let mut left = arguments;
    while let [option, after @ ..] = left {
        let option = *option;
        let mut set = |target, name, number, text| {
            change(Change {
                target,
                name,
                number,
                text,
            });
        };
        for (name, is_on) in switches(option) {
            set(Target::Bool, *name, i32::from(*is_on), b"");
        }

        let settings = number_settings(option);
        let has_value = matches!(
            option,
            b"--video" | b"--videoduration" | b"--vsync" | b"--splash-image"
        );
        let count = settings.len().max(usize::from(has_value));
        let Some((values, after)) = after.split_at_checked(count) else {
            wrong.extend([b"No value supplied for ", option, b".\n"].concat());
            return Outcome::Wrong;
        };
        if option == b"--anti-aliasing" && !matches!(number(values[0]), 0 | 2 | 4) {
            wrong.extend(b"Invalid anti-aliasing supplied.\n");
            return Outcome::Wrong;
        }
        for (name, value) in settings.iter().zip(values) {
            set(Target::Int, *name, number(value), b"");
        }

        left = after;
        match option {
            b"--video" => set(Target::Video, "", 0, values[0]),
            b"--videoduration" => set(Target::VideoDuration, "", number(values[0]), b""),
            b"--vsync" => {
                let is_on = matches!(values[0], b"on" | b"1");
                set(Target::Bool, "VSync", i32::from(is_on), b"");
            }
            b"--splash-image" => set(Target::Text, "AlternateSplashScreen", 0, values[0]),
            b"--resolution" => set(Target::Bool, "FullscreenBorderless", 0, b""),
            b"--render-demo" => set(Target::Demo, "", 0, b""),
            b"--render-demo-capture" => {
                if let [folder, after @ ..] = after {
                    set(Target::DemoFolder, "", 0, *folder);
                    left = after;
                }
            }
            b"--show-hidden-files" => set(Target::ShowHiddenFiles, "", 0, b""),
            b"--no-startup-game" => set(Target::NoStartupGame, "", 0, b""),
            b"--help" | b"-h" => return Outcome::Help,
            _ => {}
        }
    }
    Outcome::Run
}

#[cfg(test)]
mod tests {
    use super::*;

    type Seen = (Target, &'static str, i32, String);

    fn run(line: &str) -> (Outcome, Vec<Seen>, String) {
        let arguments: Vec<&[u8]> = line.split_whitespace().map(str::as_bytes).collect();
        let (mut changes, mut wrong) = (Vec::new(), Vec::new());
        let change = |change: Change| {
            let text = String::from_utf8_lossy(change.text).into_owned();
            changes.push((change.target, change.name, change.number, text));
        };
        let outcome = read(&arguments, change, &mut wrong);
        (outcome, changes, String::from_utf8(wrong).unwrap())
    }

    #[test]
    fn options() {
        let (outcome, changes, _) = run("--resolution 1280 720 --debug --what --vsync on");
        let expected = [
            (Target::Int, "WindowWidth", 1280),
            (Target::Int, "WindowHeight", 720),
            (Target::Bool, "FullscreenBorderless", 0),
            (Target::Bool, "Debug", 1),
            (Target::Bool, "HideConsole", 0),
            (Target::Bool, "VSync", 1),
        ];
        assert_eq!(outcome, Outcome::Run);
        assert_eq!(
            changes,
            expected.map(|(target, name, number)| (target, name, number, String::new()))
        );

        let folder = (Target::DemoFolder, "", 0, "pages".to_owned());
        assert_eq!(run("--render-demo-capture pages").1, [folder]);
        assert_eq!(run("--render-demo-capture").1, []);
        assert_eq!(run("-h --video").0, Outcome::Help);
    }

    #[test]
    fn missing_values() {
        for line in [
            "--vsync",
            "--video",
            "--max-vram",
            "--windowed --resolution 1280",
        ] {
            assert_eq!(run(line).0, Outcome::Wrong, "{line}");
        }
        assert_eq!(run("--vsync").2, "No value supplied for --vsync.\n");
        assert_eq!(
            run("--anti-aliasing 3").2,
            "Invalid anti-aliasing supplied.\n"
        );
        assert_eq!(run("--anti-aliasing 4").0, Outcome::Run);
    }

    #[test]
    fn home_folder() {
        assert_eq!(home(&[b"--debug", b"--home", b"/es"]), Some(&b"/es"[..]));
        assert_eq!(home(&[b"--home", b"--debug", b"--home", b"/es"]), None);
        assert_eq!(home(&[b"--home"]), None);
    }
}
