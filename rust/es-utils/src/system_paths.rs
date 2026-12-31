//! Where the files of a system are: its configuration, its gamelist and its theme (`SystemData::getConfigPath`,
//! `getGamelistPath` and `getThemePath`).

use crate::path::parent;

/// The file of `es_systems.cfg`: the custom one if it exists, else the one found, else the file of the user.
pub fn config_path<'a>(
    custom: &'a [u8],
    custom_exists: bool,
    found: &'a [u8],
    fallback: &'a [u8],
) -> &'a [u8] {
    if custom_exists {
        custom
    } else if !found.is_empty() {
        found
    } else {
        fallback
    }
}

/// The `gamelist.xml` of a system: in the folder of its games, else in the data folder, else in the folder of its games
/// (where it is written).
pub fn gamelist_path(
    root: &[u8],
    name: &[u8],
    data: &[u8],
    root_exists: bool,
    local_exists: bool,
) -> Vec<u8> {
    let root_file = [root, b"/gamelist.xml"].concat();
    if root_exists {
        return root_file;
    }
    if local_exists {
        return [data, b"/gamelists/", name, b"/gamelist.xml"].concat();
    }
    root_file
}

/// The `theme.xml` of a system: in its games folder, else in the current theme set, else the default theme of the set.
pub fn theme_path(
    root_theme: &[u8],
    root_exists: bool,
    local_theme: &[u8],
    local_exists: bool,
) -> Vec<u8> {
    if root_exists {
        return root_theme.to_vec();
    }
    if local_exists {
        return local_theme.to_vec();
    }
    [parent(parent(local_theme)), &b"/theme.xml"[..]].concat()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn configurations() {
        let custom = b"/config/es_systems_custom.cfg";
        let found = b"/usr/share/es_systems.cfg";
        let fallback = b"/config/es_systems.cfg";
        assert_eq!(config_path(custom, true, found, fallback), custom);
        assert_eq!(config_path(custom, false, found, fallback), found);
        assert_eq!(config_path(custom, false, b"", fallback), fallback);
    }

    #[test]
    fn gamelists() {
        assert_eq!(
            gamelist_path(b"/roms/nes", b"nes", b"/data", true, true),
            b"/roms/nes/gamelist.xml"
        );
        assert_eq!(
            gamelist_path(b"/roms/nes", b"nes", b"/data", false, true),
            b"/data/gamelists/nes/gamelist.xml"
        );
        assert_eq!(
            gamelist_path(b"/roms/nes", b"nes", b"/data", false, false),
            b"/roms/nes/gamelist.xml"
        );
        assert_eq!(
            gamelist_path(b"/roms/nes/", b"nes", b"/data/", false, true),
            b"/data//gamelists/nes/gamelist.xml"
        );
    }

    #[test]
    fn themes() {
        assert_eq!(
            theme_path(
                b"/roms/nes/theme.xml",
                true,
                b"/themes/es/nes/theme.xml",
                true
            ),
            b"/roms/nes/theme.xml"
        );
        assert_eq!(
            theme_path(
                b"/roms/nes/theme.xml",
                false,
                b"/themes/es/nes/theme.xml",
                true
            ),
            b"/themes/es/nes/theme.xml"
        );
        assert_eq!(
            theme_path(
                b"/roms/nes/theme.xml",
                false,
                b"/themes/es/nes/theme.xml",
                false
            ),
            b"/themes/es/theme.xml"
        );
        assert_eq!(
            theme_path(b"/theme.xml", false, b"theme.xml", false),
            b"/theme.xml"
        );
    }
}
