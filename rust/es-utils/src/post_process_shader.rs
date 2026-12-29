//! The screen shaders of the themes: the path of the shader, its parameters and when it changes what is on the screen.

use std::collections::BTreeMap;

/// Names that stay properties of the component, and never go to the shader.
const NOT_PARAMETERS: [&[u8]; 5] = [b"pos", b"path", b"size", b"zIndex", b"visible"];

/// The value that says that the renderer kept no texture: `(unsigned int)-1` in C++.
pub const NO_TEXTURE: u32 = u32::MAX;

/// What the shader is given.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct PostProcessShader {
    path: Vec<u8>,
    /// Every string property of the theme, in the order of their names.
    parameters: BTreeMap<Vec<u8>, Vec<u8>>,
}

/// One property of an element of a theme.
#[derive(Clone, Copy, Debug)]
pub struct ThemeProperty<'a> {
    pub name: &'a [u8],
    /// Whether its type is String.
    pub is_string: bool,
    /// Its string value. Given for `path` even when its type is not String, as C++ reads it.
    pub text: &'a [u8],
}

/// What a frame does with the shader.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Action {
    /// Nothing is drawn.
    Skip,
    /// The shader changes the screen directly.
    Apply,
    /// The shader is kept in a texture, or the children are drawn without it.
    Capture,
}

/// What `render` has to do.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Plan {
    pub action: Action,
    /// Whether the debug rectangle is drawn before the shader.
    pub draw_debug: bool,
}

impl PostProcessShader {
    /// The path of the shader, empty when it has none.
    pub fn path(&self) -> &[u8] {
        &self.path
    }

    /// The parameters of the shader, as their names and values.
    pub fn parameters(&self) -> impl Iterator<Item = (&[u8], &[u8])> {
        self.parameters
            .iter()
            .map(|(name, value)| (name.as_slice(), value.as_slice()))
    }

    /// Takes the path and the string parameters of an element of a theme. The other parameters stay.
    pub fn apply_theme(&mut self, properties: &[ThemeProperty<'_>]) {
        for property in properties {
            if property.name == b"path" {
                self.path = property.text.to_vec();
                continue;
            }
            if NOT_PARAMETERS.contains(&property.name) || !property.is_string {
                continue;
            }
            self.parameters
                .insert(property.name.to_vec(), property.text.to_vec());
        }
    }

    /// The value of a property that belongs to this component, or None to ask the one of a GuiComponent.
    pub fn get_property(&self, name: &[u8]) -> Option<&[u8]> {
        if name == b"path" {
            return Some(&self.path);
        }
        if !NOT_PARAMETERS.contains(&name) {
            if let Some(value) = self.parameters.get(name) {
                return Some(value);
            }
        }
        None
    }

    /// Takes a property that belongs to this component. False when it is for a GuiComponent.
    pub fn set_property(&mut self, name: &[u8], is_string: bool, value: &[u8]) -> bool {
        if !is_string {
            return false;
        }
        if name == b"path" {
            self.path = value.to_vec();
            return true;
        }
        if NOT_PARAMETERS.contains(&name) {
            return false;
        }
        self.parameters.insert(name.to_vec(), value.to_vec());
        true
    }

    /// Whether `render` has something to do: the component is visible and has a shader path.
    pub fn should_render(&self, is_visible: bool) -> bool {
        is_visible && !self.path.is_empty()
    }

    /// What `render` does once the component is known to be on the screen.
    pub fn plan(
        &self,
        is_on_screen: bool,
        clip_rect: [f32; 4],
        is_launch_transition_running: bool,
        is_debug_image: bool,
    ) -> Plan {
        if !is_on_screen {
            return Plan {
                action: Action::Skip,
                draw_debug: false,
            };
        }
        let has_clip_rect = clip_rect != [0.0; 4];
        Plan {
            action: if has_clip_rect && !is_launch_transition_running {
                Action::Capture
            } else {
                Action::Apply
            },
            draw_debug: is_debug_image,
        }
    }
}

/// Whether the texture number that the renderer left is one that it kept, as `textureId != (unsigned int)-1`.
pub fn has_texture(texture_id: u32) -> bool {
    texture_id != NO_TEXTURE
}

#[cfg(test)]
mod tests {
    use super::*;

