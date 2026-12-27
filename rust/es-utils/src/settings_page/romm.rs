//! The games of a server of `RomM`.

use super::{choice, entry, group, list, mark, own, raw, tr};
use super::{Action, After, Choice, Kind, Label, Need, Row, Store};
use crate::romm_medias::MEDIAS;

const fn switch(label: Label, about: Label, key: &'static str) -> Row {
    Row::new(Kind::Switch, label, Store::SystemBool, key).about(about)
}

/// C++ knows the description of the ones without it.
pub const ROWS: &[Row] = &[
    group(tr("INTEGRATION")),
    switch(
        tr("ENABLE ROMM INTEGRATION"),
        tr("Connect to a RomM server and use its library as a game source."),
        "romm.enabled",
    )
    .live(),
    group(tr("SERVER")),
    own(Action::RommAddress),
    switch(
        tr("ALLOW SELF-SIGNED CERTIFICATE"),
        tr("Only for HTTPS servers using a certificate you created yourself."),
        "romm.insecure",
    )
    .live(),
    group(tr("ACCOUNT")),
    own(Action::RommAccount),
    entry(tr("TEST CONNECTION"), Action::RommTest),
    entry(tr("PAIR THIS DEVICE"), Action::RommPair),
    entry(tr("ENTER A PAIRING CODE"), Action::RommCode),
    entry(tr("UNPAIR THIS DEVICE"), Action::RommUnpair).needs(&[Need::Paired]),
    group(tr("LIBRARY")),
    own(Action::RommLibraryState),
    entry(tr("SYNCHRONIZE NOW"), Action::RommSync),
    entry(tr("APPLY LIBRARY CHANGES"), Action::RommApply),
    entry(tr("SYSTEMS"), Action::RommSystems),
    entry(tr("COLLECTIONS"), Action::RommCollections),
    entry(tr("BIOS"), Action::RommBios),
    group(tr("SETTINGS")),
    entry(tr("MEDIA"), Action::RommMedias),
    switch(
        tr("SYNC FAVORITES"),
        tr("Games in your RomM favorites are EmulationStation favorites."),
        "romm.favorites",
    )
    .marks(mark::RELOAD_GAMES),
    switch(tr("SYNC PLAY TIME"), raw(""), "romm.playsessions").then(After::RommPlayTime),
    switch(tr("SYNC SAVES"), raw(""), "romm.syncsaves").then(After::RommSaves),
    own(Action::RommSavesState),
    entry(tr("SYNC SAVES NOW"), Action::RommSyncSaves),
];

const IMAGE_COUNT: usize = {
    let (mut count, mut at) = (1, 0);
    while at < MEDIAS.len() {
        count += MEDIAS[at].can_be_image as usize;
        at += 1;
    }
    count
};

/// The medias that can be the image of a game.
const IMAGES: [Choice; IMAGE_COUNT] = {
    let mut images = [choice(tr("AUTOMATIC"), "auto"); IMAGE_COUNT];
    let (mut count, mut at) = (1, 0);
    while at < MEDIAS.len() {
        if MEDIAS[at].can_be_image {
            images[count] = choice(MEDIAS[at].label, MEDIAS[at].key);
            count += 1;
        }
        at += 1;
    }
    images
};

/// In megabytes.
const CACHE_SIZES: &[Choice] = &[
    choice(tr("AUTOMATIC"), "auto"),
    choice(raw("1 GB"), "1024"),
    choice(raw("2 GB"), "2048"),
    choice(raw("5 GB"), "5120"),
    choice(raw("10 GB"), "10240"),
    choice(raw("20 GB"), "20480"),
    choice(raw("50 GB"), "51200"),
    choice(tr("UNLIMITED"), "unlimited"),
];

const fn media_list(label: Label, key: &'static str, choices: &'static [Choice]) -> Row {
    let row = list(label, key, choices).then(After::RommMedias);
    Row {
        store: Store::System,
        ..row
    }
}

pub const MEDIA: &[Row] = &[
    entry(tr("SYNC FROM LIBRARY"), Action::RommLibraryMedias),
    entry(tr("DOWNLOAD ALONG WITH ROM"), Action::RommDownloadMedias),
    media_list(tr("IMAGE SHOWN"), "romm.image", &IMAGES)
        .about(tr(
            "Automatic: the cover, else the large cover, a screenshot, the title screen...",
        ))
        .marks(mark::RELOAD_GAMES),
    media_list(tr("MEDIA CACHE SIZE"), "romm.cachesize", CACHE_SIZES),
];
