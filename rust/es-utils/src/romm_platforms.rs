//! Finds the system of ES for a platform of `RomM`.

use crate::case::lower;
use crate::json_view::View;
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

/// A platform of a `RomM` server, with the ES system it maps to (empty when none).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ServerPlatform {
    pub id: i32,
    pub rom_count: i64,
    pub slug: Vec<u8>,
    pub system: Vec<u8>,
}

/// The platforms of the server with their system. `config` is the optional `/api/config` answer, whose
/// `PLATFORMS_BINDING` object maps a folder of the server to a system.
pub fn server_platforms(
    platforms: View,
    config: Option<View>,
    systems: &[&[u8]],
) -> Vec<ServerPlatform> {
    let mut bindings: Vec<(Vec<u8>, Vec<u8>)> = Vec::new();
    if let Some(config) = config {
        let list = config.get("PLATFORMS_BINDING");
        if list.is_object() {
            for binding in list.fields().filter(|binding| binding.is_text()) {
                let name = binding.name().to_vec();
                let value = binding.text().to_vec();
                match bindings.iter_mut().find(|(key, _)| *key == name) {
                    Some(entry) => entry.1 = value,
                    None => bindings.push((name, value)),
                }
            }
        }
    }
    let mut result = Vec::new();
    for platform in platforms.items() {
        let id = platform
            .get("id")
            .whole()
            .and_then(|id| i32::try_from(id).ok())
            .unwrap_or(0);
        let slug = platform.field("slug").to_vec();
        let folder = platform.field("fs_slug");
        let binding = bindings
            .iter()
            .find(|(name, _)| name == folder)
            .map_or(&b""[..], |(_, value)| value.as_slice());
        let found = system(&slug, folder, binding, |system| systems.contains(&system));
        result.push(ServerPlatform {
            id,
            rom_count: platform.get("rom_count").whole().unwrap_or(0),
            slug,
            system: found.unwrap_or_default(),
        });
    }
    result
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

    #[test]
    fn platforms_of_the_server() {
        let platforms = crate::json::Json::parse(
            br#"[{"id":1,"slug":"nes","fs_slug":"nes","rom_count":4},
                {"id":2,"slug":"genesis","fs_slug":"genesis","rom_count":0},
                {"id":0,"slug":"unknown","fs_slug":"unknown","rom_count":3},
                {"id":3,"slug":"unknown","fs_slug":"weird","rom_count":2}]"#,
        )
        .unwrap();
        let config =
            crate::json::Json::parse(br#"{"PLATFORMS_BINDING":{"weird":"genesis"}}"#).unwrap();
        let systems: [&[u8]; 2] = [b"nes", b"megadrive"];
        let found = server_platforms(View::root(&platforms), Some(View::root(&config)), &systems);
        assert_eq!(
            found,
            [
                ServerPlatform {
                    id: 1,
                    rom_count: 4,
                    slug: b"nes".to_vec(),
                    system: b"nes".to_vec(),
                },
                ServerPlatform {
                    id: 2,
                    rom_count: 0,
                    slug: b"genesis".to_vec(),
                    system: b"megadrive".to_vec(),
                },
                ServerPlatform {
                    id: 0,
                    rom_count: 3,
                    slug: b"unknown".to_vec(),
                    system: Vec::new(),
                },
                ServerPlatform {
                    id: 3,
                    rom_count: 2,
                    slug: b"unknown".to_vec(),
                    system: b"megadrive".to_vec(),
                },
            ]
        );
        assert!(server_platforms(View::root(&platforms), None, &[])[0]
            .system
            .is_empty());
    }
}
