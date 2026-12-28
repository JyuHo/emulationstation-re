// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! ES numbers the buttons as the pad does. The driver "sdl2" of `RetroArch` numbers the controls of SDL: the button at the
//! bottom is 0 for all the pads. What SDL knows of the pad says which button is where.

use crate::gamepad::{guid_without_crc, is_known_by_sdl, Input, Kind};
use crate::launch::Pad;

/// In the order of `SDL_GameControllerButton`
const BUTTONS: [&str; 21] = [
    "a",
    "b",
    "x",
    "y",
    "back",
    "guide",
    "start",
    "leftstick",
    "rightstick",
    "leftshoulder",
    "rightshoulder",
    "dpup",
    "dpdown",
    "dpleft",
    "dpright",
    "misc1",
    "paddle1",
    "paddle2",
    "paddle3",
    "paddle4",
    "touchpad",
];

/// In the order of `SDL_GameControllerAxis`
const AXES: [&str; 6] = [
    "leftx",
    "lefty",
    "rightx",
    "righty",
    "lefttrigger",
    "righttrigger",
];
const FIRST_TRIGGER: i32 = 4;

/// A part of an axis: a half, or all of it
fn half(text: &str) -> (i32, &str) {
    match text.as_bytes().first() {
        Some(b'-') => (-1, &text[1..]),
        Some(b'+') => (1, &text[1..]),
        _ => (0, text),
    }
}

/// The control `name`, moved in a direction when it is an axis
fn control(name: &str, direction: i32) -> Option<(Kind, i32, i32)> {
    let place = |names: &[&str]| {
        let place = names.iter().position(|other| *other == name)?;
        i32::try_from(place).ok()
    };
    if let Some(button) = place(&BUTTONS) {
        return Some((Kind::Button, button, 1));
    }
    let axis = place(&AXES)?;
    let is_trigger = axis >= FIRST_TRIGGER;
    Some((Kind::Axis, axis, if is_trigger { 1 } else { direction }))
}

/// What the input is for SDL, from one of the parts of the mapping: "a:b0", "dpup:h0.1", "leftx:a0", "lefty:a1~"...
fn read(part: &str, input: &Input) -> Option<(Kind, i32, i32)> {
    let (name, source) = part.split_once(':')?;
    let (of_control, name) = half(name);
    let (of_source, source) = half(source);
    let (source, is_inverted) = match source.strip_suffix('~') {
        Some(source) => (source, true),
        None => (source, false),
    };
    let number = |kind| source.strip_prefix(kind)?.parse::<i32>().ok();
    let direction = match input.kind {
        Kind::Button => (number('b')? == input.id).then_some(1),
        Kind::Hat => {
            let (hat, value) = source.strip_prefix('h')?.split_once('.')?;
            let is_it = hat.parse() == Ok(input.id) && value.parse() == Ok(input.value);
            is_it.then_some(1)
        }
        Kind::Axis => {
            let sign = input.value.signum();
            let is_it = number('a')? == input.id && (of_source == 0 || of_source == sign);
            is_it.then_some(if is_inverted { -sign } else { sign })
        }
        Kind::Key => None,
    }?;
    control(
        name,
        if of_control == 0 {
            direction
        } else {
            of_control
        },
    )
}

/// The inputs, with the numbers of the controls of SDL. Those that SDL does not know are left out.
pub fn controls<'a>(mapping: &[u8], inputs: &[Input<'a>]) -> Vec<Input<'a>> {
    let mapping = String::from_utf8_lossy(mapping);
    let converted = inputs.iter().filter_map(|input| {
        let (kind, id, value) = mapping.split(',').find_map(|part| read(part, input))?;
        Some(Input {
            kind,
            id,
            value,
            ..*input
        })
    });
    converted.collect()
}

/// Lines of `SDL_GAMECONTROLLERCONFIG`: an older SDL does not know all these pads, and would number them as ES does
pub fn lines(pads: &[Pad]) -> Vec<u8> {
    let pads = pads.iter().filter(|pad| !is_known_by_sdl(pad.guid));
    let lines = pads.filter_map(|pad| {
        let guid_length = pad.mapping.iter().position(|byte| *byte == b',')?;
        let mapping = &pad.mapping[guid_length..];
        Some([&guid_without_crc(pad.guid), mapping].concat())
    });
    lines.collect::<Vec<_>>().join(&b'\n')
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_older_sdl_learns_the_pads() {
        let pad = |guid, mapping| Pad {
            player: 1,
            index: 0,
            guid,
            name: b"",
            device: b"",
            inputs: Vec::new(),
            udev: None,
            mapping,
        };
        let pads = [
            pad(
                b"0300ABCD5e0400008e02000000000000",
                b"0300ABCD5e0400008e02000000000000,Pad,a:b0,",
            ),
            pad(
                b"0300abcd5e0400008e02000000007801",
                b"0300abcd5e0400008e02000000007801,Xbox,a:b0,",
            ),
            pad(b"03000000000000000000000000000000", b""),
        ];
        let expected = b"030000005e0400008e02000000000000,Pad,a:b0,";
        assert_eq!(lines(&pads), expected);
    }

    #[test]
    fn the_numbers_are_those_of_sdl() {
        let mapping = b"03000000,Pad: 2,a:b1,b:b2,x:b0,y:b3,back:b8,start:b9,leftshoulder:b4,dpup:h0.1,dpdown:+a7,\
            dpup:-a7,leftx:a0,lefty:a1~,-rightx:-a3,+rightx:b12,lefttrigger:a2,righttrigger:b7,platform:Windows,";
        for (kind, id, value, expected) in [
            (Kind::Button, 1, 1, Some((Kind::Button, 0, 1))),
            (Kind::Button, 9, 1, Some((Kind::Button, 6, 1))),
            (Kind::Button, 7, 1, Some((Kind::Axis, 5, 1))),
            (Kind::Button, 12, 1, Some((Kind::Axis, 2, 1))),
            (Kind::Button, 20, 1, None),
            (Kind::Hat, 0, 1, Some((Kind::Button, 11, 1))),
            (Kind::Hat, 0, 2, None),
            (Kind::Axis, 7, 1, Some((Kind::Button, 12, 1))),
            (Kind::Axis, 7, -1, Some((Kind::Button, 11, 1))),
            (Kind::Axis, 0, -1, Some((Kind::Axis, 0, -1))),
            (Kind::Axis, 1, -1, Some((Kind::Axis, 1, 1))),
            (Kind::Axis, 3, -1, Some((Kind::Axis, 2, -1))),
            (Kind::Axis, 3, 1, None),
            (Kind::Axis, 2, -1, Some((Kind::Axis, 4, 1))),
            (Kind::Key, 1, 1, None),
        ] {
            let input = Input {
                name: b"a",
                kind,
                id,
                value,
            };
            let found = controls(mapping, &[input]);
            let found = found
                .first()
                .map(|input| (input.kind, input.id, input.value));
            assert_eq!(found, expected, "{input:?}");
        }
    }
}
