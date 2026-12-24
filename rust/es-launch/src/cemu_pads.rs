// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.cemu), Copyright (c) 2026 The Batocera Team.

//! The pads of Cemu, that reads them with SDL: a file for each player.

use crate::launch::{Launch, Pad};
use es_utils::xml_tree::Tree;

/// The numbers of the buttons, for the controller of the console and for SDL
type Buttons = &'static [(i32, i32)];

const GAMEPAD: Buttons = &[
    (1, 1),
    (2, 0),
    (3, 3),
    (4, 2),
    (5, 9),
    (6, 10),
    (7, 42),
    (8, 43),
    (9, 6),
    (10, 4),
    (11, 11),
    (12, 12),
    (13, 13),
    (14, 14),
    (15, 7),
    (16, 8),
    (17, 45),
    (18, 39),
    (19, 44),
    (20, 38),
    (21, 47),
    (22, 41),
    (23, 46),
    (24, 40),
    (25, 7),
];

const PRO: Buttons = &[
    (1, 1),
    (2, 0),
    (3, 3),
    (4, 2),
    (5, 9),
    (6, 10),
    (7, 42),
    (8, 43),
    (9, 6),
    (10, 4),
    (12, 11),
    (13, 12),
    (14, 13),
    (15, 14),
    (16, 7),
    (17, 8),
    (18, 45),
    (19, 39),
    (20, 44),
    (21, 38),
    (22, 47),
    (23, 41),
    (24, 46),
    (25, 40),
];

const CLASSIC: Buttons = &[
    (1, 13),
    (2, 12),
    (3, 15),
    (4, 14),
    (5, 8),
    (6, 9),
    (7, 42),
    (8, 43),
    (9, 4),
    (10, 5),
    (12, 0),
    (13, 1),
    (14, 2),
    (15, 3),
    (16, 39),
    (17, 45),
    (18, 44),
    (19, 38),
    (20, 41),
    (21, 47),
    (22, 46),
    (23, 40),
];

const WIIMOTE: Buttons = &[
    (1, 0),
    (2, 43),
    (3, 2),
    (4, 1),
    (5, 42),
    (6, 9),
    (7, 6),
    (8, 4),
    (9, 11),
    (10, 12),
    (11, 13),
    (12, 14),
    (13, 45),
    (14, 39),
    (15, 44),
    (16, 38),
];

/// The controller of a player: the one with a screen for the first, unless the player chose something else
fn controller(launch: &Launch, is_first: bool) -> (&'static str, Buttons) {
    let combination = launch.settings.text("cemu_controller_combination", "0");
    match combination {
        b"2" => ("Wii U Pro Controller", PRO),
        b"3" => ("Wiimote", WIIMOTE),
        b"4" => ("Wii U Classic Controller", CLASSIC),
        _ if is_first => ("Wii U GamePad", GAMEPAD),
        b"1" => ("Wiimote", WIIMOTE),
        _ => ("Wii U Pro Controller", PRO),
    }
}

pub fn profile(launch: &Launch, pad: &Pad, is_first: bool) -> Tree {
    fn add(tree: &mut Tree, parent: u32, name: &str, text: impl AsRef<[u8]>) {
        let node = tree.append(parent, name.as_bytes());
        tree.set_text(node, text.as_ref());
    }
    let (name, buttons) = controller(launch, is_first);
    // the pads that are the same have a number, in the order of SDL
    let others = launch.pads.iter();
    let same = others.filter(|other| other.guid == pad.guid && other.index < pad.index);
    let id = [format!("{}_", same.count()).as_bytes(), pad.guid].concat();

    let tree = &mut Tree::default();
    let root = tree.append(0, b"emulated_controller");
    add(tree, root, "type", name);
    let node = tree.append(root, b"controller");
    add(tree, node, "api", "SDLController");
    add(tree, node, "uuid", id);
    add(tree, node, "display_name", pad.name);
    add(
        tree,
        node,
        "rumble",
        launch.settings.text("cemu_rumble", "0"),
    );
    for name in ["axis", "rotation", "trigger"] {
        let analog = tree.append(node, name.as_bytes());
        add(tree, analog, "deadzone", "0.25");
        add(tree, analog, "range", "1");
    }
    let mappings = tree.append(node, b"mappings");
    for (button, sdl) in buttons {
        let entry = tree.append(mappings, b"entry");
        add(tree, entry, "mapping", button.to_string());
        add(tree, entry, "button", sdl.to_string());
    }
    std::mem::take(tree)
}
