//! What the emulators do: for all the systems, for a system, or for a game. The names of the features are the ones of
//! `es_features.cfg`.

use super::{
    choice, entry, group, own, raw, tr, Action, Choice, Kind, Label, Need, Row, Store, Unknown,
};

/// The value is kept under the name of the page.
const fn list(label: Label, key: &'static str, choices: &'static [Choice]) -> Row {
    Row::new(Kind::List(choices, Unknown::First), label, Store::Page, key)
}

const AUTO: Choice = choice(tr("AUTO"), "auto");
const AUTO_ON_OFF: &[Choice] = &[AUTO, choice(tr("ON"), "1"), choice(tr("OFF"), "0")];

/// AUTO is between the numbers and the names.
const RATIO: Row = Row::new(
    Kind::List(RATIOS, Unknown::Auto),
    tr("GAME ASPECT RATIO"),
    Store::Page,
    "ratio",
)
.about(tr("Force the game to render in this aspect ratio."));
const SMOOTH: Row = list(
    tr("SMOOTH GAMES (BILINEAR FILTERING)"),
    "smooth",
    AUTO_ON_OFF,
);
const REWIND: Row = list(tr("REWIND"), "rewind", AUTO_ON_OFF);
const WHOLE_SCALE: Row = list(
    tr("INTEGER SCALING (PIXEL PERFECT)"),
    "integerscale",
    AUTO_ON_OFF,
);
const LATENCY_PAGE: Row = entry(tr("LATENCY REDUCTION"), Action::Latency);

pub const DEFAULTS: &[Row] = &[
    group(tr("DEFAULT GLOBAL SETTINGS")),
    RATIO.needs(&[Need::NotGlobal("ratio")]),
    own(Action::VideoMode).needs(&[Need::ResolutionScript, Need::NotGlobal("videomode")]),
    SMOOTH.needs(&[Need::NotGlobal("smooth")]),
    REWIND
        .about(tr(
            "Store past states to rewind to in realtime, if the core supports it.",
        ))
        .needs(&[Need::NotGlobal("rewind")]),
    WHOLE_SCALE.needs(&[Need::NotGlobal("integerscale")]),
    own(Action::Shaders).needs(&[Need::NotGlobal("shaderset")]),
    own(Action::VideoFilters).needs(&[Need::NotGlobal("videofilters")]),
    own(Action::Decorations).needs(&[Need::DecorationsScript, Need::NotGlobal("bezel")]),
    LATENCY_PAGE.needs(&[Need::NotGlobal("runahead")]),
    entry(tr("AI GAME TRANSLATION"), Action::Translation)
        .needs(&[Need::NotGlobal("ai_service_enabled")]),
];

pub const CONFIGURATION: &[Row] = &[
    own(Action::Emulator),
    RATIO.needs(&[Need::Feature("ratio")]),
    own(Action::VideoMode).needs(&[Need::ResolutionScript, Need::Feature("videomode")]),
    SMOOTH.needs(&[Need::Feature("smooth")]),
    REWIND.needs(&[Need::Feature("rewind")]),
    list(tr("AUTO SAVE/LOAD ON GAME LAUNCH"), "autosave", AUTO_ON_OFF)
        .about(tr(
            "Load latest savestate on game launch and save state when exiting game.",
        ))
        .needs(&[Need::Feature("autosave"), Need::NotOption("autosave")]),
    own(Action::Shaders).needs(&[Need::Feature("shaders")]),
    own(Action::VideoFilters).needs(&[Need::Feature("videofilters")]),
    WHOLE_SCALE.needs(&[Need::Feature("pixel_perfect")]),
    own(Action::Decorations).needs(&[Need::Feature("decoration")]),
    LATENCY_PAGE.needs(&[Need::Feature("latency_reduction")]),
    list(tr("COLORIZATION"), "gb_colorization", PALETTES).needs(&[
        Need::Feature("colorization"),
        Need::Systems("gb gbc gb2players gbc2players"),
    ]),
    list(tr("FULL BOOT"), "fullboot", AUTO_ON_OFF)
        .needs(&[Need::Feature("fullboot"), Need::Systems("ps2")]),
    list(tr("EMULATED WIIMOTES"), "emulatedwiimotes", AUTO_ON_OFF)
        .needs(&[Need::Feature("emulated_wiimotes"), Need::Systems("wii")]),
    list(
        tr("CHANGE SCREEN LAYOUT"),
        "layout_option",
        &[
            AUTO,
            choice(tr("LARGE SCREEN"), "2"),
            choice(tr("SIDE BY SIDE"), "3"),
        ],
    )
    .needs(&[Need::Feature("screen_layout"), Need::Systems("3ds")]),
    list(tr("INTERNAL RESOLUTION"), "internal_resolution", SIZES).needs(&[
        Need::Feature("internal_resolution"),
        Need::Systems("psp wii gamecube"),
    ]),
    own(Action::Features),
    // The value says what is disabled
    list(
        tr("AUTOCONFIGURE CONTROLLERS"),
        "disableautocontrollers",
        &[
            choice(tr("AUTO"), ""),
            choice(tr("ON"), "0"),
            choice(tr("OFF"), "1"),
        ],
    )
    .needs(&[Need::Feature("autocontrollers")]),
    own(Action::PadToKeyboard),
    own(Action::BootGame),
];

