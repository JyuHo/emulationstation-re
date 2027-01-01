//! The checks of what the emulators of a system can do: their features, optional options, NetPlay and achievements.
//! The objects stay in C++: the rules ask them through [`Host`].

use crate::emulator_choice::{self, Core, Emulator};

/// The `cheevos` option of `EmulatorFeatures::Features`.
pub const CHEEVOS: u32 = 131_072;

/// What an emulator shows in its launch command when no core is set up for NetPlay.
const NETPLAY_TOKEN: &[u8] = b"%NETPLAY%";

/// The systems that support RetroAchievements when `es_features.cfg` was not loaded. The same list as the old C++,
/// without the second `arcade` that a `std::set` ignored anyway.
const CHEEVOS_SYSTEMS: &[&[u8]] = &[
    b"megadrive",
    b"n64",
    b"snes",
    b"gb",
    b"gba",
    b"gbc",
    b"nes",
    b"fds",
    b"pcengine",
    b"megacd",
    b"segacd",
    b"sega32x",
    b"mastersystem",
    b"atarilynx",
    b"lynx",
    b"ngp",
    b"gamegear",
    b"pokemini",
    b"atari2600",
    b"fbneo",
    b"fbn",
    b"virtualboy",
    b"pcfx",
    b"tg16",
    b"famicom",
    b"msx1",
    b"psx",
    b"sg-1000",
    b"sg1000",
    b"coleco",
    b"colecovision",
    b"atari7800",
    b"wonderswan",
    b"pc88",
    b"saturn",
    b"3do",
    b"apple2",
    b"neogeo",
    b"arcade",
    b"mame",
    b"nds",
    b"megadrive-japan",
    b"pcenginecd",
    b"supergrafx",
    b"supervision",
    b"snes-msu1",
    b"amstradcpc",
    b"dreamcast",
    b"psp",
    b"jaguar",
    b"intellivision",
    b"vectrex",
    b"megaduck",
    b"arduboy",
    b"wasm4",
    b"ps2",
    b"gamecube",
    b"wii",
    b"channelf",
    b"o2em",
    b"uzebox",
];

/// What the checks need from `SystemData` and its emulators. `Feature` is an opaque option of the host.
pub trait Host {
    type Node: Copy + Eq;
    type Feature: Copy + Eq;

    fn is_collection(&self, system: Self::Node) -> bool;
    fn has_platform_ignore(&self, system: Self::Node) -> bool;
    fn is_game_system(&self, system: Self::Node) -> bool;
    fn is_group_system(&self, system: Self::Node) -> bool;
    fn name(&self, system: Self::Node) -> Vec<u8>;
    /// `None` when the system has no environment (no group then).
    fn group(&self, system: Self::Node) -> Option<Vec<u8>>;
    fn resolved_emulator(&self, system: Self::Node) -> Vec<u8>;
    fn resolved_core(&self, system: Self::Node) -> Vec<u8>;
    /// `None` when the system has no environment (no launch command then).
    fn launch_command(&self, system: Self::Node) -> Option<Vec<u8>>;
    fn features_loaded(&self) -> bool;

    fn emulator_count(&self, system: Self::Node) -> usize;
    fn emulator_name(&self, system: Self::Node, emulator: usize) -> Vec<u8>;
    fn emulator_features(&self, system: Self::Node, emulator: usize) -> u32;
    fn emulator_custom_count(&self, system: Self::Node, emulator: usize) -> usize;
    fn emulator_customs(&self, system: Self::Node, emulator: usize) -> Vec<Self::Feature>;
    fn feature_order(&self, feature: Self::Feature) -> i32;
    fn core_count(&self, system: Self::Node, emulator: usize) -> usize;
    fn core_name(&self, system: Self::Node, emulator: usize, core: usize) -> Vec<u8>;
    fn core_features(&self, system: Self::Node, emulator: usize, core: usize) -> u32;
    fn core_netplay(&self, system: Self::Node, emulator: usize, core: usize) -> bool;
    fn core_custom_count(&self, system: Self::Node, emulator: usize, core: usize) -> usize;
    fn core_customs(&self, system: Self::Node, emulator: usize, core: usize) -> Vec<Self::Feature>;

