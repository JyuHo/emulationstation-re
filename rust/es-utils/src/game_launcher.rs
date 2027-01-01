//! What ES gives es-launcher to start a game: the emulator and core to use, and the save state or netplay choices.

use crate::state_config;

/// The emulator and core selected for a launch.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Selection<'a> {
    pub emulator: &'a [u8],
    pub core: &'a [u8],
}

/// The emulator of a challenge or of a match wins over the game choice.
pub fn base_selection<'a>(
    game_emulator: &'a [u8],
    game_core: &'a [u8],
    challenge_core: Option<&'a [u8]>,
    versus: Option<(bool, &'a [u8])>,
) -> Selection<'a> {
    if let Some(core) = challenge_core {
        return Selection {
            emulator: b"libretro",
            core,
        };
    }
    if let Some((is_flycast, core)) = versus {
        return Selection {
            emulator: if is_flycast { b"flycast" } else { b"libretro" },
            core,
        };
    }
    Selection {
        emulator: game_emulator,
        core: game_core,
    }
}

/// The place of the core asked by the netplay host among the cores of the system, when it differs from the selected one.
pub fn netplay_core(selected_core: &[u8], requested_core: &[u8], cores: &[&[u8]]) -> Option<usize> {
    if requested_core.is_empty() || requested_core == selected_core {
        return None;
    }
    cores.iter().position(|core| *core == requested_core)
}

/// What a save state chosen for the launch asks: whether there is one, whether its slot is valid, and the emulator
/// and core of its configuration (empty without a configuration).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct SaveStateInput<'a> {
    pub has_info: bool,
    pub is_slot_valid: bool,
    pub emulator: &'a [u8],
    pub core: &'a [u8],
}

/// The emulator and core of a launch: the challenge or match first, then the game, then the emulator of the save
/// state when the player chose a state made with another one, then the core asked by a NetPlay host when this
/// client will not run the selected core. The active check and the cores of the system are only asked when needed.
#[allow(clippy::too_many_arguments)]
pub fn select_emulator<'a>(
    game_emulator: &'a [u8],
    game_core: &'a [u8],
    challenge_core: Option<&'a [u8]>,
    versus: Option<(bool, &'a [u8])>,
    save_state: SaveStateInput<'a>,
    is_active_config: impl FnOnce() -> bool,
    netplay_client: bool,
    requested_core: &'a [u8],
    netplay_cores: impl FnOnce() -> Vec<(&'a [u8], &'a [u8])>,
) -> Selection<'a> {
    let mut selection = base_selection(game_emulator, game_core, challenge_core, versus);
    if save_state.has_info
        && save_state.is_slot_valid
        && state_config::has_explicit(Some(save_state.emulator))
        && !is_active_config()
    {
        selection.emulator =
            state_config::emulator_for(selection.emulator, Some(save_state.emulator));
        selection.core =
            state_config::core_for(selection.core, Some((save_state.emulator, save_state.core)));
    }
    if netplay_client && !requested_core.is_empty() && requested_core != selection.core {
        let pairs = netplay_cores();
        let cores: Vec<&[u8]> = pairs.iter().map(|(_, core)| *core).collect();
        if let Some(index) = netplay_core(selection.core, requested_core, &cores) {
            return Selection {
                emulator: pairs[index].0,
                core: pairs[index].1,
            };
        }
    }
    selection
}

/// What an `eslauncher` setting does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum LauncherAction {
    Continue,
    Disable,
    Use,
}

/// Reads one level of the `eslauncher` setting: a locked game keeps es-launcher whatever the setting says.
pub fn eslauncher_action(value: &[u8], is_locked: bool) -> LauncherAction {
    if value == b"0" && !is_locked {
        LauncherAction::Disable
    } else if value == b"1" {
        LauncherAction::Use
    } else {
        LauncherAction::Continue
    }
}

/// What the save state selected for a launch asks: autosave, a numbered slot, and whether its file is loaded.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct SaveStateChoice {
    pub auto_save: bool,
    pub slot: Option<i32>,
    pub has_file: bool,
}