const EMPTY_ON_OFF: &[Choice] = &[
    choice(tr("AUTO"), ""),
    choice(tr("ON"), "1"),
    choice(tr("OFF"), "0"),
];

pub const LATENCY: &[Row] = &[
    list(
        tr("RUN-AHEAD FRAMES"),
        "runahead",
        &[
            choice(tr("AUTO"), ""),
            choice(tr("NONE"), "0"),
            choice(raw("1"), "1"),
            choice(raw("2"), "2"),
            choice(raw("3"), "3"),
            choice(raw("4"), "4"),
            choice(raw("5"), "5"),
            choice(raw("6"), "6"),
        ],
    )
    .about(tr("High numbers can result in visible jitter.")),
    list(
        tr("USE SECOND INSTANCE FOR RUN-AHEAD"),
        "secondinstance",
        EMPTY_ON_OFF,
    )
    .about(tr("Can prevent audio skips on button presses.")),
    list(
        tr("AUTO FRAME DELAY"),
        "video_frame_delay_auto",
        EMPTY_ON_OFF,
    )
    .titled(tr("AUTOMATIC FRAME DELAY"))
    .about(tr("Automatically decrease frame delay temporarily to prevent frame drops. Can introduce stuttering.")),
    list(
        tr("VARIABLE REFRESH RATE"),
        "vrr_runloop_enable",
        EMPTY_ON_OFF,
    )
    .titled(tr("VARIABLE REFRESH RATE (G-SYNC, FREESYNC)"))
    .about(tr(
        "Don't deviate from core requested timing. G-Sync, FreeSync, HDMI 2.1 VRR.",
    )),
];

const fn switch(label: Label, key: &'static str) -> Row {
    Row::new(Kind::TextSwitch("1", "0"), label, Store::Page, key)
}

pub const TRANSLATION: &[Row] = &[
    switch(tr("ENABLE AI TRANSLATION SERVICE"), "ai_service_enabled"),
    list(tr("TARGET LANGUAGE"), "ai_target_lang", LANGUAGES),
    own(Action::TranslationAddress),
    switch(tr("PAUSE ON TRANSLATED SCREEN"), "ai_service_pause"),
];

/// The widths of the picture, for the emulators that draw it larger than the console.
const SIZES: &[Choice] = &[
    AUTO,
    choice(raw("1:1"), "0"),
    choice(raw("x1"), "1"),
    choice(raw("x2"), "2"),
    choice(raw("x3"), "3"),
    choice(raw("x4"), "4"),
    choice(raw("x5"), "5"),
    choice(raw("x8"), "8"),
    choice(raw("x10"), "10"),
];

/// The most spoken ones first, then by their code.
const LANGUAGES: &[Choice] = &[
    choice(raw("ENGLISH"), "En"),
    choice(raw("FRANÇAIS"), "Fr"),
    choice(raw("PORTUGUÊS"), "Pt"),
    choice(raw("DEUTSCH"), "De"),
    choice(raw("ΕΛΛΗΝΙΚΆ"), "El"),
    choice(raw("ESPAÑOL"), "Es"),
    choice(raw("ČEŠTINA"), "Cs"),
    choice(raw("DANSK"), "Da"),
    choice(raw("HRVATSKI"), "Hr"),
    choice(raw("MAGYAR"), "Hu"),
    choice(raw("ITALIANO"), "It"),
    choice(raw("日本語"), "Ja"),
    choice(raw("한국어"), "Ko"),
    choice(raw("NEDERLANDS"), "Nl"),
    choice(raw("NORSK"), "Nn"),
    choice(raw("POLSKI"), "Pl"),
    choice(raw("ROMÂNĂ"), "Ro"),
    choice(raw("РУССКИЙ"), "Ru"),
    choice(raw("SVENSKA"), "Sv"),
    choice(raw("TÜRKÇE"), "Tr"),
    choice(raw("简体中文"), "Zh"),
];

