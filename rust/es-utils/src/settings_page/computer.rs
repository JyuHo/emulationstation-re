//! The updates, the network and the computer: most of the rows are made by C++, that asks the computer for their values.

use super::{entry, group, own, switch, tr, Action, Need, Row};

pub const UPDATES: &[Row] = &[
    group(tr("EMULATIONSTATION")),
    own(Action::UpdateChannel),
    switch(tr("CHECK FOR UPDATES AT STARTUP"), "CheckUpdatesAtStartup").about(tr(
        "Shows a notification in the top right corner when a new version is available.",
    )),
    group(tr("DOWNLOADS")),
    entry(tr("THEMES"), Action::Themes).needs(&[Need::ThemesScript]),
    // The bezels of the games of the player
    entry(tr("THE BEZEL PROJECT"), Action::Bezels),
];

pub const NETWORK: &[Row] = &[
    group(tr("INFORMATION")),
    own(Action::NetworkState),
    switch(tr("SHOW NETWORK INDICATOR"), "ShowNetworkIndicator"),
    group(tr("SETTINGS")),
    own(Action::HostName),
    own(Action::Wifi),
];

const NO_GAME_PAGE: &[Need] = &[Need::NoGameSettingsScript, Need::BiosScript];

pub const SYSTEM: &[Row] = &[
    group(tr("SYSTEM")),
    entry(tr("INFORMATION"), Action::Information),
    // Where the games, the saves... are
    entry(tr("FOLDERS"), Action::Folders).needs(&[Need::FullInterface]),
    own(Action::Language),
    own(Action::Keyboard),
    own(Action::TimeZone),
    // 14:42 or 2:42 pm
    switch(tr("SHOW CLOCK IN 12-HOUR FORMAT"), "ClockMode12"),
    own(Action::PowerSaver),
    own(Action::InterfaceMode),
    own(Action::Brightness),
    own(Action::AudioOutput),
    entry(tr("MISSING BIOS CHECK"), Action::MissingBios).needs(NO_GAME_PAGE),
    switch(
        tr("CHECK BIOS FILES BEFORE RUNNING A GAME"),
        "CheckBiosesAtLaunch",
    )
    .needs(NO_GAME_PAGE),
    group(tr("ADVANCED")).needs(&[Need::FullInterface]),
    entry(tr("FRONTEND DEVELOPER OPTIONS"), Action::Developer).needs(&[Need::FullInterface]),
];
