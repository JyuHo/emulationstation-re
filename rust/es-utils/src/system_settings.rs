//! The settings that each system can have in its own way: display flags, favorites, tags and folder view mode.

use crate::numbers::to_integer;

/// A system setting with the global value as a fallback (`SystemData::getBoolSetting`).
pub fn bool_setting(global: bool, scoped: &[u8]) -> bool {
    match scoped {
        b"1" => true,
        b"0" => false,
        _ => global,
    }
}

/// Whether the system shows the file names instead of the game names (`SystemData::getShowFilenames`).
pub fn show_filenames(global: bool, scoped: &[u8]) -> bool {
    if scoped.is_empty() {
        global
    } else {
        scoped == b"1"
    }
}

/// How the folders of a system are shown (`SystemData::getFolderViewMode`). The bundle of custom collections and the
/// Windows installers always show them.
pub fn folder_view_mode<'a>(
    global: &'a [u8],
    scoped: &'a [u8],
    is_bundle: bool,
    is_windows_installers: bool,
) -> &'a [u8] {
    if is_bundle || is_windows_installers {
        return b"always";
    }
    if !scoped.is_empty() && scoped != b"auto" {
        return scoped;
    }
    global
}

/// Whether a system shows the favorites icon (`SystemData::getShowFavoritesIcon`).
pub fn show_favorites_icon(name: &[u8]) -> bool {
    name != b"favorites" && name != b"recent"
}

/// Whether a system may show the RetroAchievements icon (`SystemData::getShowCheevosIcon`).
pub fn cheevos_icon_applies(name: &[u8], global_cheevos: bool) -> bool {
    name != b"retroachievements" && global_cheevos
}

/// Whether the icon is shown for this system: collections and supported systems.
pub fn show_cheevos_icon(is_collection: bool, is_supported: bool) -> bool {
    is_collection || is_supported
}

/// A setting chosen from a list (`getShowTags`, `getShowFlags`): the scoped value unless it is empty or `auto`.
pub fn choice_setting(global: &[u8], scoped: &[u8]) -> i32 {
    if scoped.is_empty() || scoped == b"auto" {
        to_integer(global)
    } else {
        to_integer(scoped)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn booleans_fall_back_to_the_global_setting() {
        assert!(bool_setting(true, b""));
        assert!(bool_setting(true, b"other"));
        assert!(bool_setting(false, b"1"));
        assert!(!bool_setting(true, b"0"));
        assert!(!bool_setting(false, b"0"));

        assert!(show_filenames(true, b""));
        assert!(!show_filenames(false, b""));
        assert!(show_filenames(false, b"1"));
        assert!(!show_filenames(true, b"0"));
        assert!(!show_filenames(true, b"yes"));
    }

    #[test]
    fn folder_view_modes() {
        let mode = |global, scoped, is_bundle, installers| {
            String::from_utf8(folder_view_mode(global, scoped, is_bundle, installers).to_vec())
                .unwrap()
        };
        assert_eq!(mode(b"never", b"", false, false), "never");
        assert_eq!(mode(b"never", b"auto", false, false), "never");
        assert_eq!(
            mode(b"never", b"having multiple games", false, false),
            "having multiple games"
        );
        assert_eq!(mode(b"never", b"auto", true, false), "always");
        assert_eq!(mode(b"never", b"", true, false), "always");
        assert_eq!(mode(b"never", b"never", false, true), "always");
        assert_eq!(mode(b"", b"", false, false), "");
    }

    #[test]
    fn icons() {
        assert!(!show_favorites_icon(b"favorites"));
        assert!(!show_favorites_icon(b"recent"));
        assert!(show_favorites_icon(b"snes"));
        assert!(show_favorites_icon(b""));

        assert!(!cheevos_icon_applies(b"retroachievements", true));
        assert!(!cheevos_icon_applies(b"snes", false));
        assert!(cheevos_icon_applies(b"snes", true));
        assert!(show_cheevos_icon(true, false));
        assert!(show_cheevos_icon(false, true));
        assert!(!show_cheevos_icon(false, false));
    }

    #[test]
    fn chosen_values() {
        assert_eq!(choice_setting(b"2", b""), 2);
        assert_eq!(choice_setting(b"2", b"auto"), 2);
        assert_eq!(choice_setting(b"2", b"5"), 5);
        assert_eq!(choice_setting(b"abc", b""), 0);
        assert_eq!(choice_setting(b"2", b"abc"), 0);
        assert_eq!(choice_setting(b"-1", b""), -1);
    }
}
