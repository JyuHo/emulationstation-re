//! The options of the interface that are not for everyone.

use super::mark::{REBOOT, RELOAD_ALL, RELOAD_GAMES};
use super::{choice, group, list, numbers, raw, slider, switch, tr};
use super::{After, Choice, Need, Row, Store, Unknown};

pub const VIDEO: &[Row] = &[
    group(tr("VIDEO OPTIONS")),
    slider(tr("VRAM LIMIT"), "MaxVRAM", [40.0, 1000.0, 10.0], "Mb"),
    switch(tr("SHOW FRAMERATE"), "DrawFramerate").about(tr(
        "Also turns on the emulator's native FPS counter, if available.",
    )),
    switch(tr("VSYNC"), "VSync").then(After::VerticalSync),
    switch(tr("RENDER ON DEMAND"), "RenderOnDemand").about(tr(
        "Skip frames that are identical to the frame already on screen.",
    )),
    switch(tr("BLUR MENU BACKGROUND"), "MenuBackdropBlur")
        .about(tr("Apply a frosted-glass blur behind modal dialogs.")),
    switch(tr("SUBPIXEL TEXT"), "TextSubpixel").about(tr(
        "Use fractional glyph positions for smoother text motion (experimental).",
    )),
    switch(tr("VIDEO PREVIEWS"), "VideoPreviews")
        .about(tr("Play game videos in the gamelist and system views.")),
    Row {
        store: Store::SystemBool,
        ..switch(tr("ECO MODE"), "EcoMode")
    }
    .about(tr("Stop video previews and cap the interface at 30 fps."))
    .then(After::EcoMode),
    // it stops some pictures from flickering with AMD cards
    numbers(
        tr("ANTI-ALIASING (MSAA)"),
        "AntiAliasing",
        &[
            choice(tr("DISABLED"), "0"),
            choice(raw("2X"), "2"),
            choice(raw("4X"), "4"),
        ],
        Unknown::First,
    )
    .marks(REBOOT),
    numbers(
        tr("FPS LIMIT"),
        "FpsLimit",
        &[
            choice(tr("NO"), "0"),
            choice(raw("25"), "25"),
            choice(raw("30"), "30"),
            choice(raw("50"), "50"),
            choice(raw("60"), "60"),
            choice(raw("75"), "75"),
            choice(raw("90"), "90"),
            choice(raw("100"), "100"),
            choice(raw("120"), "120"),
            choice(raw("144"), "144"),
        ],
        Unknown::Nothing,
    ),
];

const SCALES: &[Choice] = &[
    choice(tr("AUTO"), ""),
    choice(raw("100%"), "1.0"),
    choice(raw("110%"), "1.1"),
    choice(raw("125%"), "1.25"),
    choice(raw("133%"), "1.31"),
    choice(raw("150%"), "1.5"),
    choice(raw("175%"), "1.75"),
    choice(raw("200%"), "2"),
    choice(raw("75%"), "0.75"),
    choice(raw("50%"), "0.5"),
];

const FORCED: &[Choice] = &[
    choice(tr("AUTO"), ""),
    choice(raw("YES"), "true"),
    choice(raw("NO"), "false"),
];

pub const DISPLAY: &[Row] = &[
    group(tr("DISPLAY SETTINGS")),
    list(tr("MENU FONT SCALE"), "MenuFontScale", SCALES).marks(REBOOT),
    list(tr("THEME FONT SCALE"), "FontScale", SCALES)
        .titled(tr("FONT SCALE"))
        .marks(REBOOT),
    list(tr("FULL SCREEN MENUS"), "FullScreenMenu", FORCED).marks(REBOOT),
    list(
        tr("FORCE SMALL SCREEN THEMING"),
        "ForceSmallScreen",
        FORCED,
    )
    .marks(REBOOT),
    group(tr("DATA MANAGEMENT")),
    switch(
        tr("IGNORE MULTI-FILE DISK CONTENT (CUE/GDI/CCD/M3U)"),
        "RemoveMultiDiskContent",
    ),
    Row {
        store: Store::NotBool,
        ..switch(tr("ENABLE GAME FILTERING"), "ForceDisableFilters")
    }
    .about(tr(
        "Whether to show or hide game filtering related settings in the view options.",
    )),
    switch(tr("SAVE METADATA ON EXIT"), "SaveGamelistsOnExit"),
    switch(tr("PARSE GAMELISTS ONLY"), "ParseGamelistOnly").about(tr(
        "Debug tool: Don't check if the ROMs actually exist. Can cause problems!",
    )),
    switch(tr("SEARCH FOR LOCAL ART"), "LocalArt").about(tr(
        "If no image is specified in the gamelist, try to find media with the same filename to use.",
    )),
];

