// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.devices.controller), Copyright (c) 2026 The Batocera Team.

//! The controls of the pads, for the launcher: what the inputs of ES are for SDL, that most emulators use to read the
//! pads, and the environment that makes an emulator see the pads as ES does.

/// A control of an SDL gamepad, in the order of `PadControl` in the launcher
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Control {
    South,
    East,
    West,
    North,
    Back,
    Guide,
    Start,
    LeftStick,
    RightStick,
    LeftShoulder,
    RightShoulder,
    DPadUp,
    DPadDown,
    DPadLeft,
    DPadRight,
    LeftTrigger,
    RightTrigger,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Button,
    Axis,
    Hat,
    Key,
}

/// What the player pressed for an input of ES
#[derive(Clone, Copy, Debug)]
pub struct Input<'a> {
    /// The name in ES: "a", "start", "joystick1left"...
    pub name: &'a [u8],
    pub kind: Kind,
    /// The number of the button, axis or hat
    pub id: i32,
    /// The direction of the axis, or the one of the hat
    pub value: i32,
}

impl Input<'_> {
    fn is_same(&self, other: &Self) -> bool {
        (self.kind, self.id) == (other.kind, other.id)
            && (self.kind == Kind::Button || self.value == other.value)
    }
}

/// In the order in which the shared hotkey is searched. ES has the layout of Nintendo: its "b" is at the bottom
const CONTROLS: [(&[u8], Control); 16] = [
    (b"b", Control::South),
    (b"a", Control::East),
    (b"y", Control::West),
    (b"x", Control::North),
    (b"select", Control::Back),
    (b"start", Control::Start),
    (b"l3", Control::LeftStick),
    (b"r3", Control::RightStick),
    (b"pageup", Control::LeftShoulder),
    (b"pagedown", Control::RightShoulder),
    (b"up", Control::DPadUp),
    (b"down", Control::DPadDown),
    (b"left", Control::DPadLeft),
    (b"right", Control::DPadRight),
    (b"l2", Control::LeftTrigger),
    (b"r2", Control::RightTrigger),
];

/// What the player presses with the hotkey, in this order: to leave, for the menu, to reset, to load a state, to save
/// one, for the next slot, the previous one, to rewind, to go faster, and for a screenshot
pub const HOTKEYS: [Control; 10] = [
    Control::Start,
    Control::South,
    Control::East,
    Control::North,
    Control::West,
    Control::DPadUp,
    Control::DPadDown,
    Control::DPadLeft,
    Control::DPadRight,
    Control::LeftShoulder,
];

/// The names of `SDL_GAMECONTROLLERCONFIG`, in the order in which they are written
const SDL_NAMES: [(&[u8], &str); 21] = [
    (b"b", "a"),
    (b"a", "b"),
    (b"x", "y"),
    (b"y", "x"),
    (b"l2", "lefttrigger"),
    (b"r2", "righttrigger"),
    (b"l3", "leftstick"),
    (b"r3", "rightstick"),
    (b"pageup", "leftshoulder"),
    (b"pagedown", "rightshoulder"),
    (b"start", "start"),
    (b"select", "back"),
    (b"up", "dpup"),
    (b"down", "dpdown"),
    (b"left", "dpleft"),
    (b"right", "dpright"),
    (b"joystick1up", "lefty"),
    (b"joystick1left", "leftx"),
    (b"joystick2up", "righty"),
    (b"joystick2left", "rightx"),
    (HOTKEY, "guide"),
];

const HOTKEY: &[u8] = b"hotkey";

const HIDAPI: &str = "SDL_JOYSTICK_HIDAPI";
const DIGITAL_HATS: &str = "SDL_JOYSTICK_LINUX_DIGITAL_HATS";