    fn property<'a>(name: &'a [u8], is_string: bool, text: &'a [u8]) -> ThemeProperty<'a> {
        ThemeProperty {
            name,
            is_string,
            text,
        }
    }

    fn parameters(shader: &PostProcessShader) -> BTreeMap<Vec<u8>, Vec<u8>> {
        shader
            .parameters()
            .map(|(name, value)| (name.to_vec(), value.to_vec()))
            .collect()
    }

    #[test]
    fn a_new_shader_draws_nothing() {
        let shader = PostProcessShader::default();
        assert!(shader.path().is_empty());
        assert_eq!(parameters(&shader), BTreeMap::new());
        assert!(!shader.should_render(true));
        assert!(!shader.should_render(false));
        assert_eq!(shader.get_property(b"path"), Some(b"".as_slice()));
        assert_eq!(shader.get_property(b"strength"), None);
    }

    #[test]
    fn a_theme_gives_the_path_and_the_string_parameters() {
        let mut shader = PostProcessShader::default();
        shader.apply_theme(&[
            property(b"pos", true, b"ignored"),
            property(b"size", true, b"ignored"),
            property(b"zIndex", true, b"ignored"),
            property(b"visible", true, b"ignored"),
            property(b"path", false, b"effect.glslp"),
            property(b"strength", true, b"1.5"),
            property(b"blur", true, b""),
            property(b"tint", false, b"not a string"),
            property(b"caf\xe9", true, b"valeur\xff"),
        ]);

        assert_eq!(shader.path(), b"effect.glslp");
        let expected = BTreeMap::from([
            (b"blur".to_vec(), b"".to_vec()),
            (b"caf\xe9".to_vec(), b"valeur\xff".to_vec()),
            (b"strength".to_vec(), b"1.5".to_vec()),
        ]);
        assert_eq!(parameters(&shader), expected);
        assert_eq!(shader.get_property(b"strength"), Some(b"1.5".as_slice()));
        assert_eq!(shader.get_property(b"blur"), Some(b"".as_slice()));
        assert_eq!(shader.get_property(b"tint"), None);
        assert_eq!(shader.get_property(b"pos"), None);
        assert!(shader.should_render(true));
    }

    #[test]
    fn a_second_theme_keeps_what_it_does_not_give() {
        let mut shader = PostProcessShader::default();
        shader.apply_theme(&[
            property(b"path", true, b"first.glslp"),
            property(b"strength", true, b"1.5"),
            property(b"blur", true, b"2"),
        ]);
        shader.apply_theme(&[
            property(b"strength", true, b"3"),
            property(b"other", true, b"x"),
        ]);

        assert_eq!(shader.path(), b"first.glslp");
        assert_eq!(
            parameters(&shader),
            BTreeMap::from([
                (b"strength".to_vec(), b"3".to_vec()),
                (b"blur".to_vec(), b"2".to_vec()),
                (b"other".to_vec(), b"x".to_vec()),
            ])
        );

        shader.apply_theme(&[property(b"path", true, b"")]);
        assert_eq!(shader.path(), b"");
        assert!(!shader.should_render(true));
    }

