// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch, Copyright (c) 2026 The Batocera Team.

//! The pads of Sony, that some emulators can use in a better way than the others.

use crate::gamepad::guid_without_crc;

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    DualShock3,
    DualShock4,
    DualSense,
}

use Kind::{DualSense, DualShock3, DualShock4};

const PADS: [(&[u8], Kind); 14] = [
    (b"030000004c0500006802000011010000", DualShock3),
    (b"030000004c0500006802000011810000", DualShock3),
    (b"050000004c0500006802000000800000", DualShock3),
    (b"050000004c0500006802000000000000", DualShock3),
    (b"030000004c050000c405000011810000", DualShock4),
    (b"050000004c050000c405000000810000", DualShock4),
    (b"030000004c050000cc09000011010000", DualShock4),
    (b"050000004c050000cc09000000010000", DualShock4),
    (b"030000004c050000cc09000011810000", DualShock4),
    (b"050000004c050000cc09000000810000", DualShock4),
    (b"030000004c050000a00b000011010000", DualShock4),
    (b"030000004c050000a00b000011810000", DualShock4),
    (b"030000004c050000e60c000011810000", DualSense),
    (b"050000004c050000e60c000000810000", DualSense),
];

pub fn kind(guid: &[u8]) -> Option<Kind> {
    let guid = guid_without_crc(guid);
    let mut pads = PADS.iter();
    pads.find(|(known, _)| *known == guid)
        .map(|(_, kind)| *kind)
}
