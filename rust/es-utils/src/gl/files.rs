//! The shaders of the themes, read once.

use super::api::{Gl, Host};
use super::program::Program;
use super::{default_shaders, Renderer};
use crate::path::{extension, parent};
use crate::shaders::preset;
use std::collections::BTreeMap;
use std::rc::Rc;

#[derive(Default)]
pub struct Files {
    /// None for those that do not work
    programs: BTreeMap<Vec<u8>, Option<usize>>,
    effects: BTreeMap<Vec<u8>, Rc<Effect>>,
}

/// Programs that are used one after the other.
#[derive(Default)]
pub struct Effect {
    pub programs: Vec<usize>,
    /// The values that the theme can change
    pub parameters: BTreeMap<Vec<u8>, Vec<u8>>,
}

impl<G: Gl, H: Host> Renderer<G, H> {
    pub(super) fn program_of(&mut self, path: &[u8]) -> Option<usize> {
        if path.is_empty() {
            return None;
        }
        if let Some(program) = self.files.programs.get(path) {
            return *program;
        }
        let version = Self::shaders_version(self.is_es);
        let program = Program::load(&self.gl, &self.host, path, version).map(|program| {
            self.programs.push(program);
            self.programs.len() - 1
        });
        self.files.programs.insert(path.to_vec(), program);
        program
    }

    /// A shader, or the list of those of a `.glslp` file.
    pub(super) fn effect_of(&mut self, path: &[u8]) -> Rc<Effect> {
        if let Some(effect) = self.files.effects.get(path) {
            return effect.clone();
        }
        let full = self.host.resource_path(path);
        let effect = if extension(&full, true).eq_ignore_ascii_case(b".glslp") {
            let preset = preset(&self.host.file(&full));
            let folder = parent(&full);
            let programs = preset.shaders.iter().filter_map(|shader| {
                let shader = self.host.resolve(shader, folder);
                self.program_of(&shader)
            });
            Effect {
                programs: programs.collect(),
                parameters: preset.parameters,
            }
        } else {
            Effect {
                programs: self.program_of(&full).into_iter().collect(),
                parameters: BTreeMap::new(),
            }
        };
        let effect = Rc::new(effect);
        self.files.effects.insert(path.to_vec(), effect.clone());
        effect
    }

    pub fn knows_corners(&mut self, shader: &[u8]) -> bool {
        let program = self.program_of(shader).unwrap_or(default_shaders::FULL);
        self.programs[program].knows_corners()
    }
}
