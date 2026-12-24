//! The medias of the games of `RomM`: their kinds, and the fields of the server that have them.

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

    #[test]
    fn encodes() {
        let mut address = b"/".to_vec();
        encode("a b/é~".as_bytes(), &mut address);
        assert_eq!(address, b"/a%20b%2F%C3%A9~");
    }
}
