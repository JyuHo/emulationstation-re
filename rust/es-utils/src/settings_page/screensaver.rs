//! The screensaver: its delay and its type, then the options of the type.

use super::{choice, group, list, raw, slider, switch, tr};
use super::{After, Choice, Kind, Label, Need, Row, Store};

const DIM: Choice = choice(tr("dim"), "dim");
const BLACK: Choice = choice(tr("black"), "black");
const VIDEOS: Choice = choice(tr("random video"), "random video");
const PICTURES: Choice = choice(tr("slideshow"), "slideshow");
const SUSPEND: Choice = choice(tr("suspend"), "suspend");

const fn kind(choices: &'static [Choice]) -> Row {
    list(tr("SCREENSAVER TYPE"), "ScreenSaverBehavior", choices)
        .then(After::Delays)
        .reopening()
}

pub const ROWS: &[Row] = &[
    group(tr("SETTINGS")),
    slider(
        tr("START SCREENSAVER AFTER"),
        "ScreenSaverTime",
        [0.0, 120.0, 1.0],
        "m",
    )
    .times(60_000)
    .then(After::Delays),
    kind(&[DIM, BLACK, VIDEOS, PICTURES, SUSPEND]).needs(&[Need::SuspendScript]),
    kind(&[DIM, BLACK, VIDEOS, PICTURES]).needs(&[Need::NoSuspendScript]),
    switch(tr("STOP MUSIC ON SCREENSAVER"), "StopMusicOnScreenSaver")
        .needs(&[Need::On("audio.bgmusic")]),
];

const DATE_TIME: Row = switch(tr("SHOW DATE TIME"), "ScreenSaverDateTime").reopening();
const DATE: Row = list(
    tr("DATE FORMAT"),
    "ScreenSaverDateFormat",
    &[
        choice(raw("%Y-%m-%d"), "%Y-%m-%d"),
        choice(raw("%d-%m-%Y"), "%d-%m-%Y"),
        choice(raw("%A, %B %d"), "%A, %B %d"),
        choice(raw("%b %d, %Y"), "%b %d, %Y"),
    ],
)
.needs(&[Need::On("ScreenSaverDateTime")]);
const TIME: Row = list(
    tr("TIME FORMAT"),
    "ScreenSaverTimeFormat",
    &[
        choice(raw("%H:%M:%S"), "%H:%M:%S"),
        choice(raw("%I:%M %p"), "%I:%M %p"),
        choice(raw("%p %I:%M"), "%p %I:%M"),
    ],
)
.needs(&[Need::On("ScreenSaverDateTime")]);

const MARQUEE: Row = switch(tr("USE MARQUEE AS GAME INFO"), "ScreenSaverMarquee");
const DECORATIONS: Row = list(
    tr("DECORATION SET USED"),
    "ScreenSaverDecorations",
    &[
        choice(tr("none"), "none"),
        choice(tr("systems"), "systems"),
        choice(tr("random"), "random"),
    ],
)
.needs(&[Need::DecorationsScript]);
const CONTROLS: Row = switch(tr("SCREENSAVER CONTROLS"), "ScreenSaverControls");

const fn text(kind: Kind, label: Label, key: &'static str) -> Row {
    Row::new(kind, label, Store::Text, key)
}

const OWN_VIDEOS: &str = "SlideshowScreenSaverCustomVideoSource";

pub const VIDEO: &[Row] = &[
    group(tr("RANDOM VIDEO SCREENSAVER SETTINGS")),
    slider(
        tr("VIDEO DURATION (SECS)"),
        "ScreenSaverSwapVideoTimeout",
        [10.0, 1000.0, 1.0],
        "s",
    )
    .times(1000)
    .then(After::Delays),
    list(
        tr("SHOW GAME INFO"),
        "ScreenSaverGameInfo",
        &[
            choice(tr("always"), "always"),
            choice(tr("start & end"), "start & end"),
            choice(tr("never"), "never"),
        ],
    ),
    DATE_TIME,
    DATE,
    TIME,
    MARQUEE.needs(&[Need::Off(OWN_VIDEOS)]),
    DECORATIONS.needs(&[Need::DecorationsScript, Need::Off(OWN_VIDEOS)]),
    switch(tr("STRETCH VIDEOS"), "StretchVideoOnScreenSaver"),
    switch(tr("MUTE VIDEO AUDIO"), "ScreenSaverVideoMute"),
    CONTROLS,
    switch(tr("USE CUSTOM VIDEOS"), OWN_VIDEOS).reopening(),
    text(
        Kind::Folder,
        tr("CUSTOM VIDEO DIRECTORY"),
        "SlideshowScreenSaverVideoDir",
    )
    .needs(&[Need::On(OWN_VIDEOS)]),
    switch(
        tr("USE VIDEOS IN SUBFOLDERS OF CUSTOM DIRECTORY"),
        "SlideshowScreenSaverVideoRecurse",
    )
    .needs(&[Need::On(OWN_VIDEOS)]),
    text(
        Kind::Typed,
        tr("CUSTOM VIDEO FILE EXTENSIONS"),
        "SlideshowScreenSaverVideoFilter",
    )
    .needs(&[Need::On(OWN_VIDEOS)]),
];

const OWN_IMAGES: &str = "SlideshowScreenSaverCustomImageSource";

pub const SLIDESHOW: &[Row] = &[
    group(tr("SLIDESHOW SCREENSAVER SETTINGS")),
    slider(
        tr("IMAGE DURATION (SECS)"),
        "ScreenSaverSwapImageTimeout",
        [1.0, 60.0, 1.0],
        "s",
    )
    .times(1000)
    .then(After::Delays),
    switch(tr("SHOW GAME INFO"), "SlideshowScreenSaverGameName"),
    DATE_TIME,
    DATE,
    TIME,
    MARQUEE,
    DECORATIONS,
    switch(tr("STRETCH IMAGES"), "SlideshowScreenSaverStretch"),
    CONTROLS,
    switch(tr("USE CUSTOM IMAGES"), OWN_IMAGES).reopening(),
    text(
        Kind::Folder,
        tr("CUSTOM IMAGE DIRECTORY"),
        "SlideshowScreenSaverImageDir",
    )
    .needs(&[Need::On(OWN_IMAGES)]),
    switch(
        tr("USE IMAGES IN SUBFOLDERS OF CUSTOM DIRECTORY"),
        "SlideshowScreenSaverRecurse",
    )
    .needs(&[Need::On(OWN_IMAGES)]),
    text(
        Kind::Typed,
        tr("CUSTOM IMAGE FILE EXTENSIONS"),
        "SlideshowScreenSaverImageFilter",
    )
    .needs(&[Need::On(OWN_IMAGES)]),
];