pub const INPUT: &[Row] = &[
    group(tr("USER INTERFACE")),
    switch(tr("CAROUSEL TRANSITIONS"), "MoveCarousel"),
    // left and right in a list of games
    switch(tr("QUICK SYSTEM SELECT"), "QuickSystemSelect"),
    // R2 and L2 in a list of games
    switch(tr("QUICK JUMP LETTER"), "QuickJumpLetter"),
    switch(tr("ON-SCREEN KEYBOARD"), "UseOSK"),
    switch(
        tr("HIDE EMULATIONSTATION WHEN RUNNING A GAME"),
        "HideWindow",
    )
    .needs(&[Need::Computer]),
    Row {
        store: Store::System,
        ..list(
            tr("RETROARCH MENU DRIVER"),
            "global.retroarch.menu_driver",
            &[
                choice(tr("AUTO"), ""),
                choice(raw("rgui"), "rgui"),
                choice(raw("xmb"), "xmb"),
                choice(raw("ozone"), "ozone"),
                choice(raw("glui"), "glui"),
            ],
        )
    }
    .needs(&[Need::GameSettingsScript]),
    switch(
        tr("SWITCH CONFIRM & CANCEL BUTTONS IN EMULATIONSTATION"),
        "InvertButtons",
    )
    .about(tr("Switches the South and East buttons' functionality"))
    .then(After::Buttons)
    .marks(RELOAD_ALL),
    switch(
        tr("ACCESS GAME OPTIONS WITH NORTH BUTTON"),
        "GameOptionsAtNorth",
    )
    .about(tr(
        "Switches to short-press North for Savestates & long-press South button for Game Options",
    ))
    .marks(RELOAD_ALL),
    switch(
        tr("CONTROL EMULATIONSTATION WITH FIRST JOYSTICK ONLY"),
        "FirstJoystickOnly",
    ),
    switch(tr("RIGHT ANALOG STICK CHANGES VOLUME"), "RightStickVolume").about(tr(
        "Move the right stick up/down to raise or lower the audio volume.",
    )),
    Row {
        store: Store::Float,
        ..slider(
            tr("GUN MOVE TOLERENCE"),
            "GunMoveTolerence",
            [0.0, 10.0, 0.1],
            "%",
        )
    },
];

pub const SPEED: &[Row] = &[
    group(tr("OPTIMIZATIONS")),
    switch(tr("PRELOAD UI ELEMENTS ON BOOT"), "PreloadUI").about(tr(
        "Reduces lag when entering gamelists from the system menu, increases boot time",
    )),
    switch(tr("PRELOAD METADATA MEDIA ON BOOT"), "PreloadMedias").about(tr(
        "Reduces lag when scrolling through a fully scraped gamelist, increases boot time",
    )),
    numbers(
        tr("DIRECTORY DEPTH TO INDEX"),
        "IndexDirectoryDepth",
        &[
            choice(tr("UNLIMITED"), "0"),
            choice(raw("1"), "1"),
            choice(raw("2"), "2"),
            choice(raw("3"), "3"),
            choice(raw("4"), "4"),
            choice(raw("5"), "5"),
            choice(raw("6"), "6"),
            choice(raw("7"), "7"),
            choice(raw("8"), "8"),
            choice(raw("9"), "9"),
            choice(raw("10"), "10"),
        ],
        Unknown::Added,
    )
    .about(tr(
        "Maximum depth scanned inside each ROM folder, to ignore subfolders with many files.",
    ))
    .marks(RELOAD_GAMES),
    switch(tr("THREADED LOADING"), "ThreadedLoading"),
    switch(tr("ASYNC IMAGE LOADING"), "AsyncImages"),
    switch(tr("OPTIMIZE IMAGES VRAM USE"), "OptimizeVRAM"),
    switch(tr("OPTIMIZE VIDEO VRAM USAGE"), "OptimizeVideo"),
    switch(tr("USE FILESYSTEM CACHE"), "UseFileCache").then(After::FileCache),
];
