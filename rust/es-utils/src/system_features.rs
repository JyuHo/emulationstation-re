//! The features and the options that the files `es_features*.cfg` give to an emulator, a core and a system.

/// The netplay option of `EmulatorFeatures::Features`.
pub const NETPLAY: u32 = 512;

/// A set of features, for one system or for an emulator.
#[derive(Clone, Copy)]
pub struct SystemSet<'a> {
    pub name: &'a [u8],
    pub flags: u32,
    /// A token for the list of options that C++ copies when the set is used.
    pub custom: usize,
}

pub struct CoreSet<'a> {
    pub name: &'a [u8],
    pub flags: u32,
    pub custom: usize,
    pub systems: Vec<SystemSet<'a>>,
}

pub struct EmulatorSet<'a> {
    pub name: &'a [u8],
    pub flags: u32,
    pub custom: usize,
    pub systems: Vec<SystemSet<'a>>,
    pub cores: Vec<CoreSet<'a>>,
}

pub struct RuntimeEmulator<'a> {
    pub name: &'a [u8],
    pub cores: Vec<&'a [u8]>,
}

/// What an emulator gets from the custom features for the games of one system.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct AppliedEmulator {
    pub flags: u32,
    pub customs: Vec<usize>,
    pub cores: Vec<AppliedCore>,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct AppliedCore {
    pub flags: u32,
    pub netplay: bool,
    pub customs: Vec<usize>,
}

fn matching<'a, 'b>(
    sets: &'b [SystemSet<'a>],
    system_name: &'b [u8],
) -> impl Iterator<Item = &'b SystemSet<'a>> + 'b {
    sets.iter().filter(move |set| set.name == system_name)
}

/// The features of each emulator and core of a system, in the order of `runtime`. The sets are the emulator entries of
/// `CustomFeatures::EmulatorFeatures`: an emulator named `lr-*` is the one named `libretro`. A standalone emulator
/// without cores takes the options of the core of its own name.
pub fn apply(
    system_name: &[u8],
    runtime: &[RuntimeEmulator],
    custom: &[EmulatorSet],
) -> Vec<AppliedEmulator> {
    runtime
        .iter()
        .map(|emulator| {
            let lookup = match emulator.name.strip_prefix(b"lr-") {
                Some(_) => &b"libretro"[..],
                None => emulator.name,
            };
            let mut applied = AppliedEmulator::default();
            let found = custom.iter().find(|other| other.name == lookup);
            let Some(found) = found else {
                applied.cores = (0..emulator.cores.len())
                    .map(|_| AppliedCore::default())
                    .collect();
                return applied;
            };
            applied.flags = found.flags;
            applied.customs.push(found.custom);
            for set in matching(&found.systems, system_name) {
                applied.flags |= set.flags;
                applied.customs.push(set.custom);
            }
            if emulator.cores.is_empty() {
                for core in found.cores.iter().filter(|core| core.name == emulator.name) {
                    applied.flags |= core.flags;
                    applied.customs.push(core.custom);
                    for set in matching(&core.systems, system_name) {
                        applied.flags |= set.flags;
                        applied.customs.push(set.custom);
                    }
                }
            }
            for core_name in &emulator.cores {
                let mut core_applied = AppliedCore::default();
                for core in found.cores.iter().filter(|core| core.name == *core_name) {
                    core_applied.flags |= core.flags;
                    core_applied.customs.push(core.custom);
                    for set in matching(&core.systems, system_name) {
                        core_applied.flags |= set.flags;
                        core_applied.customs.push(set.custom);
                    }
                    core_applied.netplay = (core_applied.flags & NETPLAY) == NETPLAY;
                }
                applied.cores.push(core_applied);
            }
            applied
        })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn set(name: &'static [u8], flags: u32, custom: usize) -> SystemSet<'static> {
        SystemSet {
            name,
            flags,
            custom,
        }
    }

    #[test]
    fn merges_flags_and_custom_options() {
        let custom = [
            EmulatorSet {
                name: b"libretro",
                flags: 1,
                custom: 10,
                systems: vec![set(b"nes", 2, 11), set(b"snes", 4, 12)],
                cores: vec![
                    CoreSet {
                        name: b"nestopia",
                        flags: 8,
                        custom: 20,
                        systems: vec![set(b"nes", 16, 21)],
                    },
                    CoreSet {
                        name: b"snes9x",
                        flags: NETPLAY,
                        custom: 30,
                        systems: vec![set(b"nes", 32, 31)],
                    },
                ],
            },
            EmulatorSet {
                name: b"dolphin",
                flags: 64,
                custom: 40,
                systems: vec![set(b"gc", 128, 41)],
                cores: vec![CoreSet {
                    name: b"dolphin",
                    flags: 256,
                    custom: 50,
                    systems: vec![],
                }],
            },
        ];
        let runtime = [
            RuntimeEmulator {
                name: b"lr-nestopia",
                cores: vec![b"nestopia", b"snes9x"],
            },
            RuntimeEmulator {
                name: b"libretro",
                cores: vec![b"snes9x"],
            },
            RuntimeEmulator {
                name: b"dolphin",
                cores: vec![],
            },
            RuntimeEmulator {
                name: b"other",
                cores: vec![b"core"],
            },
        ];
        let applied = apply(b"nes", &runtime, &custom);
        assert_eq!(applied[0].flags, 1 | 2);
        assert_eq!(applied[0].customs, [10, 11]);
        assert_eq!(applied[0].cores[0].flags, 8 | 16);
        assert_eq!(applied[0].cores[0].customs, [20, 21]);
        assert!(!applied[0].cores[0].netplay);
        assert_eq!(applied[0].cores[1].flags, NETPLAY | 32);
        assert_eq!(applied[0].cores[1].customs, [30, 31]);
        assert!(applied[0].cores[1].netplay);

        assert_eq!(
            applied[1],
            AppliedEmulator {
                flags: 1 | 2,
                customs: vec![10, 11],
                cores: vec![AppliedCore {
                    flags: NETPLAY | 32,
                    netplay: true,
                    customs: vec![30, 31],
                }],
            }
        );
        assert_eq!(applied[2].flags, 64 | 256);
        assert_eq!(applied[2].customs, [40, 50]);
        assert!(applied[2].cores.is_empty());
        assert_eq!(
            applied[3],
            AppliedEmulator {
                cores: vec![AppliedCore::default()],
                ..AppliedEmulator::default()
            }
        );
    }

    #[test]
    fn standalone_emulator_takes_its_core_of_the_same_name() {
        let custom = [EmulatorSet {
            name: b"dolphin",
            flags: 1,
            custom: 2,
            systems: vec![set(b"gc", 4, 3)],
            cores: vec![CoreSet {
                name: b"dolphin",
                flags: 8,
                custom: 9,
                systems: vec![set(b"gc", 16, 10), set(b"wii", 32, 11)],
            }],
        }];
        let runtime = [RuntimeEmulator {
            name: b"dolphin",
            cores: vec![],
        }];
        let applied = apply(b"gc", &runtime, &custom);
        assert_eq!(applied[0].flags, 1 | 4 | 8 | 16);
        assert_eq!(applied[0].customs, [2, 3, 9, 10]);
    }
}
