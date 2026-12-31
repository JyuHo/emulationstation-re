//! The options of the emulators in the menus: how each one is shown, and what is written for it.

use crate::numbers::to_float;
use crate::text::find;

/// How an option is changed, by its `preset` in `es_features.cfg`.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Control {
    /// One of the choices of the file.
    Choice,
    Hidden,
    Text,
    Password,
    Image,
    Video,
    Folder,
    Document,
    File,
    Switch,
    SwitchAuto,
    /// On, unless the user turns it off.
    SwitchOn,
    /// On when the emulator has the option off.
    SwitchReversed,
    Slider,
    SliderAuto,
    Shaders,
    VideoFilters,
    Decorations,
    VideoModes,
    Runners,
}

pub fn control(preset: &[u8]) -> Control {
    match preset {
        b"hidden" => Control::Hidden,
        b"input" => Control::Text,
        b"password" => Control::Password,
        b"image" => Control::Image,
        b"video" => Control::Video,
        b"folder" => Control::Folder,
        b"document" => Control::Document,
        b"files" => Control::File,
        b"switch" | b"switch_default_off" => Control::Switch,
        b"switchauto" => Control::SwitchAuto,
        b"switchon" | b"switch_default_on" => Control::SwitchOn,
        b"switchoff" | b"switch_default_off_reverse_value" => Control::SwitchReversed,
        b"slider" => Control::Slider,
        b"sliderauto" => Control::SliderAuto,
        b"shaders" | b"shaderset" => Control::Shaders,
        b"videofilters" => Control::VideoFilters,
        b"decorations" | b"bezel" => Control::Decorations,
        b"videomodes" | b"videomode" => Control::VideoModes,
        b"runners" => Control::Runners,
        _ => Control::Choice,
    }
}

/// Whether a switch is on for the value of the settings.
pub fn is_on(control: Control, value: &[u8]) -> bool {
    match control {
        Control::SwitchOn => value != b"0",
        Control::SwitchReversed => value != b"1",
        _ => value == b"1",
    }
}

/// The value to write for a switch. Nothing for the one that the emulator has by default.
pub fn switch_value(control: Control, is_on: bool, is_auto: bool) -> &'static str {
    let (on, off) = match control {
        Control::SwitchAuto if is_auto => ("", ""),
        Control::SwitchAuto => ("1", "0"),
        Control::SwitchOn => ("", "0"),
        Control::SwitchReversed => ("", "1"),
        _ => ("1", ""),
    };
    if is_on {
        on
    } else {
        off
    }
}

/// Whether the description of a group shows a value as on or off. Nothing if it shows the value itself.
pub fn shown_as(preset: &[u8], value: &[u8]) -> Option<bool> {
    let is_one = match value {
        b"0" => false,
        b"1" => true,
        _ => return None,
    };
    let is_reversed = control(preset) == Control::SwitchReversed;
    preset
        .starts_with(b"switch")
        .then_some(is_one != is_reversed)
}

#[derive(Debug, PartialEq)]
pub struct Slider<'a> {
    pub from: f32,
    pub to: f32,
    pub step: f32,
    pub default: f32,
    pub suffix: &'a [u8],
}

/// From the parameters, like `0 100 5 50 %`. A slider with an automatic value has no default one.
pub fn slider(parameters: &[u8], has_auto: bool) -> Slider<'_> {
    let mut slider = Slider {
        from: 0.0,
        to: 100.0,
        step: 1.0,
        default: 0.0,
        suffix: b"",
    };
    let suffix = if has_auto { 3 } else { 4 };
    let end = parameters
        .iter()
        .position(|byte| *byte == 0)
        .unwrap_or(parameters.len());
    if end == 0 {
        return slider;
    }
    for (index, part) in parameters[..end].split(|byte| *byte == b' ').enumerate() {
        match index {
            _ if index == suffix => slider.suffix = part,
            0 => slider.from = to_float(part),
            1 => slider.to = to_float(part),
            2 => slider.step = to_float(part),
            3 => slider.default = to_float(part),
            _ => {}
        }
    }
    slider
}