pub fn save_state_choice(valid: bool, slot: i32) -> SaveStateChoice {
    if !valid {
        return SaveStateChoice::default();
    }
    let mut choice = SaveStateChoice {
        has_file: true,
        ..SaveStateChoice::default()
    };
    if slot == -1 {
        choice.auto_save = true;
    } else if slot >= 0 {
        choice.slot = Some(slot);
    }
    choice
}

/// The slot a normal launch starts from: the largest one, or 0 when none has a slot. None when save states are disabled.
pub fn latest_save_slot(enabled: bool, slots: &[i32]) -> Option<i32> {
    if !enabled {
        return None;
    }
    let latest = slots.iter().copied().filter(|slot| *slot >= 0).max();
    Some(latest.unwrap_or(0))
}

/// The emulator and core a save state made with another emulator asks for.
pub fn save_state_active(
    config_emulator: &[u8],
    config_core: &[u8],
    default_emulator: &[u8],
    default_core: &[u8],
) -> bool {
    if config_emulator.is_empty() {
        return true;
    }
    if config_core.is_empty() {
        return config_emulator == default_emulator;
    }
    config_emulator == default_emulator && config_core == default_core
}

/// The path of a folder, or the fallback when it is empty.
pub fn path_or_default(path: &[u8], fallback: &[u8]) -> Vec<u8> {
    if path.is_empty() {
        fallback.to_vec()
    } else {
        path.to_vec()
    }
}

/// Joins a folder and a subfolder with a `/`.
pub fn subpath(folder: &[u8], name: &[u8]) -> Vec<u8> {
    [folder, b"/", name].concat()
}

/// The folders that are not empty, in their order.
pub fn non_empty_paths(paths: &[&[u8]]) -> Vec<Vec<u8>> {
    paths
        .iter()
        .filter(|path| !path.is_empty())
        .map(|path| path.to_vec())
        .collect()
}

/// What a NetPlay option asks the launcher to do.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum NetplayMode {
    None,
    Host,
    Client,
    Spectator,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Netplay<'a> {
    pub mode: u8,
    pub host: &'a [u8],
    pub port: i32,
    pub password: &'a [u8],
    pub session: &'a [u8],
}

/// The NetPlay fields for a launch: disabled or unknown modes give nothing; only the host has no network fields.
pub fn netplay<'a>(
    mode: i32,
    ip: &'a [u8],
    port: i32,
    password: &'a [u8],
    session: &'a [u8],
) -> Option<Netplay<'a>> {
    let mode = match mode {
        1 => NetplayMode::Client,
        2 => NetplayMode::Host,
        3 => NetplayMode::Spectator,
        _ => return None,
    };
    if mode == NetplayMode::Host {
        return Some(Netplay {
            mode: 1,
            ..Netplay::default()
        });
    }
    Some(Netplay {
        mode: if mode == NetplayMode::Client { 2 } else { 3 },
        host: ip,
        port: if port > 0 { port } else { 0 },
        password,
        session,
    })
}

/// Whether the control center asks for the X11 video driver with its environment.
pub fn use_x11_env(control_center: bool, video_driver: &[u8], has_display: bool) -> bool {
    control_center && video_driver == b"x11" && has_display
}

