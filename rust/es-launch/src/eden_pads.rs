// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The pads of Eden and of Fritchii: each button is given as the player pressed it in ES.

use crate::config::{set_qt, set_qt_on};
use crate::eden::Edition;
use crate::gamepad::{guid_without_crc, hotkey, Control, Input, Kind};
use crate::launch::{Launch, Pad};
use es_utils::ini::Ini;

/// The buttons of the console, with the inputs of ES
const BUTTONS: [(&str, &str); 16] = [
    ("button_a", "a"),
    ("button_b", "b"),
    ("button_x", "x"),
    ("button_y", "y"),
    ("button_lstick", "l3"),
    ("button_rstick", "r3"),
    ("button_l", "pageup"),
    ("button_r", "pagedown"),
    ("button_zl", "l2"),
    ("button_zr", "r2"),
    ("button_plus", "start"),
    ("button_minus", "select"),
    ("button_dleft", "left"),
    ("button_dup", "up"),
    ("button_dright", "right"),
    ("button_ddown", "down"),
];

/// The name of a button in the shortcuts
fn name(control: Control) -> &'static str {
    match control {
        Control::South => "B",
        Control::East => "A",
        Control::West => "Y",
        Control::North => "X",
        Control::Back => "Minus",
        Control::Guide => "Home",
        Control::Start => "Plus",
        Control::LeftStick => "Left_Stick",
        Control::RightStick => "Right_Stick",
        Control::LeftShoulder => "L",
        Control::RightShoulder => "R",
        Control::DPadUp => "Dpad_Up",
        Control::DPadDown => "Dpad_Down",
        Control::DPadLeft => "Dpad_Left",
        Control::DPadRight => "Dpad_Right",
        Control::LeftTrigger => "ZL",
        Control::RightTrigger => "ZR",
    }
}

/// The start of each binding. The pads that are the same have a number, in the order of SDL.
fn device(launch: &Launch, pad: &Pad) -> Vec<u8> {
    let guid = guid_without_crc(pad.guid);
    let others = launch.pads.iter();
    let same =
        others.filter(|other| other.index < pad.index && guid_without_crc(other.guid) == guid);
    let start = format!("engine:sdl,port:{},guid:", same.count());
    [start.as_bytes(), &guid].concat()
}

fn button(input: &Input) -> Option<String> {
    let id = input.id;
    Some(match input.kind {
        Kind::Button => format!(",button:{id}"),
        Kind::Hat => {
            let direction = match input.value {
                1 => "up",
                2 => "right",
                4 => "down",
                8 => "left",
                _ => "",
            };
            format!(",hat:{id},direction:{direction}")
        }
        Kind::Axis => {
            let sign = if input.value < 0 { '-' } else { '+' };
            format!(",axis:{id},threshold:0.500000,invert:{sign}")
        }
        Kind::Key => return None,
    })
}

/// ES has the directions left and up of a stick: they are negative, unless the axis is inverted
fn stick(pad: &Pad, left: &str, up: &str) -> Option<String> {
    let axis = |name| {
        let input = pad.input(name).filter(|input| input.kind == Kind::Axis)?;
        Some((input.id, if input.value < 0 { '+' } else { '-' }))
    };
    let ((x, x_sign), (y, y_sign)) = (axis(left)?, axis(up)?);
    Some(format!(
        ",axis_x:{x},axis_y:{y},offset_x:0.000000,offset_y:0.000000,invert_x:{x_sign},invert_y:{y_sign},deadzone:0.150000,range:1.000000"
    ))
}

fn configure_pad(launch: &Launch, edition: &Edition, ini: &mut Ini, number: usize, pad: &Pad) {
    let settings = &launch.settings;
    let key = |name: &str| format!("player_{number}_{name}");
    set_qt(ini, "Controls", &key("type"), "0"); // the "Pro" one
    let usual = settings.is_on(edition.rumble, true);
    let rumble = settings.is_on(&format!("{}{}", edition.rumble, number + 1), usual);
    set_qt_on(ini, "Controls", &key("vibration_enabled"), rumble);

    let device = device(launch, pad);
    let mut bind = |name: &str, binding: Option<String>| {
        let binding = binding.map_or(Vec::new(), |text| [&device, text.as_bytes()].concat());
        let text = [b"\"", &binding[..], b"\""].concat();
        set_qt(ini, "Controls", &key(name), text);
    };
    for (name, input) in BUTTONS {
        bind(name, pad.input(input).and_then(button));
    }
    // the hotkey is also the button Home, unless it is shared with another one
    let home = pad.input("hotkey");
    let home = home.filter(|_| hotkey(&pad.inputs) == Control::Guide);
    bind("button_home", home.and_then(button));
    bind("button_screenshot", None);
    bind("lstick", stick(pad, "joystick1left", "joystick1up"));
    bind("rstick", stick(pad, "joystick2left", "joystick2up"));
}

pub fn configure(launch: &Launch, edition: &Edition, ini: &mut Ini) {
    for number in 0..8 {
        let pad = launch.pads.get(number);
        let key = format!("player_{number}_connected");
        set_qt_on(ini, "Controls", &key, pad.is_some());
        if let Some(pad) = pad {
            configure_pad(launch, edition, ini, number, pad);
        }
    }

    // the same buttons as for RetroArch, with the hotkey of the first player
    let pad = launch.first_pad();
    let held = pad.map_or(Control::Guide, |pad| hotkey(&pad.inputs));
    for (action, control) in [
        (edition.exit, Some(Control::Start)),
        ("Continue\\Pause%20Emulation", Some(Control::South)),
        ("Restart%20Emulation", Some(Control::East)),
        ("Capture%20Screenshot", Some(Control::LeftShoulder)),
        ("Toggle%20Turbo%20Speed", Some(Control::DPadRight)),
        // the emulator has these ones on the same buttons
        ("Fullscreen", None),
        ("Load\\Remove%20Amiibo", None),
        ("Change%20Adapting%20Filter", None),
        ("Audio%20Mute\\Unmute", None),
    ] {
        let key = format!("Shortcuts\\Main%20Window\\{action}\\Controller_KeySeq");
        let keys = control.map_or(String::new(), |control| {
            format!("{}+{}", name(held), name(control))
        });
        set_qt(ini, "UI", &key, keys);
    }
}
