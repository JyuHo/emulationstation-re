//! Which emulator and which core start a game, and what they can do.

/// A core of an emulator.
#[derive(Clone, Copy)]
pub struct Core<'a> {
    pub name: &'a [u8],
    /// The command that starts a game, empty for the one of the emulator.
    pub command: &'a [u8],
    /// One bit for each one.
    pub features: u32,
    pub has_netplay: bool,
    pub is_default: bool,
}

/// An emulator of a system.
pub struct Emulator<'a> {
    pub name: &'a [u8],
    /// Empty for the command of the system.
    pub command: &'a [u8],
    pub features: u32,
    pub cores: Vec<Core<'a>>,
}

const NONE: &[u8] = b"";

/// Whether the user let ES choose.
fn is_auto(name: &[u8]) -> bool {
    matches!(name, b"" | b"auto")
}

/// The emulators with this name: a file can have the same one twice.
fn named<'l, 'a>(
    emulators: &'l [Emulator<'a>],
    name: &'l [u8],
) -> impl Iterator<Item = &'l Emulator<'a>> {
    emulators
        .iter()
        .filter(move |emulator| emulator.name == name)
}

fn cores<'l, 'a>(
    emulators: &'l [Emulator<'a>],
    emulator: &'l [u8],
    core: &'l [u8],
) -> impl Iterator<Item = &'l Core<'a>> {
    named(emulators, emulator)
        .flat_map(|emulator| &emulator.cores)
        .filter(move |item| item.name == core)
}

/// The emulator that the user chose for a game, empty if there is none or if it is gone.
pub fn game_emulator<'a>(emulators: &[Emulator], chosen: &'a [u8]) -> &'a [u8] {
    let is_there = !is_auto(chosen) && named(emulators, chosen).next().is_some();
    if is_there {
        chosen
    } else {
        NONE
    }
}

/// The core that the user chose for a game that starts with `emulator`, empty if there is none or if it is gone.
pub fn game_core<'a>(emulators: &[Emulator], emulator: &[u8], chosen: &'a [u8]) -> &'a [u8] {
    let is_there = !is_auto(chosen) && !emulator.is_empty();
    if is_there && cores(emulators, emulator, chosen).next().is_some() {
        chosen
    } else {
        NONE
    }
}

/// The emulator of the default core, or the first one.
pub fn default_emulator<'a>(emulators: &[Emulator<'a>]) -> &'a [u8] {
    let has_default = |emulator: &&Emulator| emulator.cores.iter().any(|core| core.is_default);
    let default = emulators.iter().find(has_default);
    default
        .or(emulators.first())
        .map_or(NONE, |emulator| emulator.name)
}

/// The default core of an emulator, or its first one. Of the default emulator if none is given.
pub fn default_core<'a>(emulators: &[Emulator<'a>], emulator: &[u8]) -> &'a [u8] {
    let emulator = if is_auto(emulator) {
        default_emulator(emulators)
    } else {
        emulator
    };
    if emulator.is_empty() {
        return NONE;
    }
    let core = named(emulators, emulator).find_map(|emulator| {
        let default = emulator.cores.iter().find(|core| core.is_default);
        default.or(emulator.cores.first())
    });
    core.map_or(NONE, |core| core.name)
}

/// The emulator that the user chose for a system. If there is none, the default one if it is wanted.
pub fn system_emulator<'a>(
    emulators: &[Emulator<'a>],
    chosen: &'a [u8],
    with_default: bool,
) -> &'a [u8] {
    if named(emulators, chosen).next().is_some() {
        chosen
    } else if with_default {
        default_emulator(emulators)
    } else {
        NONE
    }
}

/// The core of a system. Without a choice of the user, the default one of the emulator that the user chose, or of the
/// default emulator if it is wanted.
pub fn system_core<'a>(
    emulators: &[Emulator<'a>],
    chosen_emulator: &'a [u8],
    chosen: &'a [u8],
    with_default: bool,
) -> &'a [u8] {
    let emulator = system_emulator(emulators, chosen_emulator, true);
    let is_there = !is_auto(chosen) && cores(emulators, emulator, chosen).next().is_some();
    if is_there {
        return chosen;
    }
    let is_chosen = !system_emulator(emulators, chosen_emulator, false).is_empty();
    if is_chosen || with_default {
        default_core(emulators, emulator)
    } else {
        NONE
    }
}

/// The command that starts a game, empty for the one of the system.
pub fn command<'a>(emulators: &[Emulator<'a>], emulator: &[u8], core: &[u8]) -> &'a [u8] {
    let command = named(emulators, emulator).find_map(|emulator| {
        let cores = emulator.cores.iter().filter(|item| item.name == core);
        let mut commands = cores.map(|core| core.command).chain([emulator.command]);
        commands.find(|command| !command.is_empty())
    });
    command.unwrap_or(NONE)
}

fn has(features: u32, wanted: u32) -> bool {
    features & wanted == wanted
}