/// The identifier of a launch, from the process and the clock.
pub fn launch_id(pid: i32, tick: i64) -> Vec<u8> {
    format!("{pid}-{tick}").into_bytes()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn launch_paths_and_netplay() {
        assert_eq!(path_or_default(b"", b"/data/saves"), b"/data/saves");
        assert_eq!(path_or_default(b"/saves", b"/data/saves"), b"/saves");
        assert_eq!(subpath(b"/config", b"emulators"), b"/config/emulators");
        assert_eq!(subpath(b"", b"emulators"), b"/emulators");
        assert_eq!(
            non_empty_paths(&[b"", b"/a", b"", b"/b"]),
            [b"/a".to_vec(), b"/b".to_vec()]
        );
        assert!(netplay(0, b"1.2.3.4", 1, b"p", b"s").is_none());
        let host = netplay(2, b"1.2.3.4", 1, b"p", b"s").unwrap();
        assert_eq!(
            (host.mode, host.host, host.port, host.password),
            (1, &b""[..], 0, &b""[..])
        );
        let client = netplay(1, b"1.2.3.4", 55435, b"p", b"s").unwrap();
        assert_eq!(
            (client.mode, client.host, client.port),
            (2, &b"1.2.3.4"[..], 55435)
        );
        assert_eq!(client.password, b"p");
        let spectator = netplay(3, b"h", 0, b"", b"s").unwrap();
        assert_eq!((spectator.mode, spectator.port), (3, 0));
        assert!(use_x11_env(true, b"x11", true));
        assert!(!use_x11_env(false, b"x11", true));
        assert!(!use_x11_env(true, b"wayland", true));
        assert!(!use_x11_env(true, b"x11", false));
        assert_eq!(launch_id(42, 123456789), b"42-123456789");
    }

    #[test]
    fn launch_emulator_selection_order() {
        use std::cell::Cell;
        let no_active = || -> bool { panic!("isActiveConfig must not be asked") };
        let no_cores = || -> Vec<(&[u8], &[u8])> { panic!("cores must not be listed") };

        // challenge wins over versus and game
        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            Some(b"challenge"),
            Some((true, b"versus")),
            SaveStateInput::default(),
            no_active,
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"libretro",
                core: b"challenge"
            }
        );
        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            None,
            Some((true, b"flycast_core")),
            SaveStateInput::default(),
            no_active,
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"flycast",
                core: b"flycast_core"
            }
        );
        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            None,
            Some((false, b"versus")),
            SaveStateInput::default(),
            no_active,
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"libretro",
                core: b"versus"
            }
        );
        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            None,
            None,
            SaveStateInput::default(),
            no_active,
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"duckstation",
                core: b"swanstation"
            }
        );

        // save state: only when there is a valid state with an explicit emulator that is not active
        let calls = Cell::new(0);
        let state = SaveStateInput {
            has_info: true,
            is_slot_valid: true,
            emulator: b"pcsx2",
            core: b"",
        };
        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            None,
            None,
            state,
            || {
                calls.set(calls.get() + 1);
                false
            },
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"pcsx2",
                core: b""
            }
        );
        assert_eq!(calls.get(), 1);

        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            None,
            None,
            SaveStateInput {
                is_slot_valid: false,
                ..state
            },
            no_active,
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"duckstation",
                core: b"swanstation"
            }
        );

        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            None,
            None,
            SaveStateInput {
                emulator: b"",
                ..state
            },
            no_active,
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"duckstation",
                core: b"swanstation"
            }
        );

        let selection = select_emulator(
            b"duckstation",
            b"swanstation",
            None,
            None,
            state,
            || true,
            false,
            b"",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"duckstation",
                core: b"swanstation"
            }
        );

        // netplay client runs the core of the host; the list is only asked when needed
        let cores = Cell::new(0);
        let pairs = || -> Vec<(&[u8], &[u8])> {
            cores.set(cores.get() + 1);
            vec![
                (b"mame", b"mame"),
                (b"libretro", b"fbneo"),
                (b"libretro", b"fbneo"),
                (b"flycast", b"flycast_core"),
            ]
        };
        let selection = select_emulator(
            b"mame",
            b"mame",
            None,
            None,
            SaveStateInput::default(),
            no_active,
            true,
            b"fbneo",
            pairs,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"libretro",
                core: b"fbneo"
            }
        );
        assert_eq!(cores.get(), 1);

        // the first pair with the core is used
        let selection = select_emulator(
            b"mame",
            b"mame",
            None,
            None,
            SaveStateInput::default(),
            no_active,
            true,
            b"fbneo",
            pairs,
        );
        assert_eq!(selection.emulator, b"libretro");
        assert_eq!(cores.get(), 2);

        let selection = select_emulator(
            b"mame",
            b"mame",
            None,
            None,
            SaveStateInput::default(),
            no_active,
            true,
            b"mame",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"mame",
                core: b"mame"
            }
        );

        let selection = select_emulator(
            b"mame",
            b"mame",
            None,
            None,
            SaveStateInput::default(),
            no_active,
            false,
            b"fbneo",
            no_cores,
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"mame",
                core: b"mame"
            }
        );

        let selection = select_emulator(
            b"mame",
            b"mame",
            None,
            None,
            SaveStateInput::default(),
            no_active,
            true,
            b"gone",
            || vec![(b"libretro", b"fbneo")],
        );
        assert_eq!(
            selection,
            Selection {
                emulator: b"mame",
                core: b"mame"
            }
        );
    }
}
