//! `RetroAchievements` and `NetPlay`: the account, then the options.

use super::{entry, group, own, switch, tr, Action, Kind, Label, Row, Store};

const fn achievement(label: Label, key: &'static str) -> Row {
    Row::new(Kind::Switch, label, Store::SystemBool, key)
}

const INDEXES: Row = group(tr("GAME INDEXES"));
const INDEX: Row = entry(tr("INDEX GAMES"), Action::IndexGames);
const INDEX_AT_START: Label = tr("INDEX NEW GAMES AT STARTUP");

pub const ACHIEVEMENTS: &[Row] = &[
    group(tr("SETTINGS")),
    own(Action::AccountState),
    own(Action::AccountName),
    own(Action::AccountPassword),
    own(Action::AccountKey),
    group(tr("OPTIONS")),
    achievement(tr("HARDCORE MODE"), "global.retroachievements.hardcore").about(tr(
        "Disable loading states, rewind and cheats for more points.",
    )),
    achievement(tr("LEADERBOARDS"), "global.retroachievements.leaderboards").about(tr(
        "Compete in high-score and best time leaderboards (requires hardcore).",
    )),
    achievement(tr("VERBOSE MODE"), "global.retroachievements.verbose").about(tr(
        "Show achievement progression on game launch and other notifications.",
    )),
    achievement(tr("RICH PRESENCE"), "global.retroachievements.richpresence"),
    achievement(tr("ENCORE MODE"), "global.retroachievements.encore")
        .about(tr("Unlocked achievements can be earned again.")),
    achievement(
        tr("AUTOMATIC SCREENSHOT"),
        "global.retroachievements.screenshot",
    )
    .about(tr(
        "Automatically take a screenshot when an achievement is earned.",
    )),
    achievement(
        tr("CHALLENGE INDICATORS"),
        "global.retroachievements.challenge_indicators",
    )
    .about(tr(
        "Shows icons in the bottom right corner when eligible achievements can be earned.",
    )),
    achievement(
        tr("UNOFFICIAL ACHIEVEMENTS"),
        "global.retroachievements.unofficial",
    )
    .about(tr("Enable unlocking of unofficial achievements.")),
    own(Action::UnlockSound),
    switch(
        tr("SHOW RETROACHIEVEMENTS ENTRY IN MAIN MENU"),
        "RetroachievementsMenuitem",
    )
    .about(tr(
        "View your RetroAchievements stats right from the main menu!",
    )),
    INDEXES,
    switch(INDEX_AT_START, "CheevosCheckIndexesAtStart"),
    INDEX,
];

pub const NETPLAY: &[Row] = &[
    group(tr("SETTINGS")),
    own(Action::AccountState),
    own(Action::AccountName),
    group(tr("OPTIONS")),
    own(Action::NetplayPort),
    own(Action::RelayServer),
    switch(
        tr("AUTOMATICALLY CREATE LOBBY"),
        "NetPlayAutomaticallyCreateLobby",
    )
    .about(tr(
        "Automatically creates a Netplay lobby when starting a game.",
    )),
    switch(
        tr("SHOW RELAY SERVER GAMES ONLY"),
        "NetPlayShowOnlyRelayServerGames",
    )
    .about(tr(
        "Relay server games have a higher chance of successful entry.",
    )),
    switch(tr("SHOW UNAVAILABLE GAMES"), "NetPlayShowMissingGames")
        .about(tr("Show rooms for games not present on this machine.")),
    INDEXES,
    switch(INDEX_AT_START, "NetPlayCheckIndexesAtStart"),
    INDEX,
];