/// The ones of `RetroArch`.
const RATIOS: &[Choice] = &[
    choice(raw("1/1"), "1/1"),
    choice(raw("16/10"), "16/10"),
    choice(raw("16/15"), "16/15"),
    choice(raw("16/9"), "16/9"),
    choice(raw("19/12"), "19/12"),
    choice(raw("19/14"), "19/14"),
    choice(raw("2/1"), "2/1"),
    choice(raw("21/9"), "21/9"),
    choice(raw("3/2"), "3/2"),
    choice(raw("3/4"), "3/4"),
    choice(raw("30/17"), "30/17"),
    choice(raw("32/9"), "32/9"),
    choice(raw("4/1"), "4/1"),
    choice(raw("4/3"), "4/3"),
    choice(raw("5/4"), "5/4"),
    choice(raw("6/5"), "6/5"),
    choice(raw("7/9"), "7/9"),
    choice(raw("8/3"), "8/3"),
    choice(raw("8/7"), "8/7"),
    choice(raw("9/16"), "9/16"),
    choice(tr("AUTO"), "auto"),
    choice(raw("Config"), "config"),
    choice(raw("Core provided"), "core"),
    choice(raw("Custom"), "custom"),
    choice(raw("Full"), "full"),
    choice(raw("Square pixel"), "squarepixel"),
];

