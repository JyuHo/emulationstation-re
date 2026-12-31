//! The choices of the view controller: where a start opens, which list a collection uses, and what a launch asks.

/// The system that a start opens.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StartSystem {
    /// The one of the settings, or the last one.
    Requested,
    /// The first visible one.
    First,
}

/// The view that a start opens.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StartView {
    SystemView,
    GameList,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Start {
    pub system: StartSystem,
    pub view: StartView,
}

/// The system to look for when ES starts. `lastsystem` is replaced by the last system.
pub fn startup_system<'a>(setting: &'a [u8], last: &'a [u8]) -> &'a [u8] {
    if setting == b"lastsystem" {
        last
    } else {
        setting
    }
}

/// Whether the requested system can be looked for: neither empty nor the `retropie` placeholder.
pub fn is_requested(requested: &[u8]) -> bool {
    !requested.is_empty() && requested != b"retropie"
}

/// The system and the view that a start opens. `requested` is already `startup_system`; `found` and `is_group_child`
/// describe the system that it names.
pub fn start(
    requested: &[u8],
    found: bool,
    is_group_child: bool,
    start_on_game_list: bool,
) -> Start {
    let usable = is_requested(requested) && found && !is_group_child;
    Start {
        system: if usable {
            StartSystem::Requested
        } else {
            StartSystem::First
        },
        view: if start_on_game_list {
            StartView::GameList
        } else {
            StartView::SystemView
        },
    }
}

/// Whether a collection goes to the bundle of custom collections instead of its own list.
pub fn destination_is_bundle(is_collection: bool, has_bundle: bool, system_id: i32) -> bool {
    is_collection && has_bundle && system_id < 0
}

/// What the versions of a game ask when it is launched.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum VersionPick {
    /// The game that was given is launched, or the caller already chose its version.
    Given,
    /// The default version of its group replaces it.
    Default,
    /// The list of versions is shown first.
    Selector,
}

pub fn pick_version(
    version_selected: bool,
    has_versions: bool,
    ask_at_launch: bool,
) -> VersionPick {
    if version_selected || !has_versions {
        VersionPick::Given
    } else if ask_at_launch {
        VersionPick::Selector
    } else {
        VersionPick::Default
    }
}

/// What the saved states of a game ask at launch.
pub trait SaveStateProbe {
    /// `SaveStateRepository::isEnabled`.
    fn is_enabled(&self) -> bool;
    /// The `savestates` setting of the game.
    fn mode(&self) -> Vec<u8>;
    /// The system of the game has saved states for it.
    fn has_saves(&self) -> bool;
}

/// Whether the list of saved states is shown when the game launches. `force` comes from the options of the launch.
pub fn ask_save_state_at_launch(probe: &impl SaveStateProbe, force: bool) -> bool {
    if !probe.is_enabled() {
        return false;
    }
    let mode = probe.mode();
    force || mode == b"1" || (mode == b"2" && probe.has_saves())
}

/// What opens a game of the image viewer system.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum GameViewer {
    None,
    Video,
    Pdf,
    Images,
}

/// What the computer says of a game of the image viewer system.
pub trait ViewerProbe {
    fn is_video(&self) -> bool;
    fn is_document(&self) -> bool;
    fn is_audio(&self) -> bool;
    fn image_exists(&self) -> bool;
}

pub fn game_viewer(probe: &impl ViewerProbe) -> GameViewer {
    if probe.is_video() {
        GameViewer::Video
    } else if probe.is_document() {
        GameViewer::Pdf
    } else if !probe.is_audio() && probe.image_exists() {
        GameViewer::Images
    } else {
        GameViewer::None
    }
}

/// `NetPlayMode::DISABLED`.
pub const NETPLAY_DISABLED: i32 = 0;
/// `NetPlayMode::SERVER`.
pub const NETPLAY_SERVER: i32 = 2;

/// What the settings and the game say of NetPlay for a launch.
pub trait NetplayProbe {
    fn is_locked(&self) -> bool;
    fn is_enabled(&self) -> bool;
    fn is_connected(&self) -> bool;
    fn supports_netplay(&self) -> bool;
    fn auto_create_lobby(&self) -> bool;
}

/// The NetPlay mode of a launch. An unavailable game disables it; the automatic lobby replaces only the disabled mode.
pub fn netplay_mode(probe: &impl NetplayProbe, mode: i32) -> i32 {
    if probe.is_locked()
        || !probe.is_enabled()
        || !probe.is_connected()
        || !probe.supports_netplay()
    {
        NETPLAY_DISABLED
    } else if mode == NETPLAY_DISABLED && probe.auto_create_lobby() {
        NETPLAY_SERVER
    } else {
        mode
    }
}

