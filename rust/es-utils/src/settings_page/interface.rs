//! How ES shows the games.

use super::mark::{RELOAD_ALL, RELOAD_COLLECTIONS};
use super::{choice, entry, group, list, switch, tr, Action, After, Need, Row, Store};

const fn reloading(row: Row) -> Row {
    row.marks(RELOAD_ALL)
}

pub const ROWS: &[Row] = &[
    group(tr("DISPLAY OPTIONS")),
    entry(tr("SCREENSAVER SETTINGS"), Action::Screensaver),
    list(
        tr("LIST TRANSITION"),
        "TransitionStyle",
        &[
            choice(tr("auto"), "auto"),
            choice(tr("fade"), "fade"),
            choice(tr("slide"), "slide"),
            choice(tr("fade & slide"), "fade & slide"),
            choice(tr("instant"), "instant"),
        ],
    ),
    list(
        tr("GAME LAUNCH TRANSITION"),
        "GameTransitionStyle",
        &[
            choice(tr("auto"), "auto"),
            choice(tr("fade"), "fade"),
            choice(tr("fast fade"), "fast fade"),
            choice(tr("slide"), "slide"),
            choice(tr("fast slide"), "fast slide"),
            choice(tr("instant"), "instant"),
        ],
    ),
    Row {
        store: Store::SystemBool,
        ..switch(tr("GAME MEDIAS DURING FAST SCROLLING"), "ScrollLoadMedias")
    },
    switch(tr("SHOW CLOCK"), "DrawClock"),
    reloading(switch(tr("ON-SCREEN HELP"), "ShowHelpPrompts")),
    list(
        tr("SHOW BATTERY STATUS"),
        "ShowBattery",
        &[
            choice(tr("NO"), ""),
            choice(tr("ICON"), "icon"),
            choice(tr("ICON AND TEXT"), "text"),
        ],
    )
    .needs(&[Need::Battery]),
    group(tr("GAMELIST OPTIONS")),
    reloading(switch(tr("SHOW FAVORITES ON TOP"), "FavoritesFirst")),
    reloading(switch(tr("SHOW HIDDEN FILES"), "ShowHiddenFiles")),
    reloading(list(
        tr("SHOW FOLDERS"),
        "FolderViewMode",
        &[
            choice(tr("always"), "always"),
            choice(tr("never"), "never"),
            choice(tr("having multiple games"), "having multiple games"),
        ],
    )),
    reloading(switch(tr("SHOW FOLDERS FIRST"), "ShowFoldersFirst")),
    reloading(switch(tr("SHOW '..' PARENT FOLDER"), "ShowParentFolder")),
    switch(tr("SHOW FILENAMES INSTEAD"), "ShowFilenames")
        .then(After::Names)
        .marks(RELOAD_ALL | RELOAD_COLLECTIONS),
    reloading(switch(
        tr("IGNORE LEADING ARTICLES WHEN SORTING"),
        "IgnoreLeadingArticles",
    ))
    .about(tr("Ignore 'The' and 'A' if at the start.")),
    group(tr("ICONS")),
    reloading(list(
        tr("SHOW TAGS ICONS"),
        "ShowTags",
        &[
            choice(tr("BEFORE NAME"), "auto"),
            choice(tr("AFTER NAME"), "1"),
            choice(tr("NO"), "2"),
        ],
    )),
    reloading(list(
        tr("SHOW REGION FLAG"),
        "ShowFlags",
        &[
            choice(tr("NO"), "auto"),
            choice(tr("BEFORE NAME"), "1"),
            choice(tr("AFTER NAME"), "2"),
        ],
    )),
    reloading(switch(tr("SHOW SAVESTATE ICON"), "ShowSaveStates")),
    reloading(switch(tr("SHOW MANUAL ICON"), "ShowManualIcon")),
    reloading(switch(
        tr("SHOW MULTIPLE VERSIONS ICON"),
        "ShowVersionsIcon",
    )),
    reloading(switch(tr("SHOW RETROACHIEVEMENTS ICON"), "ShowCheevosIcon")),
    reloading(switch(tr("SHOW GUN ICON"), "ShowGunIconOnGames")),
    reloading(switch(tr("SHOW WHEEL ICON"), "ShowWheelIconOnGames")),
    reloading(switch(
        tr("SHOW TRACKBALL ICON"),
        "ShowTrackballIconOnGames",
    )),
    reloading(switch(tr("SHOW SPINNER ICON"), "ShowSpinnerIconOnGames")),
];