/// The families of pads that SDL can read through HIDAPI. An emulator can turn one on with `SDL_SetHint`, even when
/// `SDL_JOYSTICK_HIDAPI` is off, as Cemu does for the pads of `PlayStation`; it cannot when the environment has it.
const HIDAPI_FAMILIES: [&str; 25] = [
    "SDL_JOYSTICK_HIDAPI_8BITDO",
    "SDL_JOYSTICK_HIDAPI_FLYDIGI",
    "SDL_JOYSTICK_HIDAPI_GAMECUBE",
    "SDL_JOYSTICK_HIDAPI_GIP",
    "SDL_JOYSTICK_HIDAPI_JOY_CONS",
    "SDL_JOYSTICK_HIDAPI_LG4FF",
    "SDL_JOYSTICK_HIDAPI_LUNA",
    "SDL_JOYSTICK_HIDAPI_NINTENDO_CLASSIC",
    "SDL_JOYSTICK_HIDAPI_PS3",
    "SDL_JOYSTICK_HIDAPI_PS4",
    "SDL_JOYSTICK_HIDAPI_PS5",
    "SDL_JOYSTICK_HIDAPI_SHIELD",
    "SDL_JOYSTICK_HIDAPI_SINPUT",
    "SDL_JOYSTICK_HIDAPI_STADIA",
    "SDL_JOYSTICK_HIDAPI_STEAM",
    "SDL_JOYSTICK_HIDAPI_STEAM_HORI",
    "SDL_JOYSTICK_HIDAPI_STEAMDECK",
    "SDL_JOYSTICK_HIDAPI_SWITCH",
    "SDL_JOYSTICK_HIDAPI_SWITCH2",
    "SDL_JOYSTICK_HIDAPI_WII",
    "SDL_JOYSTICK_HIDAPI_XBOX",
    "SDL_JOYSTICK_HIDAPI_XBOX_360",
    "SDL_JOYSTICK_HIDAPI_XBOX_360_WIRELESS",
    "SDL_JOYSTICK_HIDAPI_XBOX_ONE",
    "SDL_JOYSTICK_HIDAPI_ZUIKI",
];

/// The control of an input of ES. The sticks and the hotkey are not controls.
pub fn control(name: &[u8]) -> Option<Control> {
    let found = CONTROLS.iter().find(|(input, _)| *input == name);
    found.map(|(_, control)| *control)
}

fn find<'a>(inputs: &'a [Input<'a>], name: &[u8]) -> Option<&'a Input<'a>> {
    inputs.iter().find(|input| input.name == name)
}

/// The control that has the same button as the hotkey, often select, or `Guide` when the hotkey is alone
pub fn hotkey(inputs: &[Input]) -> Control {
    let shared = find(inputs, HOTKEY).and_then(|hotkey| {
        let mut controls = CONTROLS.iter();
        controls.find(|(name, _)| find(inputs, name).is_some_and(|other| hotkey.is_same(other)))
    });
    shared.map_or(Control::Guide, |(_, control)| *control)
}

/// "a:b0" for a button, "dpup:h0.1" for a hat, "leftx:a0" for an axis. Nothing for a key.
fn binding(input: &Input, name: &str) -> Option<String> {
    let id = input.id;
    let inverted = |is_inverted| if is_inverted { "~" } else { "" };
    match input.kind {
        Kind::Button => Some(format!("{name}:b{id}")),
        Kind::Hat => Some(format!("{name}:h{id}.{}", input.value)),
        // ES has the up and left directions of a stick: an axis that grows the other way is inverted
        Kind::Axis if input.name.starts_with(b"joystick") => {
            Some(format!("{name}:a{id}{}", inverted(input.value > 0)))
        }
        Kind::Axis if name.starts_with("dp") => {
            let sign = if input.value < 0 { '-' } else { '+' };
            Some(format!("{name}:{sign}a{id}"))
        }
        Kind::Axis if name.ends_with("trigger") => {
            Some(format!("{name}:a{id}{}", inverted(input.value < 0)))
        }
        Kind::Axis => Some(format!("{name}:a{id}")),
        Kind::Key => None,
    }
}

/// The one of the lines that SDL reads: it skips those of the other systems
const PLATFORM: &str = if cfg!(windows) { "Windows" } else { "Linux" };

/// The line of a pad in `SDL_GAMECONTROLLERCONFIG`
pub fn sdl_line(guid: &[u8], name: &[u8], inputs: &[Input]) -> Vec<u8> {
    let mut line = guid.to_vec();
    line.push(b',');
    // a comma would end the name
    line.extend(name.iter().map(|&c| if c == b',' { b'.' } else { c }));
    line.extend(format!(",platform:{PLATFORM},").as_bytes());

    // A button that is there twice confuses SDL: the hotkey is "guide" only when it is alone
    let is_shared = hotkey(inputs) != Control::Guide;
    let names = SDL_NAMES
        .iter()
        .filter(|(input, _)| !(is_shared && *input == HOTKEY));
    for (input, name) in names {
        if let Some(text) = find(inputs, input).and_then(|input| binding(input, name)) {
            line.extend(text.as_bytes());
            line.push(b',');
        }
    }
    line
}