/// What the saves of RomM ask before a launch.
pub trait RommSavesProbe {
    fn is_enabled(&self) -> bool;
    /// The launch options ask for a saved state.
    fn has_save_state(&self) -> bool;
    fn is_locked(&self) -> bool;
    fn rom_id(&self) -> i32;
    /// `RommSaves::consumeChecked`.
    fn consume_checked(&self) -> bool;
}

/// Whether the saves of RomM are checked before the game starts. The check is consumed only when all the other
/// conditions are met.
pub fn needs_romm_saves_check(probe: &impl RommSavesProbe) -> bool {
    probe.is_enabled()
        && !probe.has_save_state()
        && !probe.is_locked()
        && probe.rom_id() > 0
        && !probe.consume_checked()
}

/// The volume after a step of the right stick, kept from 0 to 100.
pub fn volume_step(volume: i32, increment: i32) -> i32 {
    (volume + increment).clamp(0, 100)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};

    #[test]
    fn startup_follows_the_settings() {
        assert_eq!(startup_system(b"lastsystem", b"snes"), b"snes");
        assert_eq!(startup_system(b"nes", b"snes"), b"nes");
        assert_eq!(startup_system(b"", b"snes"), b"");
        let go = |requested: &str, found, child, list| {
            let start = start(requested.as_bytes(), found, child, list);
            (start.system, start.view)
        };
        assert_eq!(
            go("nes", true, false, true),
            (StartSystem::Requested, StartView::GameList)
        );
        assert_eq!(
            go("nes", true, false, false),
            (StartSystem::Requested, StartView::SystemView)
        );
        for requested in ["", "retropie"] {
            assert_eq!(go(requested, true, false, true).0, StartSystem::First);
        }
        assert_eq!(go("nes", false, false, true).0, StartSystem::First);
        assert_eq!(go("nes", true, true, true).0, StartSystem::First);
    }

    #[test]
    fn collection_bundle_and_versions() {
        assert!(destination_is_bundle(true, true, -1));
        assert!(!destination_is_bundle(false, true, -1));
        assert!(!destination_is_bundle(true, false, -1));
        assert!(!destination_is_bundle(true, true, 0));

        assert_eq!(pick_version(true, true, true), VersionPick::Given);
        assert_eq!(pick_version(false, false, true), VersionPick::Given);
        assert_eq!(pick_version(false, true, true), VersionPick::Selector);
        assert_eq!(pick_version(false, true, false), VersionPick::Default);
    }

    struct Saves {
        enabled: bool,
        mode: &'static [u8],
        has: bool,
        asked_mode: Cell<u32>,
        asked_saves: Cell<u32>,
    }

    impl SaveStateProbe for Saves {
        fn is_enabled(&self) -> bool {
            self.enabled
        }

        fn mode(&self) -> Vec<u8> {
            self.asked_mode.set(self.asked_mode.get() + 1);
            self.mode.to_vec()
        }

        fn has_saves(&self) -> bool {
            self.asked_saves.set(self.asked_saves.get() + 1);
            self.has
        }
    }

    fn saves(enabled: bool, mode: &'static [u8], has: bool) -> Saves {
        Saves {
            enabled,
            mode,
            has,
            asked_mode: Cell::new(0),
            asked_saves: Cell::new(0),
        }
    }

    #[test]
    fn save_states_are_only_asked_when_needed() {
        let disabled = saves(true, b"2", true);
        let disabled = Saves {
            enabled: false,
            ..disabled
        };
        assert!(!ask_save_state_at_launch(&disabled, true));
        assert_eq!(
            (disabled.asked_mode.get(), disabled.asked_saves.get()),
            (0, 0)
        );

        assert!(ask_save_state_at_launch(&saves(true, b"0", true), true));
        assert!(!ask_save_state_at_launch(&saves(true, b"2", false), false));
        assert!(ask_save_state_at_launch(&saves(true, b"2", true), false));

        let forced = saves(true, b"0", false);
        assert!(ask_save_state_at_launch(&forced, true));
        assert_eq!(forced.asked_saves.get(), 0);
        let missing = saves(true, b"1", false);
        assert!(ask_save_state_at_launch(&missing, false));
        assert_eq!(missing.asked_saves.get(), 0);
        let automatic = saves(true, b"2", true);
        assert!(ask_save_state_at_launch(&automatic, false));
        assert_eq!(automatic.asked_saves.get(), 1);
    }

    struct Viewer {
        video: bool,
        document: bool,
        audio: bool,
        image: bool,
        calls: Cell<u32>,
    }

    impl ViewerProbe for Viewer {
        fn is_video(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.video
        }
        fn is_document(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.document
        }
        fn is_audio(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.audio
        }
        fn image_exists(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.image
        }
    }

    #[test]
    fn image_viewer_files() {
        let viewer = |video, document, audio, image| Viewer {
            video,
            document,
            audio,
            image,
            calls: Cell::new(0),
        };
        assert_eq!(
            game_viewer(&viewer(true, true, false, false)),
            GameViewer::Video
        );
        assert_eq!(
            game_viewer(&viewer(false, true, false, false)),
            GameViewer::Pdf
        );
        assert_eq!(
            game_viewer(&viewer(false, false, false, true)),
            GameViewer::Images
        );
        assert_eq!(
            game_viewer(&viewer(false, false, true, true)),
            GameViewer::None
        );
        assert_eq!(
            game_viewer(&viewer(false, false, false, false)),
            GameViewer::None
        );
        let lazy = viewer(true, true, false, true);
        assert_eq!(game_viewer(&lazy), GameViewer::Video);
        assert_eq!(lazy.calls.get(), 1);
    }

    struct Netplay {
        locked: bool,
        enabled: bool,
        connected: bool,
        supported: bool,
        auto: bool,
        calls: Cell<u32>,
    }

    impl NetplayProbe for Netplay {
        fn is_locked(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.locked
        }
        fn is_enabled(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.enabled
        }
        fn is_connected(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.connected
        }
        fn supports_netplay(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.supported
        }
        fn auto_create_lobby(&self) -> bool {
            self.calls.set(self.calls.get() + 1);
            self.auto
        }
    }

    fn netplay(
        locked: bool,
        enabled: bool,
        connected: bool,
        supported: bool,
        auto: bool,
    ) -> Netplay {
        Netplay {
            locked,
            enabled,
            connected,
            supported,
            auto,
            calls: Cell::new(0),
        }
    }

    #[test]
    fn netplay_modes() {
        let all = netplay(false, true, true, true, true);
        assert_eq!(netplay_mode(&all, NETPLAY_DISABLED), NETPLAY_SERVER);
        assert_eq!(netplay_mode(&all, 1), 1);
        assert_eq!(netplay_mode(&all, 3), 3);
        assert_eq!(netplay_mode(&netplay(false, false, true, true, true), 1), 0);
        assert_eq!(netplay_mode(&netplay(false, true, false, true, true), 1), 0);
        assert_eq!(netplay_mode(&netplay(true, true, true, true, true), 1), 0);
        assert_eq!(netplay_mode(&netplay(false, true, true, false, true), 1), 0);
        assert_eq!(netplay_mode(&netplay(false, true, true, true, false), 0), 0);
        let lazy = netplay(false, true, true, true, true);
        assert_eq!(netplay_mode(&lazy, 1), 1);
        assert_eq!(lazy.calls.get(), 4);
    }

    struct Romm {
        enabled: bool,
        save_state: bool,
        locked: bool,
        rom_id: i32,
        checked: bool,
        calls: RefCell<Vec<&'static str>>,
    }

    impl RommSavesProbe for Romm {
        fn is_enabled(&self) -> bool {
            self.calls.borrow_mut().push("enabled");
            self.enabled
        }
        fn has_save_state(&self) -> bool {
            self.calls.borrow_mut().push("save");
            self.save_state
        }
        fn is_locked(&self) -> bool {
            self.calls.borrow_mut().push("locked");
            self.locked
        }
        fn rom_id(&self) -> i32 {
            self.calls.borrow_mut().push("id");
            self.rom_id
        }
        fn consume_checked(&self) -> bool {
            self.calls.borrow_mut().push("checked");
            self.checked
        }
    }

    #[test]
    fn romm_saves_stop_at_the_first_no() {
        let yes = Romm {
            enabled: true,
            save_state: false,
            locked: false,
            rom_id: 4,
            checked: false,
            calls: RefCell::new(Vec::new()),
        };
        assert!(needs_romm_saves_check(&yes));
        assert_eq!(
            *yes.calls.borrow(),
            ["enabled", "save", "locked", "id", "checked"]
        );
        let no = |change: &dyn Fn(&mut Romm)| {
            let mut probe = Romm {
                enabled: true,
                save_state: false,
                locked: false,
                rom_id: 4,
                checked: false,
                calls: RefCell::new(Vec::new()),
            };
            change(&mut probe);
            assert!(!needs_romm_saves_check(&probe));
            probe.calls.into_inner()
        };
        assert_eq!(no(&|romm| romm.enabled = false), ["enabled"]);
        assert_eq!(no(&|romm| romm.save_state = true), ["enabled", "save"]);
        assert_eq!(
            no(&|romm| romm.locked = true),
            ["enabled", "save", "locked"]
        );
        assert_eq!(
            no(&|romm| romm.rom_id = 0),
            ["enabled", "save", "locked", "id"]
        );
        assert_eq!(
            no(&|romm| romm.checked = true),
            ["enabled", "save", "locked", "id", "checked"]
        );
    }

    #[test]
    fn volumes_stay_in_range() {
        assert_eq!(
            [
                volume_step(90, 5),
                volume_step(10, -5),
                volume_step(99, 5),
                volume_step(1, -5)
            ],
            [95, 5, 100, 0]
        );
    }
}