    fn system_count(&self) -> usize;
    fn system_at(&self, place: usize) -> Self::Node;
    /// Writes the cache of the system that [`is_cheevos_supported`] was called for.
    fn set_cheevos_cache(&self, value: i32);
    /// The result of `isCheevosSupported()` of another system, with its own cache.
    fn child_cheevos_supported(&self, system: Self::Node) -> bool;
}

struct OwnedCore {
    name: Vec<u8>,
    features: u32,
    has_netplay: bool,
}

struct OwnedEmulator {
    name: Vec<u8>,
    features: u32,
    cores: Vec<OwnedCore>,
}

fn emulators<H: Host>(host: &H, system: H::Node) -> Vec<OwnedEmulator> {
    (0..host.emulator_count(system))
        .map(|emulator| {
            let cores = (0..host.core_count(system, emulator))
                .map(|core| OwnedCore {
                    name: host.core_name(system, emulator, core),
                    features: host.core_features(system, emulator, core),
                    has_netplay: host.core_netplay(system, emulator, core),
                })
                .collect();
            OwnedEmulator {
                name: host.emulator_name(system, emulator),
                features: host.emulator_features(system, emulator),
                cores,
            }
        })
        .collect()
}

fn choice_views(owned: &[OwnedEmulator]) -> Vec<Emulator<'_>> {
    owned
        .iter()
        .map(|emulator| Emulator {
            name: &emulator.name,
            command: b"",
            features: emulator.features,
            cores: emulator
                .cores
                .iter()
                .map(|core| Core {
                    name: &core.name,
                    command: b"",
                    features: core.features,
                    has_netplay: core.has_netplay,
                    is_default: false,
                })
                .collect(),
        })
        .collect()
}

fn is_auto(name: &[u8]) -> bool {
    name.is_empty() || name == b"auto"
}

/// Whether the system has features or optional options, or whether they are not loaded yet.
pub fn has_features<H: Host>(host: &H, system: H::Node) -> bool {
    if host.is_collection(system) || host.has_platform_ignore(system) {
        return false;
    }

    for emulator in 0..host.emulator_count(system) {
        for core in 0..host.core_count(system, emulator) {
            if host.core_features(system, emulator, core) != 0
                || host.core_custom_count(system, emulator, core) > 0
            {
                return true;
            }
        }
        if host.emulator_features(system, emulator) != 0
            || host.emulator_custom_count(system, emulator) > 0
        {
            return true;
        }
    }

    !host.features_loaded()
}

/// The options of the emulator and of the core, in their order. The default names come from the system.
pub fn get_custom_features<H: Host>(
    host: &H,
    system: H::Node,
    emulator_name: &[u8],
    core_name: &[u8],
) -> Vec<H::Feature> {
    let emulator_name = if is_auto(emulator_name) {
        host.resolved_emulator(system)
    } else {
        emulator_name.to_vec()
    };
    let core_name = if is_auto(core_name) {
        host.resolved_core(system)
    } else {
        core_name.to_vec()
    };

    let mut found = Vec::new();
    for emulator in 0..host.emulator_count(system) {
        if host.emulator_name(system, emulator) != emulator_name {
            continue;
        }
        found.extend(host.emulator_customs(system, emulator));
        for core in 0..host.core_count(system, emulator) {
            if host.core_name(system, emulator, core) == core_name {
                found.extend(host.core_customs(system, emulator, core));
            }
        }
        break;
    }

    // Stable, as std::stable_sort: the options with the same order keep the order of the files.
    found.sort_by_key(|feature| host.feature_order(*feature));
    found
}

