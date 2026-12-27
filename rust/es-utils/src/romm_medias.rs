//! The medias of the games of `RomM`: their kinds, and the fields of the server that have them.

use crate::metadata::Id;
use crate::settings_page::{tr, Label};

/// In the order of `Romm::Media` in C++
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Media {
    Cover,
    Manual,
    Walkthrough,
    Marquee,
    Bezel,
    Video,
    Box,
    BoxBack,
    Box3d,
    FanArt,
    TitleShot,
    Wheel,
    Mix,
    Cartridge,
    MixV2,
    Screenshot,
    BoxSide,
    CoverLarge,
}

pub const COUNT: usize = Media::CoverLarge as usize + 1;

/// What ES does with a media. The sync, the cache, the lists of the games, the downloads and the pages use it.
#[derive(Clone, Copy, Debug)]
pub struct Info {
    pub media: Media,
    /// Of the settings, `romm.sync.<key>` and `romm.withrom.<key>`, and of the files that keep the library.
    pub key: &'static str,
    pub label: Label,
    /// The field of a game that it fills.
    pub field: Id,
    /// In the cache of the server. It never changes: the caches that are there would be lost.
    pub folder: &'static str,
    /// The setting of the first versions, that is read when there is no `romm.sync.<key>`.
    pub old_setting: &'static str,
    /// Next to a downloaded game, the file is `<name>-<suffix>`. Empty: the name that the scraper gives.
    pub suffix: &'static str,
    /// It has no field of its own: only the choice of the image has it.
    pub is_image_only: bool,
    pub can_be_image: bool,
}

const fn media(
    media: Media,
    key: &'static str,
    label: Label,
    field: Id,
    folder: &'static str,
) -> Info {
    Info {
        media,
        key,
        label,
        field,
        folder,
        old_setting: "",
        suffix: "",
        is_image_only: false,
        can_be_image: false,
    }
}

impl Info {
    const fn once(mut self, setting: &'static str) -> Self {
        self.old_setting = setting;
        self
    }

    const fn saved_as(mut self, suffix: &'static str) -> Self {
        self.suffix = suffix;
        self
    }

    const fn or_as_image(mut self) -> Self {
        self.can_be_image = true;
        self
    }

    const fn only_as_image(mut self) -> Self {
        self.is_image_only = true;
        self.or_as_image()
    }
}

/// In the order of `Media`.
pub const MEDIAS: [Info; COUNT] = [
    media(Media::Cover, "cover", tr("COVER"), Id::Image, "covers")
        .once("romm.covers")
        .or_as_image(),
    media(Media::Manual, "manual", tr("MANUAL"), Id::Manual, "manuals").once("romm.manuals"),
    media(
        Media::Walkthrough,
        "walkthrough",
        tr("WALKTHROUGH"),
        Id::Map,
        "walkthroughs",
    )
    .once("romm.walkthroughs"),
    media(
        Media::Marquee,
        "marquee",
        tr("MARQUEE"),
        Id::Marquee,
        "marquees",
    )
    .or_as_image(),
    media(Media::Bezel, "bezel", tr("BEZEL"), Id::Bezel, "bezels"),
    media(Media::Video, "video", tr("VIDEO"), Id::Video, "videos"),
    // What ScreenScraper gave to RomM, in the fields that the scraper of Batocera uses
    media(Media::Box, "box", tr("BOX (FRONT)"), Id::Thumbnail, "boxes").or_as_image(),
    media(
        Media::BoxBack,
        "boxback",
        tr("BOX (BACK)"),
        Id::BoxBack,
        "boxbacks",
    )
    .or_as_image(),
    media(Media::Box3d, "box3d", tr("BOX (3D)"), Id::BoxArt, "boxes3d").or_as_image(),
    media(
        Media::FanArt,
        "fanart",
        tr("FAN ART"),
        Id::FanArt,
        "fanarts",
    )
    .or_as_image(),
    media(
        Media::TitleShot,
        "titleshot",
        tr("TITLE SCREEN"),
        Id::TitleShot,
        "titleshots",
    )
    .or_as_image(),
    media(
        Media::Wheel,
        "wheel",
        tr("WHEEL (LOGO)"),
        Id::Wheel,
        "wheels",
    )
    .or_as_image(),
    media(Media::Mix, "mix", tr("MIX IMAGE"), Id::Mix, "mixes")
        .saved_as("mix")
        .or_as_image(),
    media(
        Media::Cartridge,
        "cartridge",
        tr("CARTRIDGE / DISC"),
        Id::Cartridge,
        "cartridges",
    )
    .or_as_image(),
    media(
        Media::MixV2,
        "mixv2",
        tr("MIX IMAGE (V2)"),
        Id::Mix,
        "mixes2",
    )
    .saved_as("mixv2")
    .or_as_image(),
    // No field of their own: only as the image shown
    media(
        Media::Screenshot,
        "screenshot",
        tr("SCREENSHOT"),
        Id::Image,
        "screenshots",
    )
    .saved_as("screenshot")
    .only_as_image(),
    media(
        Media::BoxSide,
        "boxside",
        tr("BOX (SIDE)"),
        Id::Image,
        "boxsides",
    )
    .saved_as("boxside")
    .only_as_image(),
    media(
        Media::CoverLarge,
        "coverlarge",
        tr("COVER (LARGE)"),
        Id::Image,
        "coverslarge",
    )
    .only_as_image(),
];

/// Where a media is on the server, and the name of its file on the disk
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Slot {
    pub url: Vec<u8>,
    pub file: Vec<u8>,
    /// 0 if the server does not say it
    pub size: i64,
}

/// The fields of what `ScreenScraper`, or an imported gamelist, gave to the server
pub const FIELDS: &[(Media, &str)] = &[
    (Media::Marquee, "marquee_path"),
    (Media::Box, "box2d_path"),
    (Media::BoxBack, "box2d_back_path"),
    (Media::Box3d, "box3d_path"),
    (Media::FanArt, "fanart_path"),
    (Media::TitleShot, "title_screen_path"),
    (Media::Wheel, "logo_path"),
    (Media::Mix, "miximage_path"),
    (Media::MixV2, "miximage_v2_path"),
    (Media::Cartridge, "physical_path"),
    (Media::BoxSide, "box2d_side_path"),
];

/// Adds a name to an address, with `%XX` for all that is not a letter, a digit or one of `-_.~`.
pub fn encode(name: &[u8], out: &mut Vec<u8>) {
    for byte in name {
        if byte.is_ascii_alphanumeric() || b"-_.~".contains(byte) {
            out.push(*byte);
        } else {
            out.extend(format!("%{byte:02X}").bytes());
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashSet;

    #[test]
    fn each_media_is_at_its_place() {
        let mut names = HashSet::new();
        for (at, info) in MEDIAS.iter().enumerate() {
            assert_eq!(info.media as usize, at);
            assert!(names.insert(info.key) && names.insert(info.folder));
            assert!(info.can_be_image || !info.is_image_only);
        }
    }

    #[test]
    fn encodes() {
        let mut address = b"/".to_vec();
        encode("a b/é~".as_bytes(), &mut address);
        assert_eq!(address, b"/a%20b%2F%C3%A9~");
    }
}
