// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.stella), Copyright (c) 2026 The Batocera Team.

//! Stella, for the Atari 2600. It keeps its own settings: it only gets the game and what the player chose in ES.

use crate::files::parent;
use crate::launch::{bytes, Command, Error, Launch};
use crate::program;

enum Kind {
    Text,
    /// Yes or no, with what an unknown value means
    Switch(bool),
}

const OPTIONS: [(&str, &str, Kind); 8] = [
    ("-video", "stella_video", Kind::Text),
    ("-vsync", "stella_vsync", Kind::Switch(true)),
    ("-tv.filter", "stella_tv_filter", Kind::Text),
    ("-tv.scanlines", "stella_scanlines", Kind::Text),
    ("-tia.inter", "stella_interpolation", Kind::Switch(false)),
    ("-tia.correct_aspect", "stella_aspect", Kind::Switch(true)),
    ("-audio.stereo", "stella_stereo", Kind::Switch(false)),
    ("-audio.volume", "stella_volume", Kind::Text),
];

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let shared = [parent(launch.rom)];
    let mut command = program::command(launch, "stella", &["stella"], &shared)
        .ok_or_else(|| Error::missing("Stella", "with your package manager (stella)"))?;
    command.add(["-fullscreen", "1"]);
    for (option, key, kind) in OPTIONS {
        let Some(value) = launch.settings.get(key) else {
            continue;
        };
        let value = match kind {
            Kind::Text => value,
            Kind::Switch(usual) if launch.settings.is_on(key, usual) => b"1",
            Kind::Switch(_) => b"0",
        };
        command.add([option.as_bytes(), value]);
    }
    command.add([bytes(launch.rom)]);
    command.is_closed_by_hotkey = true; // its hotkeys are on the keyboard
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::launch::tests::launch;
    use std::path::Path;

    #[test]
    fn only_what_the_player_chose_is_given() {
        let mut launch = launch("stella", "/roms/a.a26", Path::new("/c"));
        let layer = &mut launch.settings.layers[1];
        layer.insert(b"stella_volume", b"50");
        layer.insert(b"stella_vsync", b"false");
        layer.insert(b"stella_aspect", b"later");
        layer.insert(b"stella_video", b"auto");
        let expected =
            "/bin/stella -fullscreen 1 -vsync 0 -tia.correct_aspect 1 -audio.volume 50 /roms/a.a26";
        let command = start(&launch).unwrap();
        assert_eq!(command.arguments.join(&b' '), expected.as_bytes());
    }
}