/// Whether the emulator or its core has this feature. Without the emulator, it is whether the features are loaded.
pub fn is_feature_supported<H: Host>(
    host: &H,
    system: H::Node,
    emulator_name: &[u8],
    core_name: &[u8],
    feature: u32,
) -> bool {
    let emulator_name = if is_auto(emulator_name) {
        host.resolved_emulator(system)
    } else {
        emulator_name.to_vec()
    };
    let core_name = if is_auto(core_name) {
        host.resolved_core(system)
    } else {
        core_name.to_vec()
    };

    let owned = emulators(host, system);
    let emulators = choice_views(&owned);
    match emulator_choice::supports(&emulators, &emulator_name, &core_name, feature) {
        Some(supported) => supported,
        None => !host.features_loaded(),
    }
}

/// Whether a core of the system has NetPlay, or whether the launch command asks for it when the features are not loaded.
pub fn is_netplay_supported<H: Host>(host: &H, system: H::Node) -> bool {
    let owned = emulators(host, system);
    let emulators = choice_views(&owned);
    if emulator_choice::any_core(&emulators, |core| core.has_netplay) {
        return true;
    }
    if !host.is_game_system(system) {
        return false;
    }
    if !host.features_loaded() {
        return host.launch_command(system).is_some_and(|command| {
            command
                .windows(NETPLAY_TOKEN.len())
                .any(|p| p == NETPLAY_TOKEN)
        });
    }
    false
}

fn any_core_supports<H: Host>(host: &H, system: H::Node, feature: u32) -> bool {
    let owned = emulators(host, system);
    let emulators = choice_views(&owned);
    emulator_choice::any_core(&emulators, |core| core.features & feature == feature)
}

