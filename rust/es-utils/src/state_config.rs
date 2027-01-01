//! The rules of `es_savestates.cfg`: where the states of a layout go, which emulator and core it belongs to, and
//! which layout a game uses.

use crate::path::{combine, is_absolute};
use crate::text::replace;

/// What tells two layouts apart (`SaveStateConfig::equals`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Key<'a> {
    pub directory: &'a [u8],
    pub emulator: &'a [u8],
    pub core: &'a [u8],
    pub file: &'a [u8],
}

impl Key<'_> {
    pub fn same(&self, other: &Self) -> bool {
        *self == *other
    }
}

/// The folder of the states of a layout. `{{system}}`, `{{emulator}}` and `{{core}}` are replaced, the core by the
/// emulator when it is empty, and a relative folder is in the folder of the saves.
pub fn directory(
    template: &[u8],
    system: &[u8],
    emulator: &[u8],
    core: &[u8],
    saves: &[u8],
) -> Vec<u8> {
    let core = if core.is_empty() { emulator } else { core };
    let mut path = template.to_vec();
    for (what, with) in [
        (&b"{{system}}"[..], system),
        (&b"{{emulator}}"[..], emulator),
        (&b"{{core}}"[..], core),
    ] {
        let mut out = Vec::with_capacity(path.len());
        replace(&path, what, with, |part| out.extend_from_slice(part));
        path = out;
    }
    if is_absolute(&path) {
        path
    } else {
        combine(saves, &path)
    }
}

/// The name of the game in the files of a layout: its path without extension when the layout has no extension, else
/// its file name.
pub fn state_rom_name(no_file_extension: bool, path: &[u8]) -> &[u8] {
    if no_file_extension {
        crate::path::stem(path)
    } else {
        crate::path::file_name(path)
    }
}

/// Whether a layout is the one of the game's emulator and core (`SaveStateConfig::isActiveConfig`). A layout without
/// an emulator is for all of them.
pub fn is_active(
    emulator: &[u8],
    core: &[u8],
    default_emulator: &[u8],
    default_core: &[u8],
) -> bool {
    if emulator.is_empty() {
        return true;
    }
    if core.is_empty() {
        return emulator == default_emulator;
    }
    emulator == default_emulator && core == default_core
}

/// How the name of a game is written in the files of a layout, from the `gameKey` of the layout.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum GameKey {
    /// The name of the file, with or without its extension (`nofileextension`).
    File = 0,
    Dolphin = 1,
    Ps2 = 2,
    Ps1 = 3,
    Psp = 4,
    N64Prefix = 5,
    N64Name = 6,
    N3ds = 7,
}

impl GameKey {
    pub fn from_name(name: &[u8]) -> Self {
        match name {
            b"dolphin" => Self::Dolphin,
            b"ps2" => Self::Ps2,
            b"ps1" => Self::Ps1,
            b"psp" => Self::Psp,
            b"n64prefix" => Self::N64Prefix,
            b"n64name" => Self::N64Name,
            b"3ds" => Self::N3ds,
            _ => Self::File,
        }
    }
}

/// The layout of the system that a game uses for its automatic state: the one of its emulator and core, else the one of
/// its emulator, else the first one. `None` when there is no layout.
pub fn choose_auto_save(layouts: &[(&[u8], &[u8])], emulator: &[u8], core: &[u8]) -> Option<usize> {
    let exact = layouts
        .iter()
        .position(|(other, other_core)| *other == emulator && *other_core == core);
    let same_emulator = || layouts.iter().position(|(other, _)| *other == emulator);
    exact
        .or_else(same_emulator)
        .or_else(|| (!layouts.is_empty()).then_some(0))
}

/// Whether a layout names another emulator than the one of the game (`SaveStateSelection::hasExplicitEmulator`).
pub fn has_explicit(emulator: Option<&[u8]>) -> bool {
    emulator.is_some_and(|emulator| !emulator.is_empty())
}

/// The emulator to launch a game with, from the one of a state.
pub fn emulator_for<'a>(current: &'a [u8], config: Option<&'a [u8]>) -> &'a [u8] {
    match config.filter(|emulator| !emulator.is_empty()) {
        Some(emulator) => emulator,
        None => current,
    }
}

