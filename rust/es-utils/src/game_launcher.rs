//! What ES gives es-launcher to start a game: the emulator and core to use, and the save state or netplay choices.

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
