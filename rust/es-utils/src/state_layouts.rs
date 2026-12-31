//! Where the emulators write their saved states: what `es_savestates.cfg` says, and what ES knows without it.

use crate::numbers::to_integer;
use crate::xml_tree::{child, children, Tree};
use std::collections::HashMap;

/// The patterns are the ones of `state_names`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Layout {
    /// Empty for the one of `RetroArch` without a file
    pub emulator: Vec<u8>,
    pub core: Vec<u8>,
    /// How a game is named in the files: `rom`, `ps2`...
    pub game_key: Vec<u8>,
    /// With `{{system}}`, `{{emulator}}` and `{{core}}`
    pub directory: Vec<u8>,
    pub file: Vec<u8>,
    pub image: Vec<u8>,
    pub autosave_file: Vec<u8>,
    pub autosave_image: Vec<u8>,
    /// The places of the game, of the slot and of what else there is among the parts of the pattern. 0 is none.
    pub rom_group: i32,
    pub slot_group: i32,
    pub extra_group: i32,
    pub first_slot: i32,
    pub without_extension: bool,
    pub autosave: bool,
    pub incremental: bool,
    /// `RetroArch`, that loads a state from its automatic file
    pub is_retroarch: bool,
}

impl Default for Layout {
    fn default() -> Self {
        Layout {
            emulator: Vec::new(),
            core: Vec::new(),
            game_key: b"rom".to_vec(),
            directory: Vec::new(),
            file: Vec::new(),
            image: Vec::new(),
            autosave_file: Vec::new(),
            autosave_image: Vec::new(),
            rom_group: 1,
            slot_group: 2,
            extra_group: 0,
            first_slot: 0,
            without_extension: true,
            autosave: false,
            incremental: false,
            is_retroarch: false,
        }
    }
}

pub struct Emulator<'a> {
    pub name: &'a [u8],
    pub cores: Vec<&'a [u8]>,
}

pub struct System<'a> {
    pub name: &'a [u8],
    pub default_emulator: &'a [u8],
    pub default_core: &'a [u8],
    pub emulators: Vec<Emulator<'a>>,
}

fn retroarch() -> Layout {
    Layout {
        directory: b"{{system}}".to_vec(),
        file: b"{{romfilename}}.state{{slot}}".to_vec(),
        image: b"{{romfilename}}.state{{slot}}.png".to_vec(),
        autosave_file: b"{{romfilename}}.state.auto".to_vec(),
        autosave_image: b"{{romfilename}}.state.auto.png".to_vec(),
        autosave: true,
        incremental: true,
        is_retroarch: true,
        ..Layout::default()
    }
}

fn known(emulator: &str, game_key: &str, directory: &str, file: &str) -> Layout {
    Layout {
        emulator: emulator.into(),
        game_key: game_key.into(),
        directory: directory.into(),
        file: file.into(),
        without_extension: false,
        incremental: true,
        ..Layout::default()
    }
}

/// The emulators that ES knows
fn all_known() -> [Layout; 7] {
    let pcsx2 = "{{ps2serial}} ({{crc}}).{{slot00}}.p2s";
    [
        Layout {
            core: b"pcsx2".to_vec(),
            slot_group: 3,
            extra_group: 2,
            incremental: false,
            ..known("pcsx2", "ps2", "{{system}}/pcsx2/sstates", pcsx2)
        },
        Layout {
            core: b"dolphin".to_vec(),
            incremental: false,
            autosave: true,
            autosave_file: b"{{dolphinid}}.sav".to_vec(),
            ..known(
                "dolphin",
                "dolphin",
                "dolphin/StateSaves",
                "{{dolphinid}}.s{{slot00}}",
            )
        },
        Layout {
            image: b"{{ps1serial}}_{{slot0}}.sav.png".to_vec(),
            first_slot: 1,
            autosave: true,
            autosave_file: b"{{ps1serial}}_resume.sav".to_vec(),
            autosave_image: b"{{ps1serial}}_resume.sav.png".to_vec(),
            ..known(
                "duckstation",
                "ps1",
                "{{system}}/duckstation",
                "{{ps1serial}}_{{slot0}}.sav",
            )
        },
        Layout {
            image: b"{{pspprefix}}_{{slot0}}.jpg".to_vec(),
            ..known(
                "ppsspp",
                "psp",
                "psp/PPSSPP_STATE",
                "{{pspprefix}}_{{slot0}}.ppst",
            )
        },
        known(
            "mupen64plus",
            "n64prefix",
            "n64",
            "{{n64prefix}}.st{{slot}}",
        ),
        known("mupen64plus", "n64name", "n64", "{{n64name}}.st{{slot}}"),
        Layout {
            first_slot: 1,
            ..known(
                "azahar",
                "3ds",
                "3ds/azahar-emu/states",
                "{{3dsprogramid}}.{{slot2d}}.cst",
            )
        },
    ]
}

