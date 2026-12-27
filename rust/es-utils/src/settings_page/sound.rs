//! The music and the sounds of ES.

use super::{entry, group, own, slider, switch, tr, Action, After, Need, Row};

pub const ROWS: &[Row] = &[
    group(tr("VOLUME")).needs(&[Need::Mixer]),
    own(Action::SystemVolume).needs(&[Need::Mixer]),
    slider(tr("MUSIC VOLUME"), "MusicVolume", [0.0, 100.0, 1.0], "%")
        .needs(&[Need::Mixer])
        .live(),
    switch(tr("SHOW OVERLAY WHEN VOLUME CHANGES"), "VolumePopup").needs(&[Need::Mixer]),
    group(tr("MUSIC")),
    switch(tr("FRONTEND MUSIC"), "audio.bgmusic").then(After::Music),
    switch(tr("DISPLAY SONG TITLES"), "audio.display_titles"),
    slider(
        tr("SONG TITLE DISPLAY DURATION"),
        "audio.display_titles_time",
        [2.0, 120.0, 2.0],
        "s",
    ),
    switch(
        tr("ONLY PLAY SYSTEM-SPECIFIC MUSIC FOLDER"),
        "audio.persystem",
    )
    .then(After::Playlist),
    switch(tr("PLAY SYSTEM-SPECIFIC MUSIC"), "audio.thememusics").then(After::Playlist),
    switch(tr("LOWER MUSIC WHEN PLAYING VIDEO"), "VideoLowersMusic"),
    own(Action::OnlyFavorites),
    entry(tr("SELECTION OF FAVORITE SONGS"), Action::FavoriteSongs),
    group(tr("SOUNDS")),
    switch(tr("ENABLE NAVIGATION SOUNDS"), "EnableSounds").then(After::PowerSaver),
    switch(tr("ENABLE VIDEO PREVIEW AUDIO"), "VideoAudio"),
];