/// Whether an emulator or its core has a feature, `None` if the system does not have this emulator.
pub fn supports(emulators: &[Emulator], emulator: &[u8], core: &[u8], wanted: u32) -> Option<bool> {
    let emulator = named(emulators, emulator).next()?;
    let mut cores = emulator.cores.iter().filter(|item| item.name == core);
    Some(cores.any(|core| has(core.features, wanted)) || has(emulator.features, wanted))
}

/// Whether games can be played online with a core.
pub fn has_netplay(emulators: &[Emulator], emulator: &[u8], core: &[u8]) -> bool {
    let core = cores(emulators, emulator, core).next();
    core.is_some_and(|core| core.has_netplay)
}

/// Whether a core of the system passes a test.
pub fn any_core(emulators: &[Emulator], test: impl Fn(&Core) -> bool) -> bool {
    let mut cores = emulators.iter().flat_map(|emulator| &emulator.cores);
    cores.any(test)
}

/// The emulators and the cores with a feature, to show them: `mame, libretro/fbneo`.
pub fn names_with(emulators: &[Emulator], wanted: u32) -> Vec<u8> {
    let mut names: Vec<Vec<u8>> = Vec::new();
    for emulator in emulators {
        if has(emulator.features, wanted) {
            names.push(emulator.name.to_vec());
            continue;
        }
        for core in &emulator.cores {
            if has(core.features, wanted) {
                let is_same = core.name == emulator.name;
                let name = [emulator.name, core.name].join(&b'/');
                names.push(if is_same { core.name.to_vec() } else { name });
            }
        }
    }
    names.join(&b", "[..])
}

#[cfg(test)]
mod tests {
    use super::*;

    fn core(name: &str, is_default: bool) -> Core<'_> {
        Core {
            name: name.as_bytes(),
            command: NONE,
            features: 0,
            has_netplay: false,
            is_default,
        }
    }

    fn emulators() -> Vec<Emulator<'static>> {
        let emulator = |name: &'static str, features, cores| Emulator {
            name: name.as_bytes(),
            command: NONE,
            features,
            cores,
        };
        let mut fbneo = core("fbneo", false);
        fbneo.features = 6;
        fbneo.has_netplay = true;
        fbneo.command = b"fbneo %ROM%";
        let mut list = vec![
            emulator("mame", 1, vec![core("mame", false)]),
            emulator("libretro", 0, vec![fbneo, core("mame2003", true)]),
        ];
        list[1].command = b"retroarch %ROM%";
        list
    }

    #[test]
    fn games() {
        let list = emulators();
        assert_eq!(game_emulator(&list, b"mame"), b"mame");
        assert_eq!(game_emulator(&list, b"auto"), b"");
        assert_eq!(game_emulator(&list, b"gone"), b"");
        assert_eq!(game_core(&list, b"libretro", b"fbneo"), b"fbneo");
        assert_eq!(game_core(&list, b"mame", b"fbneo"), b"");
        assert_eq!(game_core(&list, b"", b"fbneo"), b"");
    }

    #[test]
    fn systems() {
        let list = emulators();
        assert_eq!(system_emulator(&list, b"", true), b"libretro");
        assert_eq!(system_emulator(&list, b"gone", false), b"");
        assert_eq!(system_emulator(&list, b"mame", true), b"mame");
        assert_eq!(system_core(&list, b"", b"", true), b"mame2003");
        assert_eq!(system_core(&list, b"", b"", false), b"");
        assert_eq!(system_core(&list, b"", b"fbneo", false), b"fbneo");
        assert_eq!(system_core(&list, b"mame", b"fbneo", false), b"mame");
        assert_eq!(default_core(&list, b"auto"), b"mame2003");
        assert_eq!(default_core(&list, b"gone"), b"");
        assert_eq!(default_emulator(&list[..1]), b"mame");
        assert_eq!(default_emulator(&[]), b"");
        assert_eq!(default_core(&[], b""), b"");
    }

    #[test]
    fn features() {
        let list = emulators();
        assert_eq!(supports(&list, b"mame", b"", 1), Some(true));
        assert_eq!(supports(&list, b"libretro", b"fbneo", 6), Some(true));
        assert_eq!(supports(&list, b"libretro", b"fbneo", 7), Some(false));
        assert_eq!(supports(&list, b"libretro", b"mame2003", 2), Some(false));
        assert_eq!(supports(&list, b"gone", b"", 1), None);
        assert!(has_netplay(&list, b"libretro", b"fbneo"));
        assert!(!has_netplay(&list, b"libretro", b"mame2003"));
        assert!(any_core(&list, |core| core.has_netplay));
        assert!(!any_core(&list[..1], |core| core.has_netplay));
        assert_eq!(names_with(&list, 1), b"mame");
        assert_eq!(names_with(&list, 2), b"libretro/fbneo");
        assert_eq!(names_with(&list, 0), b"mame, libretro");
        assert_eq!(names_with(&list, 8), b"");
    }

    #[test]
    fn commands() {
        let list = emulators();
        assert_eq!(command(&list, b"libretro", b"fbneo"), b"fbneo %ROM%");
        assert_eq!(command(&list, b"libretro", b"gone"), b"retroarch %ROM%");
        assert_eq!(command(&list, b"mame", b"mame"), b"");
    }
}
