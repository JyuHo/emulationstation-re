//! The options of the emulators: the files `es_features*.cfg`.

use crate::list::List;
use crate::text::Text;
use es_utils::emulator_features::{self as features, Features};
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

/// Adds the options of another document to the ones of `tree`.
#[no_mangle]
pub extern "C" fn es_features_merge(tree: &mut Tree, list: u32, other: &Tree, other_list: u32) {
    features::merge(tree, list, other, other_list);
}

#[repr(C)]
pub struct Choice {
    name: Text,
    value: Text,
}

#[repr(C)]
pub struct Feature {
    name: Text,
    value: Text,
    description: Text,
    submenu: Text,
    preset: Text,
    preset_parameters: Text,
    group: Text,
    required_setting: Text,
    choices: List<Choice>,
    order: i32,
}

#[repr(u8)]
#[derive(Clone, Copy)]
pub enum Owner {
    Shared,
    Global,
    Emulator,
    /// Of the last emulator, as the next ones
    EmulatorSystem,
    Core,
    /// Of the last core
    CoreSystem,
}

#[repr(C)]
pub struct Set {
    name: Text,
    features: List<Feature>,
    flags: u32,
    owner: Owner,
}

type AddSet = unsafe extern "C" fn(out: *mut c_void, set: &Set);

/// # Safety
/// `add` accepts `out`, and copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_features_read(tree: &Tree, list: u32, out: *mut c_void, add: AddSet) {
    let give = |owner, name: &[u8], flags, options: &[features::Feature]| {
        let choices: Vec<_> = options.iter().map(choices).collect();
        let options: Vec<_> = options.iter().zip(&choices).map(view).collect();
        let set = Set {
            name: name.into(),
            features: options[..].into(),
            flags,
            owner,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &set) }
    };
    let give_set = |owner, set: &features::Set| give(owner, &set.name, set.flags, &set.features);

    let all = Features::read(tree, list);
    give(Owner::Shared, b"", 0, &all.shared);
    give(Owner::Global, b"", 0, &all.global);
    for emulator in all.emulators.values() {
        give_set(Owner::Emulator, &emulator.set);
        emulator
            .systems
            .iter()
            .for_each(|set| give_set(Owner::EmulatorSystem, set));
        for core in &emulator.cores {
            give_set(Owner::Core, &core.set);
            core.systems
                .iter()
                .for_each(|set| give_set(Owner::CoreSystem, set));
        }
    }
}

fn choices(feature: &features::Feature) -> Vec<Choice> {
    let choices = feature.choices.iter().map(|choice| Choice {
        name: choice.name[..].into(),
        value: choice.value[..].into(),
    });
    choices.collect()
}

fn view((feature, choices): (&features::Feature, &Vec<Choice>)) -> Feature {
    Feature {
        name: feature.name[..].into(),
        value: feature.value[..].into(),
        description: feature.description[..].into(),
        submenu: feature.submenu[..].into(),
        preset: feature.preset[..].into(),
        preset_parameters: feature.preset_parameters[..].into(),
        group: feature.group[..].into(),
        required_setting: feature.required_setting[..].into(),
        choices: choices[..].into(),
        order: feature.order,
    }
}
