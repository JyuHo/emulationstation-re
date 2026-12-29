// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

//! The pads of `RetroArch`: each button is given as the player pressed it in ES. Its driver "udev" can number them in
//! another way than SDL.

use crate::cores::{Buttons, Core};
use crate::gamepad::{Input, Kind};
use crate::launch::{Launch, Pad};
use crate::retroarch_config::Config;
use crate::sdl_mapping;
use std::borrow::Cow;

/// What the hotkey of the first player does with another input
const HOTKEYS: [(&str, &str); 13] = [
    ("start", "exit_emulator"),
    ("b", "menu_toggle"),
    ("a", "reset"),
    ("x", "load_state"),
    ("y", "save_state"),
    ("up", "state_slot_increase"),
    ("down", "state_slot_decrease"),
    ("left", "rewind"),
    ("right", "hold_fast_forward"),
    ("pageup", "screenshot"),
    ("pagedown", "ai_service"),
    ("l2", "shader_prev"),
    ("r2", "shader_next"),
];

const STICKS: [(&str, &str); 4] = [
    ("joystick1up", "l_y"),
    ("joystick1left", "l_x"),
    ("joystick2up", "r_y"),
    ("joystick2left", "r_x"),
];

const BUTTONS: [(&str, &str); 12] = [
    ("a", "a"),
    ("b", "b"),
    ("x", "x"),
    ("y", "y"),
    ("pageup", "l"),
    ("pagedown", "r"),
    ("l2", "l2"),
    ("r2", "r2"),
    ("l3", "l3"),
    ("r3", "r3"),
    ("start", "start"),
    ("select", "select"),
];

/// The end of the button's name for an arcade stick: X Y L1 L2 and A B R1 R2 are X Y R1 L1 and A B R2 L2
fn stick_button(name: &str, button: &'static str) -> &'static str {
    match name {
        "pageup" => "l2",
        "pagedown" => "l",
        "l2" => "r2",
        "r2" => "r",
        _ => button,
    }
}

const DIRECTIONS: [&str; 4] = ["up", "down", "left", "right"];

/// The end of the key, and its value. A key of the keyboard has another number for `RetroArch`: nothing is changed.
fn binding(input: &Input) -> Option<(&'static str, String)> {
    let id = input.id;
    match input.kind {
        Kind::Button => Some(("btn", id.to_string())),
        Kind::Axis => {
            let sign = if input.value < 0 { '-' } else { '+' };
            Some(("axis", format!("{sign}{id}")))
        }
        Kind::Hat => {
            let direction = match input.value {
                1 => "up",
                2 => "right",
                4 => "down",
                8 => "left",
                _ => return None,
            };
            Some(("btn", format!("h{id}{direction}")))
        }
        Kind::Key => None,
    }
}

fn find<'a>(inputs: &'a [Input<'a>], name: &str) -> Option<&'a Input<'a>> {
    inputs.iter().find(|input| input.name == name.as_bytes())
}

fn bind(config: &mut Config, key: &str, input: Option<&Input>) {
    if let Some((end, value)) = input.and_then(binding) {
        config.set(format!("{key}_{end}"), value);
    }
}

/// The numbers of the driver
fn inputs<'a, 'b>(pad: &'b Pad<'a>, driver: &[u8]) -> Cow<'b, [Input<'a>]> {
    match (driver, &pad.udev) {
        (b"udev", Some(udev)) => udev.into(),
        (b"sdl2", _) if !pad.mapping.is_empty() => {
            sdl_mapping::controls(pad.mapping, &pad.inputs).into()
        }
        _ => Cow::Borrowed(&pad.inputs),
    }
}

/// The one that ES gives the numbers of: Windows has no "udev", and the names of its other drivers have other numbers
fn driver<'a>(launch: &Launch<'a>) -> &'a [u8] {
    if cfg!(windows) {
        b"sdl2"
    } else {
        launch.settings.text("input_joypad_driver", "udev")
    }
}

pub fn configure(launch: &Launch, core: &Core, config: &mut Config) {
    let settings = &launch.settings;
    if settings.is_on("disableautocontrollers", false) {
        // the player does it in RetroArch
        config.set_on("input_autodetect_enable", true);
        return;
    }
    // the pads of the last game
    config.remove_starting_with("input_player");
    config.remove_starting_with("input_libretro_device_p");
    for end in ["btn", "axis"] {
        config.remove(&format!("input_enable_hotkey_{end}"));
        for (_, action) in HOTKEYS {
            config.remove(&format!("input_{action}_{end}"));
        }
    }

    let driver = driver(launch);
    config.set("input_joypad_driver", driver);
    config.set("input_max_users", "16");
    config.set_on("input_autodetect_enable", false); // ES already knows them
    for pad in &launch.pads {
        set_pad(launch, core, config, pad, &inputs(pad, driver));
    }
    if let Some(pad) = launch.pads.first() {
        set_hotkeys(config, &inputs(pad, driver));
    }
    for player in 1..=4 {
        if let Some(device) = (core.device)(launch, player) {
            config.set(format!("input_libretro_device_p{player}"), device);
        }
    }
}

fn set_pad(launch: &Launch, core: &Core, config: &mut Config, pad: &Pad, inputs: &[Input]) {
    let key = |name: &str| format!("input_player{}_{name}", pad.player);
    let is_stick = launch.settings.get("altlayout") == Some(b"fightstick");
    let buttons = BUTTONS.iter().map(|(name, button)| match is_stick {
        true => (*name, stick_button(name, button)),
        false => (*name, *button),
    });
    let mut buttons: Buttons = buttons.collect();
    (core.buttons)(launch, &mut buttons, find(inputs, "r2").is_some());
    buttons.extend(DIRECTIONS.map(|direction| (direction, direction)));
    for (name, button) in buttons {
        bind(config, &key(button), find(inputs, name));
    }

    for (name, stick) in STICKS {
        let input = find(inputs, name).filter(|input| input.kind == Kind::Axis);
        let Some(Input { id, value, .. }) = input else {
            continue;
        };
        // ES has the directions up and left: the other ones have the other sign
        let [minus, plus] = if *value < 0 { ['-', '+'] } else { ['+', '-'] };
        config.set(key(&format!("{stick}_minus_axis")), format!("{minus}{id}"));
        config.set(key(&format!("{stick}_plus_axis")), format!("{plus}{id}"));
    }
    config.set_number(&key("joypad_index"), pad.index);
    // the stick is also the directional pad, unless this one is already an axis
    let mut directions = DIRECTIONS.iter().filter_map(|name| find(inputs, name));
    let has_buttons = directions.any(|input| matches!(input.kind, Kind::Button | Kind::Hat));
    let usual = if has_buttons { "1" } else { "0" };
    let mode = (core.stick)(launch, pad.player, usual);
    config.set(key("analog_dpad_mode"), mode);
}

fn set_hotkeys(config: &mut Config, inputs: &[Input]) {
    let hotkey = find(inputs, "hotkey").filter(|input| input.kind == Kind::Button);
    let Some(hotkey) = hotkey else {
        return;
    };
    config.set_number("input_enable_hotkey_btn", hotkey.id);
    for (name, action) in HOTKEYS {
        bind(config, &format!("input_{action}"), find(inputs, name));
    }
}