/// The identifier and the name of a video mode, that are given as `id:name`.
pub fn video_mode(mode: &[u8]) -> Option<(&[u8], &[u8])> {
    let end = mode
        .iter()
        .position(|byte| *byte == 0)
        .unwrap_or(mode.len());
    let mode = &mode[..end];
    let colon = mode.iter().position(|byte| *byte == b':');
    (!mode.is_empty()).then(|| {
        colon.map_or((mode, &b""[..]), |colon| {
            (&mode[..colon], &mode[colon + 1..])
        })
    })
}

/// The name of the setting. The global options can have their whole name already.
pub fn setting(config: &[u8], option: &[u8]) -> Vec<u8> {
    if config == b"global" && option.starts_with(b"global.") {
        option.to_vec()
    } else {
        [config, b".", option].concat()
    }
}

/// The value that a game takes from its system, or a system from the global options. Empty if it is the same as `value`.
pub fn inherited(setting: &[u8], value: &[u8], get: impl Fn(&[u8]) -> Vec<u8>) -> Vec<u8> {
    if setting.starts_with(b"global.") {
        return Vec::new();
    }
    let other = |name: &[u8]| {
        Some(get(name)).filter(|other| !other.is_empty() && other != b"auto" && other != value)
    };

    // snes["a game.zip"].option
    let system = find(setting, b"[\"", 0)
        .zip(find(setting, b"\"]", 0))
        .map(|(start, end)| [&setting[..start], &setting[end + 2..]].concat());
    let base = system.as_deref().unwrap_or(setting);
    let of_all = || {
        let dot = base.iter().position(|byte| *byte == b'.')?;
        other(&[b"global", &base[dot..]].concat())
    };
    system
        .as_deref()
        .and_then(other)
        .or_else(of_all)
        .unwrap_or_default()
}

/// The description of an option, with the value that it takes from the system or from the global options.
pub fn description(
    initial: &[u8],
    inherited: &[u8],
    display_name: &[u8],
    current: &[u8],
) -> Vec<u8> {
    if inherited.is_empty() || display_name.is_empty() {
        return initial.to_vec();
    }
    let line = [current, b" : ", display_name].concat();
    if initial.is_empty() {
        line
    } else {
        [initial, b"\r\n", &line].concat()
    }
}

/// An option of a submenu, with its name already translated.
pub struct SummaryItem<'a> {
    pub name: &'a [u8],
    pub value: &'a [u8],
    pub preset: &'a [u8],
    /// The value and the name of each choice
    pub choices: Vec<(&'a [u8], &'a [u8])>,
}

