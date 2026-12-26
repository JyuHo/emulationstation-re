//! The order of the systems and of the collections, and what they show.

use super::{choice, group, list, mark, own, raw, switch, tr, Action, After, Choice, Need, Row};

const NO_ORDER: Choice = choice(tr("NO"), "");
const BY_NAME: Choice = choice(tr("ALPHABETICALLY"), "alpha");

const fn order(choices: &'static [Choice]) -> Row {
    list(tr("SORT SYSTEMS"), "SortSystems", choices)
        .titled(tr("SORT COLLECTIONS AND SYSTEMS"))
        .marks(mark::RELOAD_ALL)
}

pub const ROWS: &[Row] = &[
    group(tr("OPTIONS")),
    order(&[NO_ORDER, BY_NAME]).needs(&[Need::NoManufacturers]),
    order(&[
        NO_ORDER,
        BY_NAME,
        choice(tr("BY MANUFACTURER"), "manufacturer"),
        choice(tr("BY HARDWARE TYPE THEN ALPHABETICALLY"), "hardware"),
        choice(tr("BY HARDWARE TYPE THEN YEAR"), "hardware-year"),
        choice(tr("BY MANUFACTURER AND TYPE"), "subgroup"),
        choice(tr("BY RELEASE YEAR"), "releaseDate"),
    ])
    .needs(&[Need::Manufacturers]),
    own(Action::StartSystem),
    switch(tr("START ON GAMELIST"), "StartupOnGameList"),
    list(
        tr("GROUP CUSTOM COLLECTIONS"),
        "UseCustomCollectionsSystemEx",
        &[
            choice(tr("UNTHEMED"), ""),
            choice(raw("NEVER"), "false"),
            choice(raw("ALWAYS"), "true"),
        ],
    )
    .marks(mark::RELOAD_ALL),
    switch(tr("SHOW SYSTEM NAME IN COLLECTIONS"), "CollectionShowSystemInfo")
        .then(After::Names)
        .marks(mark::RELOAD_ALL),
    switch(tr("SHOW GAMES OF HIDDEN SYSTEMS IN COLLECTIONS"), "HiddenSystemsShowGames")
        .then(After::Names)
        .marks(mark::RELOAD_SYSTEMS),
    switch(tr("SHOW EMPTY SYSTEMS"), "LoadEmptySystems").marks(mark::RELOAD_SYSTEMS),
    switch(tr("DON'T SHOW GROUPS WITH ONLY ONE SYSTEM"), "HideUniqueGroups")
        .marks(mark::RELOAD_SYSTEMS),
    switch(tr("GROUP GAME CLONES/VERSIONS"), "GroupCloneGames")
        .about(tr("Show single entry for games with clones / multiple versions"))
        .marks(mark::RELOAD_ALL),
    switch(tr("ASK WHICH VERSION TO LAUNCH"), "ShowVersionSelectorOnLaunch").about(tr(
        "Show the list of versions when launching a grouped game. When off, the default version chosen in the game options is launched.",
    )),
];
