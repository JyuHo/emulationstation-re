//! What ES shows about the controllers, and the guns.

use super::{choice, group, switch, tr, After, Choice, Kind, Label, Need, Row, Store, Unknown};

const ACTIVITY: &str = "ShowControllerActivity";

pub const DISPLAY: &[Row] = &[
    group(tr("DISPLAY OPTIONS")),
    switch(
        tr("SHOW CONTROLLER NOTIFICATIONS"),
        "ShowControllerNotifications",
    ),
    switch(tr("SHOW CONTROLLER ACTIVITY"), ACTIVITY).reopening(),
    switch(tr("SHOW CONTROLLER BATTERY LEVEL"), "ShowControllerBattery")
        .needs(&[Need::On(ACTIVITY)]),
    switch(tr("SHOW GUN NOTIFICATIONS"), "ShowGunsNotifications"),
    switch(tr("DRAW GUN CROSSHAIR"), "DrawGunCrosshair"),
];

const fn list(label: Label, key: &'static str, choices: &'static [Choice]) -> Row {
    Row::new(
        Kind::List(choices, Unknown::First),
        label,
        Store::System,
        key,
    )
}

const AUTO: Choice = choice(tr("AUTO"), "auto");

/// The gun looks for the border that ES draws around the picture.
pub const SINDEN_GUN: &[Row] = &[
    list(
        tr("BORDER SIZE"),
        "controllers.guns.borderssize",
        &[
            AUTO,
            choice(tr("THIN"), "thin"),
            choice(tr("MEDIUM"), "medium"),
            choice(tr("BIG"), "big"),
        ],
    ),
    list(
        tr("BORDER MODE"),
        "controllers.guns.bordersmode",
        &[
            AUTO,
            choice(tr("NORMAL"), "normal"),
            choice(tr("IN GAME ONLY"), "gameonly"),
            choice(tr("HIDDEN"), "hidden"),
        ],
    ),
    list(
        tr("BORDER COLOR"),
        "controllers.guns.borderscolor",
        &[
            AUTO,
            choice(tr("WHITE"), "white"),
            choice(tr("RED"), "red"),
            choice(tr("GREEN"), "green"),
            choice(tr("BLUE"), "blue"),
        ],
    ),
];

pub const WIIMOTE_GUN: &[Row] = &[list(
    tr("MODE"),
    "controllers.wiimote.mode",
    &[
        AUTO,
        choice(tr("GUN"), "gun"),
        choice(tr("JOYSTICK"), "joystick"),
    ],
)
.then(After::Wiimotes)];

/// The mouse of the Steam Deck can be a gun, held with one hand or the other.
pub const STEAM_DECK_GUN: &[Row] = &[
    list(
        tr("MODE"),
        "controllers.steamdeckmouse.gun",
        &[AUTO, choice(tr("MOUSE ONLY"), "0"), choice(tr("GUN"), "1")],
    )
    .then(After::SteamDeckGuns),
    list(
        tr("HAND"),
        "controllers.steamdeckmouse.hand",
        &[
            AUTO,
            choice(tr("LEFT"), "left"),
            choice(tr("RIGHT"), "right"),
        ],
    )
    .then(After::SteamDeckGuns),
];
