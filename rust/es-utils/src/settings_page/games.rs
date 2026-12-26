//! What is asked before a game starts.

use super::{choice, entry, group, list, switch, tr, Action, Choice, Kind, Need, Row, Store};

pub const BIOS: &[Row] = &[
    group(tr("BIOS SETTINGS")).needs(&[Need::BiosScript]),
    entry(tr("MISSING BIOS CHECK"), Action::MissingBios).needs(&[Need::BiosScript]),
    switch(
        tr("CHECK BIOS FILES BEFORE RUNNING A GAME"),
        "CheckBiosesAtLaunch",
    )
    .needs(&[Need::BiosScript]),
];

pub const SAVESTATES: &[Row] = &[
    group(tr("SAVESTATES")),
    Row::new(
        Kind::TextSwitch("1", ""),
        tr("AUTO SAVE/LOAD"),
        Store::System,
        "global.autosave",
    )
    .about(tr(
        "Load latest savestate on game launch and save state when exiting game.",
    )),
    Row {
        store: Store::System,
        ..list(
            tr("INCREMENTAL SAVESTATES"),
            "global.incrementalsavestates",
            &[
                // not "1", that is "yes" as "auto" is
                Choice {
                    description: tr("Never overwrite old savestates, always make new ones."),
                    ..choice(tr("INCREMENT PER SAVE"), "")
                },
                Choice {
                    description: tr("Increment slot on a new game."),
                    ..choice(tr("INCREMENT SLOT"), "0")
                },
                Choice {
                    description: tr("Use current slot on a new game."),
                    ..choice(tr("DO NOT INCREMENT"), "2")
                },
            ],
        )
    },
    Row {
        store: Store::System,
        ..list(
            tr("SHOW SAVESTATE MANAGER"),
            "global.savestates",
            &[
                choice(tr("NO"), "auto"),
                choice(tr("ALWAYS"), "1"),
                choice(tr("IF NOT EMPTY"), "2"),
            ],
        )
    }
    .about(tr("Display savestate manager before launching a game.")),
];