/// Whether the system supports RetroAchievements. A group supports them when one of its systems does.
/// `cached` is `mIsCheevosSupported` before the call (-1 when not known yet).
pub fn is_cheevos_supported<H: Host>(host: &H, system: H::Node, cached: i32) -> bool {
    if host.is_collection(system) {
        return false;
    }
    if cached >= 0 {
        return cached != 0;
    }

    host.set_cheevos_cache(0);

    if host.is_group_system(system) {
        let group_name = host.name(system);
        for place in 0..host.system_count() {
            let other = host.system_at(place);
            if other == system {
                continue;
            }
            let Some(group) = host.group(other) else {
                continue;
            };
            if group != group_name {
                continue;
            }
            if host.child_cheevos_supported(other) {
                host.set_cheevos_cache(1);
                return true;
            }
        }
        return false;
    }

    if !host.features_loaded() {
        let name = host.name(system);
        let supported = CHEEVOS_SYSTEMS.contains(&name.as_slice());
        if supported {
            host.set_cheevos_cache(1);
        }
        return supported;
    }

    let supported = any_core_supports(host, system, CHEEVOS);
    host.set_cheevos_cache(i32::from(supported));
    supported
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;

    #[derive(Clone, Copy, Default, PartialEq, Eq)]
    struct Feature {
        order: i32,
        token: char,
    }

    #[derive(Clone, Default)]
    struct Core {
        name: Vec<u8>,
        features: u32,
        netplay: bool,
        customs: Vec<Feature>,
    }

    #[derive(Clone, Default)]
    struct Emulator {
        name: Vec<u8>,
        features: u32,
        customs: Vec<Feature>,
        cores: Vec<Core>,
    }

    #[derive(Clone, Default)]
    struct System {
        name: Vec<u8>,
        collection: bool,
        platform_ignore: bool,
        game: bool,
        group: bool,
        env_group: Option<Vec<u8>>,
        launch: Option<Vec<u8>>,
        emulators: Vec<Emulator>,
        cache: i32,
        default_emulator: Vec<u8>,
        default_core: Vec<u8>,
    }

    struct Model {
        loaded: bool,
        systems: RefCell<Vec<System>>,
        calls: RefCell<Vec<String>>,
    }

    impl Host for Model {
        type Node = usize;
        type Feature = Feature;

        fn is_collection(&self, system: usize) -> bool {
            self.systems.borrow()[system].collection
        }
        fn has_platform_ignore(&self, system: usize) -> bool {
            self.systems.borrow()[system].platform_ignore
        }
        fn is_game_system(&self, system: usize) -> bool {
            self.systems.borrow()[system].game
        }
        fn is_group_system(&self, system: usize) -> bool {
            self.systems.borrow()[system].group
        }
        fn name(&self, system: usize) -> Vec<u8> {
            self.systems.borrow()[system].name.clone()
        }
        fn group(&self, system: usize) -> Option<Vec<u8>> {
            self.systems.borrow()[system].env_group.clone()
        }
        fn resolved_emulator(&self, system: usize) -> Vec<u8> {
            self.calls.borrow_mut().push("emulator".into());
            self.systems.borrow()[system].default_emulator.clone()
        }
        fn resolved_core(&self, system: usize) -> Vec<u8> {
            self.calls.borrow_mut().push("core".into());
            self.systems.borrow()[system].default_core.clone()
        }
        fn launch_command(&self, system: usize) -> Option<Vec<u8>> {
            self.calls.borrow_mut().push("launch".into());
            self.systems.borrow()[system].launch.clone()
        }
        fn features_loaded(&self) -> bool {
            self.loaded
        }
        fn emulator_count(&self, system: usize) -> usize {
            self.systems.borrow()[system].emulators.len()
        }
        fn emulator_name(&self, system: usize, emulator: usize) -> Vec<u8> {
            self.systems.borrow()[system].emulators[emulator]
                .name
                .clone()
        }
        fn emulator_features(&self, system: usize, emulator: usize) -> u32 {
            self.systems.borrow()[system].emulators[emulator].features
        }
        fn emulator_custom_count(&self, system: usize, emulator: usize) -> usize {
            self.systems.borrow()[system].emulators[emulator]
                .customs
                .len()
        }
        fn emulator_customs(&self, system: usize, emulator: usize) -> Vec<Feature> {
            self.systems.borrow()[system].emulators[emulator]
                .customs
                .clone()
        }
        fn feature_order(&self, feature: Feature) -> i32 {
            feature.order
        }
        fn core_count(&self, system: usize, emulator: usize) -> usize {
            self.systems.borrow()[system].emulators[emulator]
                .cores
                .len()
        }
        fn core_name(&self, system: usize, emulator: usize, core: usize) -> Vec<u8> {
            self.systems.borrow()[system].emulators[emulator].cores[core]
                .name
                .clone()
        }
        fn core_features(&self, system: usize, emulator: usize, core: usize) -> u32 {
            self.systems.borrow()[system].emulators[emulator].cores[core].features
        }
        fn core_netplay(&self, system: usize, emulator: usize, core: usize) -> bool {
            self.systems.borrow()[system].emulators[emulator].cores[core].netplay
        }
        fn core_custom_count(&self, system: usize, emulator: usize, core: usize) -> usize {
            self.systems.borrow()[system].emulators[emulator].cores[core]
                .customs
                .len()
        }
        fn core_customs(&self, system: usize, emulator: usize, core: usize) -> Vec<Feature> {
            self.systems.borrow()[system].emulators[emulator].cores[core]
                .customs
                .clone()
        }
        fn system_count(&self) -> usize {
            self.systems.borrow().len()
        }
        fn system_at(&self, place: usize) -> usize {
            place
        }
        fn set_cheevos_cache(&self, value: i32) {
            self.calls.borrow_mut().push(format!("cache:{value}"));
        }
        fn child_cheevos_supported(&self, system: usize) -> bool {
            self.calls.borrow_mut().push(format!("child:{system}"));
            let cached = self.systems.borrow()[system].cache;
            is_cheevos_supported(self, system, cached)
        }
    }

    fn model(loaded: bool, systems: Vec<System>) -> Model {
        Model {
            loaded,
            systems: RefCell::new(systems),
            calls: RefCell::new(Vec::new()),
        }
    }

    fn custom(order: i32, token: char) -> Feature {
        Feature { order, token }
    }

    #[test]
    fn has_features_follows_the_order_of_the_emulators_and_cores() {
        let core = Core {
            name: b"core".to_vec(),
            features: 1,
            ..Core::default()
        };
        let emulator = Emulator {
            name: b"emu".to_vec(),
            cores: vec![core],
            ..Emulator::default()
        };
        let host = model(
            true,
            vec![System {
                emulators: vec![emulator],
                ..System::default()
            }],
        );
        assert!(has_features(&host, 0));

        let host = model(
            false,
            vec![System {
                emulators: vec![Emulator::default()],
                ..System::default()
            }],
        );
        assert!(has_features(&host, 0));

        let host = model(
            true,
            vec![System {
                emulators: vec![Emulator {
                    customs: vec![custom(0, 'a')],
                    ..Emulator::default()
                }],
                ..System::default()
            }],
        );
        assert!(has_features(&host, 0));

        let host = model(
            true,
            vec![System {
                name: b"snes".to_vec(),
                ..System::default()
            }],
        );
        assert!(!has_features(&host, 0));

        let host = model(
            false,
            vec![System {
                collection: true,
                ..System::default()
            }],
        );
        assert!(!has_features(&host, 0));

        let host = model(
            false,
            vec![System {
                platform_ignore: true,
                ..System::default()
            }],
        );
        assert!(!has_features(&host, 0));
    }

    #[test]
    fn custom_features_are_sorted_stably() {
        let emulator = Emulator {
            name: b"libretro".to_vec(),
            customs: vec![custom(2, 'b'), custom(1, 'a')],
            cores: vec![
                Core {
                    name: b"core".to_vec(),
                    customs: vec![custom(1, 'c'), custom(3, 'd')],
                    ..Core::default()
                },
                Core {
                    name: b"core".to_vec(),
                    customs: vec![custom(0, 'e')],
                    ..Core::default()
                },
            ],
            ..Emulator::default()
        };
        let host = model(
            true,
            vec![System {
                emulators: vec![emulator],
                default_emulator: b"libretro".to_vec(),
                default_core: b"core".to_vec(),
                ..System::default()
            }],
        );
        let found = get_custom_features(&host, 0, b"", b"auto");
        let tokens: String = found.iter().map(|f| f.token).collect();
        assert_eq!(tokens, "eacbd");
        assert_eq!(
            host.calls.borrow().as_slice(),
            ["emulator".to_string(), "core".into()]
        );

        host.calls.borrow_mut().clear();
        let found = get_custom_features(&host, 0, b"gone", b"core");
        assert!(found.is_empty());
        assert!(host.calls.borrow().is_empty());
    }

    #[test]
    fn feature_support_falls_back_when_loaded() {
        let emulator = Emulator {
            name: b"libretro".to_vec(),
            features: 4,
            cores: vec![Core {
                name: b"core".to_vec(),
                features: 3,
                ..Core::default()
            }],
            ..Emulator::default()
        };
        let host = model(
            true,
            vec![System {
                emulators: vec![emulator],
                default_emulator: b"libretro".to_vec(),
                default_core: b"core".to_vec(),
                ..System::default()
            }],
        );
        assert!(is_feature_supported(&host, 0, b"", b"", 3));
        assert!(is_feature_supported(&host, 0, b"libretro", b"core", 3));
        assert!(is_feature_supported(&host, 0, b"libretro", b"other", 4));
        assert!(!is_feature_supported(&host, 0, b"libretro", b"other", 8));
        assert!(!is_feature_supported(&host, 0, b"gone", b"", 1));

        let host = model(false, vec![System::default()]);
        assert!(is_feature_supported(&host, 0, b"gone", b"", 1));
        assert!(is_feature_supported(&host, 0, b"", b"", 0));
        host.calls.borrow_mut().clear();
        let _ = is_feature_supported(&host, 0, b"x", b"y", 1);
        assert!(!host
            .calls
            .borrow()
            .iter()
            .any(|c| c == "emulator" || c == "core"));
    }

    #[test]
    fn netplay_checks_cores_then_the_system_then_the_command() {
        let with_netplay = System {
            emulators: vec![Emulator {
                cores: vec![Core {
                    netplay: true,
                    ..Core::default()
                }],
                ..Emulator::default()
            }],
            ..System::default()
        };
        let host = model(false, vec![with_netplay]);
        assert!(is_netplay_supported(&host, 0));
        assert!(!host.calls.borrow().iter().any(|c| c == "launch"));

        let host = model(
            false,
            vec![System {
                game: false,
                launch: Some(b"run %NETPLAY%".to_vec()),
                ..System::default()
            }],
        );
        assert!(!is_netplay_supported(&host, 0));
        assert!(!host.calls.borrow().iter().any(|c| c == "launch"));

        let host = model(
            false,
            vec![System {
                game: true,
                launch: Some(b"run %NETPLAY%".to_vec()),
                ..System::default()
            }],
        );
        assert!(is_netplay_supported(&host, 0));
        assert!(host.calls.borrow().iter().any(|c| c == "launch"));

        let host = model(
            true,
            vec![System {
                game: true,
                launch: Some(b"run %NETPLAY%".to_vec()),
                ..System::default()
            }],
        );
        assert!(!is_netplay_supported(&host, 0));
        assert!(!host.calls.borrow().iter().any(|c| c == "launch"));

        let host = model(
            false,
            vec![System {
                game: true,
                launch: None,
                ..System::default()
            }],
        );
        assert!(!is_netplay_supported(&host, 0));

        let host = model(
            false,
            vec![System {
                game: true,
                launch: Some(b"run %NETPLAY% and %NETPLAY%".to_vec()),
                ..System::default()
            }],
        );
        assert!(is_netplay_supported(&host, 0));
    }

    #[test]
    fn cheevos_groups_and_caches() {
        let host = model(
            false,
            vec![
                System {
                    name: b"arcade".to_vec(),
                    cache: -1,
                    ..System::default()
                },
                System {
                    name: b"arcade\0x".to_vec(),
                    cache: -1,
                    ..System::default()
                },
            ],
        );
        assert!(is_cheevos_supported(&host, 0, -1));

        let host = model(
            true,
            vec![System {
                name: b"arcade".to_vec(),
                collection: true,
                cache: 1,
                ..System::default()
            }],
        );
        assert!(!is_cheevos_supported(&host, 0, 1));
        assert!(host.calls.borrow().is_empty());

        let host = model(
            false,
            vec![
                System {
                    name: b"group".to_vec(),
                    group: true,
                    cache: -1,
                    ..System::default()
                },
                System {
                    name: b"snes".to_vec(),
                    env_group: Some(b"group".to_vec()),
                    cache: -1,
                    ..System::default()
                },
                System {
                    name: b"other".to_vec(),
                    env_group: None,
                    cache: -1,
                    ..System::default()
                },
            ],
        );
        assert!(is_cheevos_supported(&host, 0, -1));
        let calls = host.calls.borrow();
        assert!(calls.contains(&"cache:0".to_string()));
        assert!(calls.contains(&"cache:1".to_string()));
        assert!(calls.contains(&"child:1".to_string()));
        assert!(!calls.contains(&"child:2".to_string()));
        drop(calls);

        host.systems.borrow_mut()[0].cache = 0;
        host.calls.borrow_mut().clear();
        assert!(!is_cheevos_supported(&host, 0, 0));
        assert!(host.calls.borrow().is_empty());
    }
}