/// What the file says of a core
struct Core {
    name: Vec<u8>,
    /// Empty for all of them
    system: Vec<u8>,
    directory: Vec<u8>,
    is_enabled: bool,
}

/// An emulator of the file
struct Described {
    layout: Layout,
    default_core_directory: Vec<u8>,
    cores: Vec<Core>,
    is_enabled: bool,
}

/// An attribute, or the element with this name
fn value(tree: &Tree, node: u32, name: &str) -> Option<Vec<u8>> {
    let attribute = tree.attribute(node, name.as_bytes());
    let text = || child(tree, node, name).map(|child| tree.text(child));
    attribute.or_else(text).map(<[u8]>::to_vec)
}

fn read_core(tree: &Tree, node: u32) -> Option<Core> {
    let value = |name| value(tree, node, name).unwrap_or_default();
    let core = Core {
        name: value("name"),
        system: value("system"),
        directory: value("directory"),
        is_enabled: value("enabled") != b"false",
    };
    let is_useful = !core.is_enabled || !core.directory.is_empty();
    (!core.name.is_empty() && is_useful).then_some(core)
}

fn read_emulator(tree: &Tree, node: u32) -> Option<Described> {
    let emulator = tree.attribute(node, b"name")?.to_vec();
    let find = |name| value(tree, node, name);
    let text = |name| find(name).unwrap_or_default();
    let number = |name, default| find(name).map_or(default, |text| to_integer(&text));
    let is_true = |name| find(name).is_some_and(|text| text == b"true");
    let layout = Layout {
        emulator,
        core: Vec::new(),
        game_key: find("gameKey").unwrap_or_else(|| b"rom".to_vec()),
        directory: find("directory").unwrap_or_else(|| b"{{system}}".to_vec()),
        file: text("file"),
        image: text("image"),
        autosave_file: text("autosave_file"),
        autosave_image: text("autosave_image"),
        rom_group: number("romGroup", 1),
        slot_group: number("slotGroup", 2),
        extra_group: number("extraGroup", 0),
        first_slot: number("firstslot", 0),
        without_extension: find("nofileextension").is_none_or(|text| text == b"true"),
        autosave: is_true("autosave"),
        incremental: is_true("incremental"),
        is_retroarch: false,
    };
    let cores = children(tree, Some(node), "core").into_iter();
    Some(Described {
        layout,
        default_core_directory: text("defaultCoreDirectory"),
        cores: cores.filter_map(|core| read_core(tree, core)).collect(),
        is_enabled: text("enabled") != b"false",
    })
}

impl Described {
    fn has_a_folder_by_core(&self) -> bool {
        let part = b"{{core}}";
        let mut parts = self.layout.directory.windows(part.len());
        parts.any(|other| other == part)
    }

    fn core(&self, name: &[u8], system: &[u8]) -> Option<&Core> {
        let mut cores = self.cores.iter().filter(|core| core.name == name);
        let first = cores.clone().next();
        cores.find(|core| core.system == system).or(first)
    }

    /// None if the player does not want the states of this core
    fn layout_of_core(&self, name: &[u8], is_default: bool, system: &System) -> Option<Layout> {
        let core = self.core(name, system.name);
        if core.is_some_and(|core| !core.is_enabled) {
            return None;
        }
        let mut layout = Layout {
            core: name.to_vec(),
            ..self.layout.clone()
        };
        if let Some(core) = core.filter(|core| !core.directory.is_empty()) {
            layout.directory.clone_from(&core.directory);
        } else if !self.default_core_directory.is_empty() && is_default {
            layout.directory.clone_from(&self.default_core_directory);
        }
        Some(layout)
    }

    fn layouts(&self, emulator: &Emulator, system: &System) -> Vec<Layout> {
        if emulator.cores.is_empty() || !self.has_a_folder_by_core() {
            let mut layout = self.layout.clone();
            if !self.default_core_directory.is_empty() {
                layout.directory.clone_from(&self.default_core_directory);
            }
            return vec![layout];
        }
        let is_default =
            |core: &[u8]| emulator.name == system.default_emulator && core == system.default_core;
        let cores = emulator.cores.iter();
        cores
            .filter_map(|core| self.layout_of_core(core, is_default(core), system))
            .collect()
    }
}

