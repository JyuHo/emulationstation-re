//! What the driver was last told, to say it only when it changes.

use super::api::{name, Gl, Place};

#[derive(Clone, Copy, Debug, Default)]
pub struct State {
    is_blending: Option<bool>,
    blend: Option<[u32; 2]>,
    is_cut: Option<bool>,
    scissor: Option<Place>,
    viewport: Option<Place>,
}

/// In the order of `Renderer::Blend::Factor`.
const FACTORS: [u32; 10] = [
    name::ZERO,
    name::ONE,
    name::SRC_COLOR,
    name::ONE_MINUS_SRC_COLOR,
    name::SRC_ALPHA,
    name::ONE_MINUS_SRC_ALPHA,
    name::DST_COLOR,
    name::ONE_MINUS_DST_COLOR,
    name::DST_ALPHA,
    name::ONE_MINUS_DST_ALPHA,
];

/// How what is drawn is mixed with what is there: the factors of the colors that come and of those that are there, as in
/// `Renderer::Blend::Factor`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Blend {
    pub source: u32,
    pub destination: u32,
}

impl Blend {
    pub const ALPHA: Self = Self {
        source: 4,
        destination: 5,
    };
    /// Takes the color away from what is there.
    pub const ERASE: Self = Self {
        source: 0,
        destination: 3,
    };
    pub const ADD: Self = Self {
        source: Self::ONE,
        destination: Self::ONE,
    };
    const ONE: u32 = 1;

    /// None when the colors only replace those that are there.
    pub fn factors(self) -> Option<[u32; 2]> {
        let factor = |index| *FACTORS.get(index as usize).unwrap_or(&name::ZERO);
        (self.source != Self::ONE && self.destination != Self::ONE)
            .then(|| [factor(self.source), factor(self.destination)])
    }
}

impl State {
    /// A new context: nothing is known.
    pub fn new(gl: &impl Gl) -> Self {
        let mut state = Self::default();
        state.set_blend(gl, None);
        state.set_scissor(gl, None);
        state
    }

    pub fn set_blend(&mut self, gl: &impl Gl, factors: Option<[u32; 2]>) {
        if self.is_blending != Some(factors.is_some()) {
            gl.enable(name::BLEND, factors.is_some());
            self.is_blending = Some(factors.is_some());
        }
        if let Some([source, destination]) = factors.filter(|_| self.blend != factors) {
            gl.blend(source, destination);
            self.blend = factors;
        }
    }

    pub fn set_scissor(&mut self, gl: &impl Gl, place: Option<Place>) {
        if let Some(changed) = place.filter(|_| self.scissor != place) {
            gl.scissor(changed);
            self.scissor = place;
        }
        if self.is_cut != Some(place.is_some()) {
            gl.enable(name::SCISSOR_TEST, place.is_some());
            self.is_cut = Some(place.is_some());
        }
    }

    pub fn set_viewport(&mut self, gl: &impl Gl, place: Place) {
        if self.viewport != Some(place) {
            gl.viewport(place);
            self.viewport = Some(place);
        }
    }

    /// Goes back to the blending and to the scissor of another moment.
    pub fn restore(&mut self, gl: &impl Gl, before: &Self) {
        self.set_blend(
            gl,
            before.blend.filter(|_| before.is_blending == Some(true)),
        );
        self.set_scissor(gl, before.scissor.filter(|_| before.is_cut == Some(true)));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn blends_only_when_the_colors_are_mixed() {
        let alpha = [name::SRC_ALPHA, name::ONE_MINUS_SRC_ALPHA];
        assert_eq!(Blend::ALPHA.factors(), Some(alpha));
        let factors = |source, destination| {
            let blend = Blend {
                source,
                destination,
            };
            blend.factors()
        };
        assert_eq!(factors(1, 5), None);
        assert_eq!(factors(4, 1), None);
        assert_eq!(factors(0, 99), Some([name::ZERO, name::ZERO]));
    }
}
