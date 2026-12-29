//! What ES shows about the controllers, and the guns.

use super::{
    choice, group, switch, tr, After, Choice, Kind, Label, Need, Part, Row, Store, Unknown,
};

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
    group(tr("MOTION CONTROLS")),
    switch(tr("TILT NAVIGATION"), "TiltNavigation").reopening(),
    setting_list(
        tr("TILT NAVIGATION SENSITIVITY"),
        "TiltNavigationSensitivity",
        &[
            choice(tr("LOW"), "low"),
            choice(tr("NORMAL"), "normal"),
            choice(tr("HIGH"), "high"),
        ],
    )
    .needs(&[Need::On("TiltNavigation")]),
    setting_list(
        tr("TILT NAVIGATION SPEED"),
        "TiltNavigationSpeed",
        &[
            choice(tr("SLOW"), "slow"),
            choice(tr("NORMAL"), "normal"),
            choice(tr("FAST"), "fast"),
        ],
    )
    .needs(&[Need::On("TiltNavigation")]),
];

const fn list(label: Label, key: &'static str, choices: &'static [Choice]) -> Row {
    Row::new(
        Kind::List(choices, Unknown::First),
        label,
        Store::System,
        key,
    )
}

const fn setting_list(label: Label, key: &'static str, choices: &'static [Choice]) -> Row {
    Row::new(Kind::List(choices, Unknown::First), label, Store::Text, key)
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

/// A light gun that is plugged in.
#[derive(Clone, Copy, Debug)]
pub struct Gun<'a> {
    pub name: &'a [u8],
    /// It looks for the border around the picture.
    pub has_border: bool,
}

/// The pages of the guns that can be used, with the names of their entries. The remote of a Wii is a pad until it is
/// used as a gun, and a Steam Deck has a mouse that can become one.
pub fn gun_pages(guns: &[Gun], pads: &[&[u8]], mice: &[&[u8]]) -> Vec<(Part, Label)> {
    let has = |name: &[u8]| guns.iter().any(|gun| gun.name == name);
    let pages = [
        (
            guns.iter().any(|gun| gun.has_border),
            Part::SindenGun,
            tr("SINDEN GUN SETTINGS"),
        ),
        (
            has(b"Wii Gun calibrated") || pads.contains(&&b"Nintendo Wii Remote"[..]),
            Part::WiimoteGun,
            tr("WIIMOTE GUN SETTINGS"),
        ),
        (
            has(b"Steam Gun") || mice.contains(&&b"Steam Mouse"[..]),
            Part::SteamDeckGun,
            tr("STEAMDECK MOUSE/GUN SETTINGS"),
        ),
    ];
    let pages = pages.into_iter().filter(|page| page.0);
    pages.map(|(_, part, label)| (part, label)).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn guns() {
        let parts = |guns: &[Gun], pads: &[&[u8]], mice: &[&[u8]]| {
            let pages = gun_pages(guns, pads, mice).into_iter();
            pages.map(|(part, _)| part).collect::<Vec<_>>()
        };
        let gun = |name, has_border| Gun { name, has_border };
        assert!(parts(&[gun(b"Gun", false)], &[b"Xbox"], &[b"Mouse"]).is_empty());
        let sinden = [gun(b"Wii Gun calibrated", true)];
        assert_eq!(
            parts(&sinden, &[], &[]),
            [Part::SindenGun, Part::WiimoteGun]
        );
        assert_eq!(
            parts(&[], &[b"Nintendo Wii Remote"], &[]),
            [Part::WiimoteGun]
        );
        assert_eq!(
            parts(&[gun(b"Steam Gun", false)], &[], &[]),
            [Part::SteamDeckGun]
        );
        assert_eq!(parts(&[], &[], &[b"Steam Mouse"]), [Part::SteamDeckGun]);
    }
}