/// The core to launch a game with, from the layout of a state. When the layout has an emulator and no core, the core
/// is empty: that is the default core of that emulator. `config` is the emulator and core of the layout.
pub fn core_for<'a>(current: &'a [u8], config: Option<(&'a [u8], &'a [u8])>) -> &'a [u8] {
    match config.filter(|(emulator, _)| !emulator.is_empty()) {
        Some((_, core)) => core,
        None => current,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn folders_of_the_states() {
        let same = |template, system, emulator, core, saves| {
            directory(template, system, emulator, core, saves)
        };
        assert_eq!(
            same(
                b"{{system}}/{{emulator}}/{{core}}",
                b"psx",
                b"libretro",
                b"swanstation",
                b"/saves"
            ),
            b"/saves/psx/libretro/swanstation"
        );
        assert_eq!(
            same(
                b"{{system}}/{{emulator}}/{{core}}",
                b"psx",
                b"duckstation",
                b"",
                b"/saves"
            ),
            b"/saves/psx/duckstation/duckstation"
        );
        assert_eq!(
            same(b"dolphin/StateSaves", b"gc", b"dolphin", b"", b"/saves"),
            b"/saves/dolphin/StateSaves"
        );
        assert_eq!(
            same(b"/absolute/{{system}}", b"nes", b"x", b"", b"/saves"),
            b"/absolute/nes"
        );
        assert_eq!(
            same(b"{{system}}/{{system}}", b"nes", b"x", b"y", b"/saves"),
            b"/saves/nes/nes"
        );
    }

    #[test]
    fn active_layouts() {
        assert!(is_active(b"", b"", b"duckstation", b""));
        assert!(is_active(b"", b"anything", b"duckstation", b"core"));
        assert!(is_active(b"duckstation", b"", b"duckstation", b"core"));
        assert!(!is_active(b"duckstation", b"", b"pcsx2", b"core"));
        assert!(is_active(
            b"libretro",
            b"swanstation",
            b"libretro",
            b"swanstation"
        ));
        assert!(!is_active(
            b"libretro",
            b"pcsx_rearmed",
            b"libretro",
            b"swanstation"
        ));
    }

    #[test]
    fn keys_of_the_games() {
        for (name, kind) in [
            ("dolphin", GameKey::Dolphin),
            ("ps2", GameKey::Ps2),
            ("ps1", GameKey::Ps1),
            ("psp", GameKey::Psp),
            ("n64prefix", GameKey::N64Prefix),
            ("n64name", GameKey::N64Name),
            ("3ds", GameKey::N3ds),
            ("rom", GameKey::File),
            ("", GameKey::File),
            ("DOLPHIN", GameKey::File),
        ] {
            assert_eq!(GameKey::from_name(name.as_bytes()), kind, "{name}");
        }
    }

    #[test]
    fn names_of_the_games() {
        assert_eq!(state_rom_name(false, b"/games/Game.zip"), b"Game.zip");
        assert_eq!(state_rom_name(true, b"/games/Game.zip"), b"Game");
        assert_eq!(state_rom_name(false, b"Game"), b"Game");
        assert_eq!(state_rom_name(true, b"a.b.c"), b"a.b");
    }

    #[test]
    fn same_layouts() {
        let a = Key {
            directory: b"d",
            emulator: b"e",
            core: b"c",
            file: b"f",
        };
        let mut b = a;
        assert!(a.same(&b));
        b.file = b"g";
        assert!(!a.same(&b));
    }

    #[test]
    fn automatic_layout() {
        let layouts: [(&[u8], &[u8]); 3] = [
            (&b"libretro"[..], &b"swanstation"[..]),
            (&b"duckstation"[..], &b""[..]),
            (&b"libretro"[..], &b"pcsx_rearmed"[..]),
        ];
        assert_eq!(
            choose_auto_save(&layouts, b"libretro", b"pcsx_rearmed"),
            Some(2)
        );
        assert_eq!(choose_auto_save(&layouts, b"libretro", b"missing"), Some(0));
        assert_eq!(
            choose_auto_save(&layouts, b"duckstation", b"anything"),
            Some(1)
        );
        assert_eq!(choose_auto_save(&layouts, b"pcsx2", b"anything"), Some(0));
        assert_eq!(choose_auto_save(&[], b"libretro", b""), None);
    }

    #[test]
    fn emulator_and_core_of_a_state() {
        assert!(!has_explicit(None));
        assert!(!has_explicit(Some(b"")));
        assert!(has_explicit(Some(b"pcsx2")));
        assert_eq!(emulator_for(b"libretro", None), b"libretro");
        assert_eq!(emulator_for(b"libretro", Some(b"")), b"libretro");
        assert_eq!(emulator_for(b"libretro", Some(b"pcsx2")), b"pcsx2");
        assert_eq!(core_for(b"genesis_plus_gx", None), b"genesis_plus_gx");
        assert_eq!(
            core_for(b"genesis_plus_gx", Some((b"", b""))),
            b"genesis_plus_gx"
        );
        // An explicit emulator with no core means the default core of that emulator.
        assert_eq!(core_for(b"genesis_plus_gx", Some((b"pcsx2", b""))), b"");
        assert_eq!(
            core_for(b"picodrive", Some((b"libretro", b"genesis_plus_gx"))),
            b"genesis_plus_gx"
        );
    }
}
