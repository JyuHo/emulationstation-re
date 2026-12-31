//! Where the files of the keyboard of a game are, and which setting value it takes (`FileDataEmulator`).

/// The mapping file of a game: `padto.keys` in the folder of a game that is a folder, else `<game>.keys`.
pub fn key_mapping_path(path: &[u8], is_directory: bool) -> Vec<u8> {
    let suffix: &[u8] = if is_directory {
        b"/padto.keys"
    } else {
        b".keys"
    };
    [path, suffix].concat()
}

/// The `.p2k.cfg` file that goes with a game: in its folder if it is one, else beside it.
pub fn p2k_path(path: &[u8], is_directory: bool) -> Vec<u8> {
    let suffix: &[u8] = if is_directory {
        b"/.p2k.cfg"
    } else {
        b".p2k.cfg"
    };
    [path, suffix].concat()
}

/// What a setting is worth for a game: its own value, else the one of its system, else the global one. An empty value
/// or `auto` is not chosen.
pub fn current_setting<'a>(game: &'a [u8], system: &'a [u8], global: &'a [u8]) -> &'a [u8] {
    let is_chosen = |value: &[u8]| !value.is_empty() && value != b"auto";
    if is_chosen(game) {
        game
    } else if is_chosen(system) {
        system
    } else {
        global
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn files_of_a_game() {
        assert_eq!(
            key_mapping_path(b"/roms/nes/game.zip", false),
            b"/roms/nes/game.zip.keys"
        );
        assert_eq!(
            key_mapping_path(b"/roms/nes/game", true),
            b"/roms/nes/game/padto.keys"
        );
        assert_eq!(
            p2k_path(b"/roms/nes/game.zip", false),
            b"/roms/nes/game.zip.p2k.cfg"
        );
        assert_eq!(
            p2k_path(b"/roms/nes/game", true),
            b"/roms/nes/game/.p2k.cfg"
        );
    }

    #[test]
    fn chosen_setting() {
        assert_eq!(current_setting(b"1", b"2", b"3"), b"1");
        assert_eq!(current_setting(b"", b"2", b"3"), b"2");
        assert_eq!(current_setting(b"auto", b"2", b"3"), b"2");
        assert_eq!(current_setting(b"", b"auto", b"3"), b"3");
        assert_eq!(current_setting(b"", b"", b"3"), b"3");
        assert_eq!(current_setting(b"auto", b"auto", b""), b"");
    }
}