/// The places of the states for the games of a system. `file` is the element `<savestates>`, if the player has one.
pub fn layouts(system: &System, file: Option<(&Tree, u32)>) -> Vec<Layout> {
    let known = all_known();
    let emulators = &system.emulators;
    let Some((tree, list)) = file else {
        let of = |emulator| {
            known
                .iter()
                .filter(move |layout| layout.emulator == emulator)
        };
        let known = emulators.iter().flat_map(|emulator| of(emulator.name));
        return std::iter::once(retroarch()).chain(known.cloned()).collect();
    };

    let described = children(tree, Some(list), "emulator").into_iter();
    let described = described.filter_map(|node| read_emulator(tree, node));
    let described: HashMap<_, _> = described
        .map(|emulator| (emulator.layout.emulator.clone(), emulator))
        .collect();
    let mut layouts = Vec::new();
    for emulator in emulators {
        let found = described.get(emulator.name);
        if let Some(found) = found.filter(|found| found.is_enabled) {
            layouts.extend(found.layouts(emulator, system));
        }
    }
    // the file can be only for RetroArch
    layouts.extend(known.into_iter().filter(|layout| {
        let is_there = emulators.iter().any(|other| other.name == layout.emulator);
        is_there && !described.contains_key(&layout.emulator)
    }));
    layouts
}

/// How a game starts with a state
pub struct Start<'a> {
    /// `NO_SLOT`, `NEW_GAME`, `AUTOSAVE` or a number
    pub slot: i32,
    /// A free one, so the game does not replace a state
    pub next_slot: i32,
    /// The file of the state, or nothing
    pub file: &'a [u8],
    /// The emulator and the core of the state, when the game starts with others
    pub emulator: Option<(&'a [u8], &'a [u8])>,
    pub is_retroarch: bool,
    /// Whether the emulator can use a new slot each time
    pub can_increment: bool,
    /// Whether the player wants it
    pub increments: bool,
    /// Whether the player prefers the last slot when a game starts without a state
    pub uses_current_slot: bool,
}

const NO_SLOT: i32 = -99;
const NEW_GAME: i32 = -2;
const AUTOSAVE: i32 = -1;

/// Changes the word that comes after the first `name` of the command.
fn change_argument(command: &[u8], name: &[u8], value: &[u8]) -> Vec<u8> {
    let Some(place) = command.windows(name.len()).position(|part| part == name) else {
        return command.to_vec();
    };
    let is_space = |byte: &u8| *byte == b' ';
    let (start, rest) = command.split_at(place + name.len());
    let spaces = rest.iter().take_while(|byte| is_space(byte)).count();
    let (spaces, rest) = rest.split_at(spaces);
    let end = rest.iter().position(is_space).unwrap_or(rest.len());
    [start, spaces, value, &rest[end..]].concat()
}

/// The command of the game, with the options for the state
pub fn command(command: &[u8], start: &Start) -> Vec<u8> {
    let mut command = command.to_vec();
    if let Some((emulator, core)) = start.emulator {
        command = change_argument(&command, b"-emulator", emulator);
        command = change_argument(&command, b"-core", core);
    }
    let has_file = !start.file.is_empty();
    let slot = |slot: i32| format!(" -state_slot {slot}").into_bytes();
    let from_file = || [b" -state_file \"", start.file, b"\""].concat();
    let options = match start.slot {
        NO_SLOT => {
            // a game that has states must not replace one of them
            let is_new = start.next_slot > 0 && !start.uses_current_slot && start.can_increment;
            if is_new {
                slot(start.next_slot)
            } else {
                Vec::new()
            }
        }
        NEW_GAME => [b" -autosave 0".to_vec(), slot(start.next_slot)].concat(),
        AUTOSAVE if start.is_retroarch || !has_file => {
            [b" -autosave 1".to_vec(), slot(start.next_slot)].concat()
        }
        AUTOSAVE => [slot(start.next_slot), from_file()].concat(),
        number => {
            let is_next = start.can_increment && start.increments;
            let slot = slot(if is_next { start.next_slot } else { number });
            let from = match (start.is_retroarch, has_file) {
                (true, true) => b" -autosave 1".to_vec(), // the file replaces the automatic one
                (true, false) => Vec::new(),
                (false, _) => from_file(),
            };
            [slot, from].concat()
        }
    };
    command.extend(options);
    command
}

/// A layout can make an automatic state when the game closes.
pub fn supports_auto_save(autosave: &[bool]) -> bool {
    autosave.iter().any(|enabled| *enabled)
}

/// A layout can give a new slot to each state.
pub fn supports_incremental(incremental: &[bool]) -> bool {
    incremental.iter().any(|enabled| *enabled)
}

/// The layouts ES knows without `es_savestates.cfg`, except RetroArch.
pub fn built_in(emulator: &[u8]) -> Vec<Layout> {
    let system = System {
        name: b"",
        default_emulator: b"",
        default_core: b"",
        emulators: vec![Emulator {
            name: emulator,
            cores: Vec::new(),
        }],
    };
    let mut layouts = layouts(&system, None);
    if !layouts.is_empty() {
        layouts.remove(0);
    }
    layouts
}