/// The lines of a submenu that list the stored value of each option.
pub fn summary(
    config: &[u8],
    items: &[SummaryItem],
    get: impl Fn(&[u8]) -> Vec<u8>,
    on: &[u8],
    off: &[u8],
) -> Vec<u8> {
    let mut description = Vec::new();
    for item in items {
        let storage = [config, b".", item.value].concat();
        let mut stored = get(&storage);
        if stored.is_empty() {
            continue;
        }
        let mut line = item.name.to_vec();
        if let Some((_, name)) = item.choices.iter().find(|(value, _)| *value == &stored[..]) {
            stored = name.to_vec();
        }
        if let Some(is_on) = shown_as(item.preset, &stored) {
            stored = if is_on { on.to_vec() } else { off.to_vec() };
        }
        let length = crate::case::make_upper(&mut stored);
        stored.truncate(length);
        line.extend_from_slice(b" : ");
        line.extend_from_slice(&stored);
        if !description.is_empty() {
            description.extend_from_slice(b"\r\n");
        }
        description.extend_from_slice(&line);
    }
    description
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn switches() {
        let cases = [
            ("switch", "1", ""),
            ("switchon", "", "0"),
            ("switchoff", "", "1"),
        ];
        for (preset, on, off) in cases {
            let control = control(preset.as_bytes());
            assert_eq!(
                (
                    switch_value(control, true, false),
                    switch_value(control, false, false)
                ),
                (on, off),
                "{preset}"
            );
            assert!(
                is_on(control, on.as_bytes()) && !is_on(control, off.as_bytes()),
                "{preset}"
            );
        }
        let auto = |is_on, is_auto| switch_value(Control::SwitchAuto, is_on, is_auto);
        assert_eq!(
            [auto(true, false), auto(false, false), auto(true, true)],
            ["1", "0", ""]
        );
    }

    #[test]
    fn descriptions() {
        assert_eq!(
            (shown_as(b"switchauto", b"0"), shown_as(b"switchoff", b"0")),
            (Some(false), Some(true))
        );
        assert_eq!(
            (shown_as(b"switch", b"2"), shown_as(b"slider", b"1")),
            (None, None)
        );
    }

    #[test]
    fn sliders() {
        let whole = Slider {
            from: 1.0,
            to: 9.0,
            step: 0.5,
            default: 3.0,
            suffix: b"%",
        };
        assert_eq!(slider(b"1 9 0.5 3 %", false), whole);
        assert_eq!(
            slider(b"1 9 0.5 %", true),
            Slider {
                default: 0.0,
                ..whole
            }
        );
        assert_eq!(slider(b"", false).to, 100.0);
    }

    #[test]
    fn video_modes() {
        assert_eq!(
            video_mode(b"1:1920x1080:60"),
            Some((&b"1"[..], &b"1920x1080:60"[..]))
        );
        assert_eq!(
            (video_mode(b"auto"), video_mode(b"")),
            (Some((&b"auto"[..], &b""[..])), None)
        );
    }

    #[test]
    fn option_description_shows_the_inherited_value() {
        assert_eq!(
            description(b"", b"4/3", b"4:3", b"Current setting"),
            b"Current setting : 4:3"
        );
        assert_eq!(
            description(b"A choice", b"4/3", b"4:3", b"Current setting"),
            b"A choice\r\nCurrent setting : 4:3"
        );
        assert_eq!(
            description(b"A choice", b"", b"", b"Current setting"),
            b"A choice"
        );
        assert_eq!(
            description(b"A choice", b"4/3", b"", b"Current setting"),
            b"A choice"
        );
        assert_eq!(description(b"", b"", b"", b"Current setting"), b"");
    }

    #[test]
    fn submenu_summary() {
        let get = |name: &[u8]| match name {
            b"global.filter" => b"sharp".to_vec(),
            b"global.scan" => b"1".to_vec(),
            _ => Vec::new(),
        };
        let items = [
            SummaryItem {
                name: b"Filter",
                value: b"filter",
                preset: b"",
                choices: vec![(b"sharp", b"Sharp pixels"), (b"smooth", b"Smooth")],
            },
            SummaryItem {
                name: b"Scanlines",
                value: b"scan",
                preset: b"switch",
                choices: vec![],
            },
            SummaryItem {
                name: b"Unset",
                value: b"unset",
                preset: b"",
                choices: vec![],
            },
        ];
        let description = summary(b"global", &items, get, b"ON", b"OFF");
        assert_eq!(
            description,
            b"Filter : SHARP PIXELS\r\nScanlines : ON".to_vec()
        );
    }

    #[test]
    fn inherited_values() {
        let get = |name: &[u8]| match name {
            b"global.ratio" => b"4/3".to_vec(),
            b"snes.ratio" => b"16/9".to_vec(),
            b"nes.ratio" => b"auto".to_vec(),
            _ => Vec::new(),
        };
        let inherited = |name: &str, value: &str| {
            String::from_utf8(inherited(name.as_bytes(), value.as_bytes(), get)).unwrap()
        };
        assert_eq!(inherited("snes.ratio", ""), "4/3");
        assert_eq!(inherited("snes.ratio", "4/3"), "");
        assert_eq!(inherited("snes[\"a.zip\"].ratio", ""), "16/9");
        assert_eq!(inherited("nes[\"a.zip\"].ratio", ""), "4/3");
        assert_eq!(inherited("global.ratio", ""), "");
        assert_eq!(
            (setting(b"global", b"global.a"), setting(b"snes", b"a")),
            (b"global.a".to_vec(), b"snes.a".to_vec())
        );
    }
}