/// The GUID of a pad in lower case, without the checksum of its name: it changes with the version of SDL
pub fn guid_without_crc(guid: &[u8]) -> Vec<u8> {
    let mut guid = guid.to_ascii_lowercase();
    if guid.len() == 32 {
        guid[4..8].fill(b'0');
    }
    guid
}

/// SDL reads this pad with a driver of its own, not through DirectInput: all its versions know where its buttons are, but
/// they do not number them in the same way. The driver has its letter in the GUID. Only for Windows.
pub fn is_known_by_sdl(guid: &[u8]) -> bool {
    guid.get(28..30).is_some_and(|driver| driver != b"00")
}

/// The variables to give to an emulator, so that its SDL reads the pads through evdev as ES does. `get` gives a
/// variable of the environment of ES: those that the player set are kept. Nothing for Windows, that has no evdev.
pub fn environment(
    get: impl Fn(&str) -> Option<Vec<u8>>,
) -> impl Iterator<Item = (&'static str, &'static str)> {
    let mut variables = Vec::new();
    if cfg!(windows) {
        return variables.into_iter();
    }
    let text = |name| get(name).unwrap_or_default();
    let hidapi = text(HIDAPI).to_ascii_lowercase();
    let is_off = matches!(&hidapi[..], b"" | b"0" | b"false");
    if is_off {
        variables.push((HIDAPI, "0"));
        let families = HIDAPI_FAMILIES.iter();
        variables.extend(
            families
                .filter(|name| text(name).is_empty())
                .map(|name| (*name, "0")),
        );
    }
    // SDL would guess whether a hat is one, and could make two axes of it
    if text(DIGITAL_HATS).is_empty() {
        variables.push((DIGITAL_HATS, "1"));
    }
    variables.into_iter()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn input(name: &str, kind: Kind, id: i32, value: i32) -> Input<'_> {
        let name = name.as_bytes();
        Input {
            name,
            kind,
            id,
            value,
        }
    }

    fn line(guid: &[u8], name: &[u8], inputs: &[Input]) -> String {
        let line = String::from_utf8(sdl_line(guid, name, inputs)).unwrap();
        line.replace(PLATFORM, "Linux")
    }

    #[test]
    fn a_shared_hotkey_is_written_once() {
        let mut inputs = vec![
            input("a", Kind::Button, 1, 1),
            input("hotkey", Kind::Button, 6, 1),
            input("select", Kind::Button, 6, 0),
        ];
        assert_eq!(hotkey(&inputs), Control::Back);
        assert_eq!(
            line(b"03", b"Pad, two", &inputs),
            "03,Pad. two,platform:Linux,b:b1,back:b6,"
        );
        inputs[2].id = 7;
        assert_eq!(hotkey(&inputs), Control::Guide);
        assert_eq!(
            line(b"03", b"", &inputs),
            "03,,platform:Linux,b:b1,back:b7,guide:b6,"
        );
    }

    #[test]
    fn axes_have_a_direction() {
        let inputs = [
            input("joystick1up", Kind::Axis, 1, 1),
            input("joystick1left", Kind::Axis, 0, -1),
            input("l2", Kind::Axis, 2, -1),
            input("up", Kind::Axis, 7, -1),
            input("down", Kind::Hat, 0, 4),
            input("b", Kind::Key, 30, 1),
        ];
        assert_eq!(
            line(b"g", b"n", &inputs),
            "g,n,platform:Linux,lefttrigger:a2~,dpup:-a7,dpdown:h0.4,lefty:a1~,leftx:a0,"
        );
    }

    #[test]
    fn the_checksum_of_the_name_is_removed() {
        let guid = b"0300ABCD5e0400008e02000014010000";
        assert_eq!(guid_without_crc(guid), b"030000005e0400008e02000014010000");
        assert_eq!(guid_without_crc(b"0300ABCD"), b"0300abcd");
    }

    #[cfg(unix)]
    #[test]
    fn what_the_player_set_is_kept() {
        assert_eq!(environment(|_| None).count(), 27);
        let set = |name: &str| (name != DIGITAL_HATS).then(|| b"1".to_vec());
        assert_eq!(environment(set).collect::<Vec<_>>(), [(DIGITAL_HATS, "1")]);
        let family = |name: &str| (name == HIDAPI_FAMILIES[0]).then(|| b"1".to_vec());
        assert_eq!(environment(family).count(), 26);
    }
}
