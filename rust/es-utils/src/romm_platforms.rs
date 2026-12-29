//! Finds the system of ES for a platform of `RomM`.

use crate::case::lower;
use crate::romm_platforms_data::PLATFORMS;

/// What the list of Grout does not have
const MORE: [(&str, &[&str]); 10] = [
    // an add-on of Batocera
    ("switch", &["switch"]),
    ("nintendo-switch", &["switch"]),
    ("atari-jaguar-cd", &["jaguarcd"]),
    ("atarijaguarcd", &["jaguarcd"]),
    // Batocera and ES-RE name the system megacd; Grout maps RomM's segacd to segacd
    ("segacd", &["megacd"]),
    // The arcade platforms of RomM (rommapp/romm#5273) that do not have the name of a system of Batocera. The others
    // do: naomi, atomiswave, model3...
    ("mame-advmame", &["mame"]),
    ("fba", &["fbneo"]),
    ("laserdisc", &["daphne"]),
    ("naomigd", &["naomi"]), // the system runs both
    ("stv", &["mame"]),      // that runs it: it has no system of its own
];

/// The folders of a platform, those of Grout first
fn folders(platform: &[u8]) -> impl Iterator<Item = Vec<u8>> {
    let platform = lower(platform);
    let rows = PLATFORMS.into_iter().chain(MORE);
    let rows = rows.filter(move |(name, _)| name.as_bytes() == platform);
    rows.flat_map(|(_, folders)| folders.iter().map(|folder| folder.as_bytes().to_vec()))
}

/// The system of a platform among those of ES, that `has_system` knows. `folder` is the one of the platform on the
/// server, and `binding` the platform that the server gives to this folder, or an empty text.
pub fn system(
    platform: &[u8],
    folder: &[u8],
    binding: &[u8],
    has_system: impl Fn(&[u8]) -> bool,
) -> Option<Vec<u8>> {
    // The folder comes before the platform: a library with the folders of Batocera keeps its systems, even when RomM
    // puts several of them in one platform, such as "arcade".
    let mut systems = folders(binding)
        .chain([lower(folder)])
        .chain(folders(platform))
        .chain(folders(folder))
        .chain([lower(platform)]);
    systems.find(|system| !system.is_empty() && has_system(system))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn systems_of_platforms() {
        let find = |platform: &str, folder: &str, binding: &str, known: &str| {
            let has_system = |system: &[u8]| known.split(' ').any(|name| name.as_bytes() == system);
            let (platform, folder) = (platform.as_bytes(), folder.as_bytes());
            let found = system(platform, folder, binding.as_bytes(), has_system);
            String::from_utf8(found.unwrap_or_default()).unwrap()
        };
        assert_eq!(find("nes", "nes", "", "nes"), "nes");
        assert_eq!(find("genesis", "genesis", "", "megadrive"), "megadrive");
        assert_eq!(
            find("unknown", "weird", "genesis", "megadrive"),
            "megadrive"
        );
        assert_eq!(find("unknown", "unknown", "", "nes"), "");
        assert_eq!(find("arcade", "Naomi", "", "mame naomi"), "naomi");
        assert_eq!(find("arcade", "roms", "", "fbneo mame"), "mame");
        assert_eq!(find("STV", "", "", "mame"), "mame");
        assert_eq!(find("segacd", "segacd", "", "megacd"), "megacd");
        assert_eq!(find("segacd", "segacd", "", "segacd megacd"), "segacd");
        assert_eq!(find("", "", "", ""), "");
    }
}