/// Whether save states are enabled for a system.
pub fn repository_enabled(has_imageviewer: bool, layout_count: usize) -> bool {
    !has_imageviewer && layout_count != 0
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::xml_tree::ROOT;

    fn system() -> System<'static> {
        let emulator = |name, cores: &[&'static [u8]]| Emulator {
            name,
            cores: cores.to_vec(),
        };
        System {
            name: b"psx",
            default_emulator: b"libretro",
            default_core: b"swanstation",
            emulators: vec![
                emulator(
                    b"libretro",
                    &[b"pcsx_rearmed", b"swanstation", b"mednafen_psx"],
                ),
                emulator(b"duckstation", &[]),
                emulator(b"mupen64plus", &[]),
            ],
        }
    }

    fn describe(layouts: &[Layout]) -> Vec<String> {
        let text = |text: &[u8]| String::from_utf8_lossy(text).into_owned();
        let describe = |layout: &Layout| {
            let (emulator, core) = (text(&layout.emulator), text(&layout.core));
            format!("{emulator}/{core} {}", text(&layout.directory))
        };
        layouts.iter().map(describe).collect()
    }

    #[test]
    fn without_a_file() {
        let layouts = layouts(&system(), None);
        assert_eq!(
            describe(&layouts),
            [
                "/ {{system}}",
                "duckstation/ {{system}}/duckstation",
                "mupen64plus/ n64",
                "mupen64plus/ n64"
            ]
        );
        assert!(layouts[0].is_retroarch && layouts[0].without_extension);
        assert_eq!(layouts[1].first_slot, 1);
    }

    #[test]
    fn with_a_file() {
        let text = r#"<savestates>
  <emulator name="libretro" directory="{{system}}/{{core}}" firstslot="2" autosave="true">
    <defaultCoreDirectory>{{system}}</defaultCoreDirectory>
    <core name="pcsx_rearmed" enabled="false"/>
    <core name="mednafen_psx" directory="all"/>
    <core name="mednafen_psx" system="psx" directory="mine"/>
  </emulator>
  <emulator name="duckstation" enabled="false"/>
</savestates>"#;
        let (tree, error) = Tree::parse(text.into(), false);
        assert!(error.is_none());
        let list = child(&tree, ROOT, "savestates").unwrap();
        let layouts = layouts(&system(), Some((&tree, list)));
        assert_eq!(
            describe(&layouts),
            [
                "libretro/swanstation {{system}}",
                "libretro/mednafen_psx mine",
                "mupen64plus/ n64",
                "mupen64plus/ n64"
            ]
        );
        assert_eq!(layouts[0].first_slot, 2);
        assert!(layouts[0].autosave && !layouts[0].incremental);
    }

    #[test]
    fn commands() {
        let start = |slot, is_retroarch| Start {
            slot,
            next_slot: 4,
            file: b"/a b.state",
            emulator: None,
            is_retroarch,
            can_increment: true,
            increments: true,
            uses_current_slot: false,
        };
        let run = |start: Start| {
            let command = command(b"run -emulator a -core  b -rom x", &start);
            let command = String::from_utf8(command).unwrap();
            command.replace("run -emulator a -core  b -rom x", "")
        };
        assert_eq!(run(start(NO_SLOT, true)), " -state_slot 4");
        assert_eq!(run(start(NEW_GAME, true)), " -autosave 0 -state_slot 4");
        assert_eq!(run(start(AUTOSAVE, true)), " -autosave 1 -state_slot 4");
        assert_eq!(
            run(start(AUTOSAVE, false)),
            " -state_slot 4 -state_file \"/a b.state\""
        );
        assert_eq!(run(start(1, true)), " -state_slot 4 -autosave 1");
        let kept = Start {
            increments: false,
            ..start(1, false)
        };
        assert_eq!(run(kept), " -state_slot 1 -state_file \"/a b.state\"");
        let other = Start {
            emulator: Some((b"pcsx2", b"")),
            uses_current_slot: true,
            ..start(NO_SLOT, false)
        };
        assert_eq!(run(other), "run -emulator pcsx2 -core   -rom x");
    }
    #[test]
    fn capabilities_and_built_in_layouts() {
        assert!(supports_auto_save(&[false, true]));
        assert!(!supports_auto_save(&[false, false]));
        assert!(supports_incremental(&[true]));
        assert!(!supports_incremental(&[]));
        assert!(repository_enabled(false, 1));
        assert!(!repository_enabled(true, 1));
        assert!(!repository_enabled(false, 0));
        let built = built_in(b"duckstation");
        assert_eq!(built.len(), 1);
        assert_eq!(built[0].emulator, b"duckstation");
        assert_eq!(built[0].first_slot, 1);
        assert!(built_in(b"unknown").is_empty());
    }
}
