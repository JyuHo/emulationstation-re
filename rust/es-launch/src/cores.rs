// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! What each core changes in the configuration of `RetroArch`. A core that is not here still runs, without options.

mod arcade;
mod atari;
mod home;
mod nes;
mod nintendo;
mod nintendo64;
mod sega;
mod sony;
mod vice;

use crate::launch::{Launch, Pad};
use crate::retroarch_config::Config;
use std::path::PathBuf;

pub enum Value {
    Fixed(&'static str),
    /// The option of ES that has the name of the key, and its usual value
    Same(&'static str),
    /// The same option, that has no usual value
    IfChosen,
    /// An option of ES and its usual value
    Chosen(&'static str, &'static str),
    /// The same thing, but the core calls "auto" what ES calls "automatic"
    Auto(&'static str, &'static str),
    /// What the core reads when the option is on, then when it is off
    Switch(&'static str, bool, [&'static str; 2]),
    Made(for<'a> fn(&Launch<'a>) -> &'a [u8]),
}

type Options = &'static [(&'static str, Value)];

/// The buttons of ES, with those of `RetroArch`
pub type Buttons = Vec<(&'static str, &'static str)>;

/// The GL drivers of `RetroArch`: some cores only have one of them
#[derive(Clone, Copy, PartialEq, Eq)]
enum Driver {
    Any,
    /// "gl", the compatibility one
    Gl,
    /// "glcore"
    GlCore,
}

pub struct Core {
    /// Those of Batocera, and those of the libraries
    names: &'static [&'static str],
    table: Options,
    /// The options that some games do not have, after those of the table
    options: fn(&Launch, &mut Config),
    /// The settings of `RetroArch` itself, after all the other ones
    pub config: fn(&Launch, &mut Config),
    /// Moves the buttons. The last value is false for a pad without a right trigger.
    pub buttons: fn(&Launch, &mut Buttons, bool),
    /// The use of the left stick by this player: "1" when it is also the directional pad, that is the usual value
    /// for most of the pads, given here
    pub stick: fn(&Launch, i32, &'static str) -> &'static str,
    /// The controller that a player, from 1 to 4, has on the console
    pub device: for<'a> fn(&Launch<'a>, i32) -> Option<&'a [u8]>,
    driver: Driver,
    /// False when it cannot go back in time
    pub can_rewind: fn(&Launch) -> bool,
    /// What `RetroArch` opens. Empty when the core finds the game by itself.
    pub game: fn(&Launch) -> PathBuf,
    pub arguments: fn(&Launch) -> &'static [&'static str],
}

const USUAL: Core = Core {
    names: &[],
    table: &[],
    options: |_, _| (),
    config: |_, _| (),
    buttons: |_, _, _| (),
    stick: |_, _, usual| usual,
    device: |_, _| None,
    driver: Driver::Any,
    can_rewind: |_| true,
    game: |launch| launch.rom.into(),
    arguments: |_| &[],
};

static CORES: [&[Core]; 9] = [
    arcade::CORES,
    atari::CORES,
    home::CORES,
    nes::CORES,
    nintendo::CORES,
    nintendo64::CORES,
    sega::CORES,
    sony::CORES,
    vice::CORES,
];

/// The core with this name in `es_systems.cfg`
pub fn find(name: &[u8]) -> &'static Core {
    static OTHER: Core = USUAL;
    let has_name = |core: &&Core| core.names.iter().any(|known| known.as_bytes() == name);
    CORES.into_iter().flatten().find(has_name).unwrap_or(&OTHER)
}

impl Core {
    pub fn set_options(&self, launch: &Launch, config: &mut Config) {
        set_all(launch, config, self.table);
        (self.options)(launch, config);
    }

    /// The video driver when the player chose none
    pub fn video_driver(&self, launch: &Launch) -> &'static str {
        // on a Raspberry Pi, "gl" is the one that uses GLES
        match self.driver {
            Driver::Any if launch.is_x86_64 => "glcore",
            Driver::GlCore => "glcore",
            Driver::Any | Driver::Gl => "gl",
        }
    }
}

impl Value {
    /// What the core reads. None when it keeps its own value.
    fn text<'a>(&self, launch: &Launch<'a>, key: &str) -> Option<&'a [u8]> {
        let settings = &launch.settings;
        Some(match self {
            Value::Fixed(text) => text.as_bytes(),
            Value::Same(usual) => settings.text(key, usual),
            Value::IfChosen => return settings.get(key),
            Value::Chosen(option, usual) => settings.text(option, usual),
            Value::Auto(option, usual) => match settings.text(option, usual) {
                b"automatic" => b"auto",
                text => text,
            },
            Value::Switch(option, usual, [on, off]) => {
                let is_on = settings.is_on(option, *usual);
                (if is_on { on } else { off }).as_bytes()
            }
            Value::Made(make) => make(launch),
        })
    }
}

fn set_all(launch: &Launch, config: &mut Config, options: &[(&str, Value)]) {
    for (key, value) in options {
        if let Some(text) = value.text(launch, key) {
            config.set(key, text);
        }
    }
}

/// Gives other buttons of `RetroArch` to some of those of ES
fn move_buttons(buttons: &mut Buttons, moved: &[(&str, &'static str)]) {
    for (button, target) in buttons {
        if let Some((_, new)) = moved.iter().find(|(name, _)| name == button) {
            *target = new;
        }
    }
}

fn enabled(is_on: bool) -> &'static [u8] {
    if is_on {
        b"enabled"
    } else {
        b"disabled"
    }
}

/// Whether the player asked for a hack that makes the picture wider, on a wide screen
fn is_widened(launch: &Launch, option: &str, value: &[u8]) -> bool {
    let settings = &launch.settings;
    settings.get(option) == Some(value) && settings.get("ratio") == Some(b"16/9")
}

/// The picture has no border to draw over
fn has_no_bezel(launch: &Launch) -> bool {
    matches!(launch.settings.get("bezel"), None | Some(b"none"))
}

/// The ports of the console that have an adapter for several pads
fn has_multitap(launch: &Launch, option: &str, port: u8) -> &'static [u8] {
    let chosen = launch.settings.text(option, "");
    enabled(chosen == b"port12" || chosen == [b"port", &[b'0' + port][..]].concat())
}

/// A pad that has the shape of the one of a console. The adapters share their number: the name is needed too.
fn is_known(pad: &Pad, guids: &[&[u8]], names: &[&[u8]]) -> bool {
    guids.contains(&pad.guid) && names.contains(&pad.name)
}

/// Gives its shape to the pads of a console, or when the player asks for it with one of these options
fn set_shape(
    config: &mut Config,
    launch: &Launch,
    options: &[&str; 4],
    is_known: impl Fn(&Pad) -> bool,
    buttons: &[(&str, &str)],
) {
    for pad in &launch.pads {
        let index = usize::try_from(pad.player - 1).ok();
        let option = index.and_then(|index| options.get(index));
        let chosen = option.map(|option| launch.settings.text(option, "retropad"));
        if is_known(pad) || chosen.is_some_and(|shape| shape != b"retropad") {
            for (button, value) in buttons {
                config.set(format!("input_player{}_{button}", pad.player), value);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_name_is_for_one_core() {
        let mut names: Vec<_> = CORES.into_iter().flatten().flat_map(|c| c.names).collect();
        let count = names.len();
        names.sort();
        names.dedup();
        assert_eq!((names.len(), count), (62, 62));
        assert!(find(b"unknown").names.is_empty());
    }
}