/// The ones that the core Gambatte knows.
const PALETTES: &[Choice] = &[
    AUTO,
    choice(tr("NONE"), "none"),
    choice(raw("GB - DMG"), "GB - DMG"),
    choice(raw("GB - Light"), "GB - Light"),
    choice(raw("GB - Pocket"), "GB - Pocket"),
    choice(raw("GBC - Blue"), "GBC - Blue"),
    choice(raw("GBC - Brown"), "GBC - Brown"),
    choice(raw("GBC - Dark Blue"), "GBC - Dark Blue"),
    choice(raw("GBC - Dark Brown"), "GBC - Dark Brown"),
    choice(raw("GBC - Dark Green"), "GBC - Dark Green"),
    choice(raw("GBC - Grayscale"), "GBC - Grayscale"),
    choice(raw("GBC - Green"), "GBC - Green"),
    choice(raw("GBC - Inverted"), "GBC - Inverted"),
    choice(raw("GBC - Orange"), "GBC - Orange"),
    choice(raw("GBC - Pastel Mix"), "GBC - Pastel Mix"),
    choice(raw("GBC - Red"), "GBC - Red"),
    choice(raw("GBC - Yellow"), "GBC - Yellow"),
    choice(raw("SGB - 1A"), "SGB - 1A"),
    choice(raw("SGB - 1B"), "SGB - 1B"),
    choice(raw("SGB - 1C"), "SGB - 1C"),
    choice(raw("SGB - 1D"), "SGB - 1D"),
    choice(raw("SGB - 1E"), "SGB - 1E"),
    choice(raw("SGB - 1F"), "SGB - 1F"),
    choice(raw("SGB - 1G"), "SGB - 1G"),
    choice(raw("SGB - 1H"), "SGB - 1H"),
    choice(raw("SGB - 2A"), "SGB - 2A"),
    choice(raw("SGB - 2B"), "SGB - 2B"),
    choice(raw("SGB - 2C"), "SGB - 2C"),
    choice(raw("SGB - 2D"), "SGB - 2D"),
    choice(raw("SGB - 2E"), "SGB - 2E"),
    choice(raw("SGB - 2F"), "SGB - 2F"),
    choice(raw("SGB - 2G"), "SGB - 2G"),
    choice(raw("SGB - 2H"), "SGB - 2H"),
    choice(raw("SGB - 3A"), "SGB - 3A"),
    choice(raw("SGB - 3B"), "SGB - 3B"),
    choice(raw("SGB - 3C"), "SGB - 3C"),
    choice(raw("SGB - 3D"), "SGB - 3D"),
    choice(raw("SGB - 3E"), "SGB - 3E"),
    choice(raw("SGB - 3F"), "SGB - 3F"),
    choice(raw("SGB - 3G"), "SGB - 3G"),
    choice(raw("SGB - 3H"), "SGB - 3H"),
    choice(raw("SGB - 4A"), "SGB - 4A"),
    choice(raw("SGB - 4B"), "SGB - 4B"),
    choice(raw("SGB - 4C"), "SGB - 4C"),
    choice(raw("SGB - 4D"), "SGB - 4D"),
    choice(raw("SGB - 4E"), "SGB - 4E"),
    choice(raw("SGB - 4F"), "SGB - 4F"),
    choice(raw("SGB - 4G"), "SGB - 4G"),
    choice(raw("SGB - 4H"), "SGB - 4H"),
    choice(raw("Special 1"), "Special 1"),
    choice(raw("Special 2"), "Special 2"),
    choice(raw("Special 3"), "Special 3"),
    choice(raw("TWB01 - 756 Production"), "TWB01 - 756 Production"),
    choice(raw("TWB02 - AKB48 Pink"), "TWB02 - AKB48 Pink"),
    choice(raw("TWB03 - Angry Volcano"), "TWB03 - Angry Volcano"),
    choice(raw("TWB04 - Anime Expo"), "TWB04 - Anime Expo"),
    choice(raw("TWB05 - Aqours Blue"), "TWB05 - Aqours Blue"),
    choice(raw("TWB06 - Aquatic Iro"), "TWB06 - Aquatic Iro"),
    choice(raw("TWB07 - Bandai Namco"), "TWB07 - Bandai Namco"),
    choice(raw("TWB08 - Blossom Pink"), "TWB08 - Blossom Pink"),
    choice(raw("TWB09 - Bubbles Blue"), "TWB09 - Bubbles Blue"),
    choice(raw("TWB10 - Builder Yellow"), "TWB10 - Builder Yellow"),
    choice(raw("TWB11 - Buttercup Green"), "TWB11 - Buttercup Green"),
    choice(raw("TWB12 - Camouflage"), "TWB12 - Camouflage"),
    choice(raw("TWB13 - Cardcaptor Pink"), "TWB13 - Cardcaptor Pink"),
    choice(raw("TWB14 - Christmas"), "TWB14 - Christmas"),
    choice(
        raw("TWB15 - Crunchyroll Orange"),
        "TWB15 - Crunchyroll Orange",
    ),
    choice(raw("TWB16 - Digivice"), "TWB16 - Digivice"),
    choice(raw("TWB17 - Do The Dew"), "TWB17 - Do The Dew"),
    choice(raw("TWB18 - Eevee Brown"), "TWB18 - Eevee Brown"),
    choice(raw("TWB19 - Fruity Orange"), "TWB19 - Fruity Orange"),
    choice(raw("TWB20 - Game.com"), "TWB20 - Game.com"),
    choice(
        raw("TWB21 - Game Grump Orange"),
        "TWB21 - Game Grump Orange",
    ),
    choice(raw("TWB22 - GameKing"), "TWB22 - GameKing"),
    choice(raw("TWB23 - Game Master"), "TWB23 - Game Master"),
    choice(raw("TWB24 - Ghostly Aoi"), "TWB24 - Ghostly Aoi"),
    choice(raw("TWB25 - Golden Wild"), "TWB25 - Golden Wild"),
    choice(raw("TWB26 - Green Banana"), "TWB26 - Green Banana"),
    choice(raw("TWB27 - Greenscale"), "TWB27 - Greenscale"),
    choice(raw("TWB28 - Halloween"), "TWB28 - Halloween"),
    choice(raw("TWB29 - Hero Yellow"), "TWB29 - Hero Yellow"),
    choice(raw("TWB30 - Hokage Orange"), "TWB30 - Hokage Orange"),
    choice(raw("TWB31 - Labo Fawn"), "TWB31 - Labo Fawn"),
    choice(
        raw("TWB32 - Legendary Super Saiyan"),
        "TWB32 - Legendary Super Saiyan",
    ),
    choice(raw("TWB33 - Lemon Lime Green"), "TWB33 - Lemon Lime Green"),
    choice(raw("TWB34 - Lime Midori"), "TWB34 - Lime Midori"),
    choice(raw("TWB35 - Mania Plus Green"), "TWB35 - Mania Plus Green"),
    choice(raw("TWB36 - Microvision"), "TWB36 - Microvision"),
    choice(
        raw("TWB37 - Million Live Gold"),
        "TWB37 - Million Live Gold",
    ),
    choice(raw("TWB38 - Miraitowa Blue"), "TWB38 - Miraitowa Blue"),
    choice(raw("TWB39 - NASCAR"), "TWB39 - NASCAR"),
    choice(raw("TWB40 - Neo Geo Pocket"), "TWB40 - Neo Geo Pocket"),
    choice(raw("TWB41 - Neon Blue"), "TWB41 - Neon Blue"),
    choice(raw("TWB42 - Neon Green"), "TWB42 - Neon Green"),
    choice(raw("TWB43 - Neon Pink"), "TWB43 - Neon Pink"),
    choice(raw("TWB44 - Neon Red"), "TWB44 - Neon Red"),
    choice(raw("TWB45 - Neon Yellow"), "TWB45 - Neon Yellow"),
    choice(raw("TWB46 - Nick Orange"), "TWB46 - Nick Orange"),
    choice(
        raw("TWB47 - Nijigasaki Orange"),
        "TWB47 - Nijigasaki Orange",
    ),
    choice(raw("TWB48 - Odyssey Gold"), "TWB48 - Odyssey Gold"),
    choice(
        raw("TWB49 - Patrick Star Pink"),
        "TWB49 - Patrick Star Pink",
    ),
    choice(raw("TWB50 - Pikachu Yellow"), "TWB50 - Pikachu Yellow"),
    choice(raw("TWB51 - Pocket Tales"), "TWB51 - Pocket Tales"),
    choice(raw("TWB52 - Pokemon mini"), "TWB52 - Pokemon mini"),
    choice(
        raw("TWB53 - Pretty Guardian Gold"),
        "TWB53 - Pretty Guardian Gold",
    ),
    choice(raw("TWB54 - S.E.E.S. Blue"), "TWB54 - S.E.E.S. Blue"),
    choice(raw("TWB55 - Saint Snow Red"), "TWB55 - Saint Snow Red"),
    choice(
        raw("TWB56 - Scooby-Doo Mystery"),
        "TWB56 - Scooby-Doo Mystery",
    ),
    choice(raw("TWB57 - Shiny Sky Blue"), "TWB57 - Shiny Sky Blue"),
    choice(raw("TWB58 - Sidem Green"), "TWB58 - Sidem Green"),
    choice(raw("TWB59 - Slime Blue"), "TWB59 - Slime Blue"),
    choice(raw("TWB60 - Spongebob Yellow"), "TWB60 - Spongebob Yellow"),
    choice(raw("TWB61 - Stone Orange"), "TWB61 - Stone Orange"),
    choice(raw("TWB62 - Straw Hat Red"), "TWB62 - Straw Hat Red"),
    choice(raw("TWB63 - Superball Ivory"), "TWB63 - Superball Ivory"),
    choice(
        raw("TWB64 - Super Saiyan Blue"),
        "TWB64 - Super Saiyan Blue",
    ),
    choice(
        raw("TWB65 - Super Saiyan Rose"),
        "TWB65 - Super Saiyan Rose",
    ),
    choice(raw("TWB66 - Supervision"), "TWB66 - Supervision"),
    choice(
        raw("TWB67 - Survey Corps Brown"),
        "TWB67 - Survey Corps Brown",
    ),
    choice(raw("TWB68 - Tea Midori"), "TWB68 - Tea Midori"),
    choice(raw("TWB69 - TI-83"), "TWB69 - TI-83"),
    choice(raw("TWB70 - Tokyo Midtown"), "TWB70 - Tokyo Midtown"),
    choice(raw("TWB71 - Travel Wood"), "TWB71 - Travel Wood"),
    choice(raw("TWB72 - Virtual Boy"), "TWB72 - Virtual Boy"),
    choice(raw("TWB73 - VMU"), "TWB73 - VMU"),
    choice(
        raw("TWB74 - Wisteria Murasaki"),
        "TWB74 - Wisteria Murasaki",
    ),
    choice(raw("TWB75 - WonderSwan"), "TWB75 - WonderSwan"),
    choice(raw("TWB76 - Yellow Banana"), "TWB76 - Yellow Banana"),
];