    #[test]
    fn properties_are_the_path_then_the_parameters_else_the_base() {
        let mut shader = PostProcessShader::default();
        assert_eq!(shader.get_property(b"path"), Some(b"".as_slice()));
        assert_eq!(shader.get_property(b"pos"), None);
        assert_eq!(shader.get_property(b"size"), None);
        assert_eq!(shader.get_property(b"zIndex"), None);
        assert_eq!(shader.get_property(b"visible"), None);
        assert_eq!(shader.get_property(b"x"), None);

        assert!(shader.set_property(b"path", true, b"a.glsl"));
        assert_eq!(shader.path(), b"a.glsl");
        assert_eq!(shader.get_property(b"path"), Some(b"a.glsl".as_slice()));
        assert_eq!(shader.get_property(b"strength"), None);

        assert!(shader.set_property(b"strength", true, b"2"));
        assert!(shader.set_property(b"strength", true, b""));
        assert!(shader.set_property(b"caf\xe9", true, b"v\xff"));
        assert!(shader.set_property(b"x", true, b"5"));
        assert_eq!(shader.get_property(b"strength"), Some(b"".as_slice()));
        assert_eq!(shader.get_property(b"caf\xe9"), Some(b"v\xff".as_slice()));
        assert_eq!(shader.get_property(b"x"), Some(b"5".as_slice()));
        assert_eq!(
            parameters(&shader),
            BTreeMap::from([
                (b"caf\xe9".to_vec(), b"v\xff".to_vec()),
                (b"strength".to_vec(), b"".to_vec()),
                (b"x".to_vec(), b"5".to_vec()),
            ])
        );

        // Values that are not strings, and the names of the component, go to the base component
        assert!(!shader.set_property(b"path", false, b"other.glsl"));
        assert!(!shader.set_property(b"strength", false, b"9"));
        assert!(!shader.set_property(b"pos", true, b"0.5"));
        assert!(!shader.set_property(b"size", true, b"1"));
        assert!(!shader.set_property(b"zIndex", true, b"2"));
        assert!(!shader.set_property(b"visible", true, b"true"));
        assert_eq!(shader.path(), b"a.glsl");
        assert_eq!(shader.get_property(b"strength"), Some(b"".as_slice()));
        assert_eq!(shader.get_property(b"pos"), None);
        assert_eq!(shader.get_property(b"size"), None);
        assert_eq!(shader.get_property(b"zIndex"), None);
        assert_eq!(shader.get_property(b"visible"), None);
    }

    #[test]
    fn render_skips_hidden_or_empty_shaders() {
        let mut shader = PostProcessShader::default();
        assert!(!shader.should_render(true));
        shader.set_property(b"path", true, b"effect.glsl");
        assert!(shader.should_render(true));
        assert!(!shader.should_render(false));
    }

    #[test]
    fn a_clip_keeps_the_shader_in_a_texture_except_in_a_transition() {
        let mut shader = PostProcessShader::default();
        shader.set_property(b"path", true, b"effect.glsl");
        let skip = Plan {
            action: Action::Skip,
            draw_debug: false,
        };
        assert_eq!(shader.plan(false, [0.0; 4], false, true), skip);
        assert_eq!(
            shader.plan(true, [0.0; 4], false, true),
            Plan {
                action: Action::Apply,
                draw_debug: true,
            }
        );
        assert_eq!(
            shader.plan(true, [-0.0; 4], false, false),
            Plan {
                action: Action::Apply,
                draw_debug: false,
            }
        );
        assert_eq!(
            shader.plan(true, [1.0, 0.0, 0.0, 0.0], true, false),
            Plan {
                action: Action::Apply,
                draw_debug: false,
            }
        );
        assert_eq!(
            shader.plan(true, [0.0, 2.0, 0.0, 0.0], false, true),
            Plan {
                action: Action::Capture,
                draw_debug: true,
            }
        );
        assert_eq!(
            shader.plan(true, [f32::NAN, 0.0, 0.0, 0.0], false, false),
            Plan {
                action: Action::Capture,
                draw_debug: false,
            }
        );
    }

    #[test]
    fn the_texture_is_the_one_that_is_not_the_empty_mark() {
        assert!(!has_texture(u32::MAX));
        assert!(has_texture(0));
        assert!(has_texture(1));
        assert!(has_texture(0xFFFF_FFFE));
    }
}
