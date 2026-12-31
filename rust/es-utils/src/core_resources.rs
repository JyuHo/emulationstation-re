//! The choices of the resources that stay in C++: the font that a size and a theme ask for, and the
//! options of a picture.

/// The file and the sizes that `Font::get` gives to the shared font.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct FontChoice {
    /// The size that keys the shared font (the scaled size, even when the scale is not used).
    pub size: i32,
    /// The size of the letters; 2 when the requested size is 0.
    pub drawn: i32,
    pub path: Vec<u8>,
}

/// `Font::get(size, path, menuScaling)`.
pub fn font_choice(
    requested: i32,
    scale: f32,
    canonical_path: &[u8],
    default_path: &[u8],
) -> FontChoice {
    let scaled = ((requested as f32) * scale) as i32;
    let asked = if scale > 0.0 { scaled } else { requested };
    let drawn = if asked == 0 { 2 } else { asked };
    let path = if canonical_path.is_empty() {
        default_path.to_vec()
    } else {
        canonical_path.to_vec()
    };
    FontChoice {
        size: scaled,
        drawn,
        path,
    }
}

/// `ThemeFlags::FONT_PATH` and `ThemeFlags::FONT_SIZE` of C++ (`ThemeData.h`).
pub const THEME_FONT_PATH: u32 = 32;
pub const THEME_FONT_SIZE: u32 = 64;

/// What `ThemeData` says of a font of a theme.
#[derive(Clone, Copy, Debug)]
pub struct ThemeFontInput<'a> {
    pub original: Option<(i32, &'a [u8])>,
    pub has_size_property: bool,
    pub has_path_property: bool,
    /// What `elem->has("fontSize")` and `elem->get<float>("fontSize")` gave.
    pub font_size: Option<f32>,
    /// What `elem->has("fontPath")` and `elem->get<std::string>("fontPath")` gave.
    pub font_path: Option<&'a [u8]>,
    pub screen_width: i32,
    pub screen_height: i32,
    pub default_path: &'a [u8],
}

/// The size and the path that a theme asks for, or None when neither property is flagged.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ThemeFont {
    pub size: i32,
    pub path: Vec<u8>,
}

pub fn theme_font(input: &ThemeFontInput) -> Option<ThemeFont> {
    if !input.has_size_property && !input.has_path_property {
        return None;
    }

    let smallest = if input.screen_height < input.screen_width {
        input.screen_height
    } else {
        input.screen_width
    };
    // FONT_SIZE_MEDIUM: (unsigned int)(0.045f * Math::min(height, width))
    let medium = (0.045f32 * smallest as f32) as u32 as i32;

    let (mut size, mut path) = match input.original {
        Some((size, path)) => (size, path.to_vec()),
        None => (medium, input.default_path.to_vec()),
    };

    if input.has_size_property {
        if let Some(font_size) = input.font_size {
            let candidate = (smallest as f32 * font_size) as i32;
            if candidate > 0 {
                size = candidate;
            }
        }
    }

    if input.has_path_property {
        if let Some(font_path) = input.font_path {
            if !font_path.is_empty() {
                path = font_path.to_vec();
            }
        }
    }

    Some(ThemeFont { size, path })
}

/// Whether a picture keeps its pixels and whether a thread reads it later.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TextureOptions {
    pub is_kept: bool,
    pub is_read_later: bool,
}

/// `TextureResource::get`: the files of ES and the pictures that cannot leave memory stay there.
pub fn texture_options(
    dynamic: bool,
    canonical_path: &[u8],
    force_load: bool,
    async_images: bool,
) -> TextureOptions {
    TextureOptions {
        is_kept: !dynamic || canonical_path.first() == Some(&b':'),
        is_read_later: !force_load && async_images,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const DEFAULT: &[u8] = b":/ubuntu_condensed.ttf";

    #[test]
    fn fonts_scale_and_round_the_requested_size() {
        let choice = font_choice(30, 1.0, b"/fonts/a.ttf", DEFAULT);
        assert_eq!(
            choice,
            FontChoice {
                size: 30,
                drawn: 30,
                path: b"/fonts/a.ttf".to_vec()
            }
        );

        // Truncation toward zero when the scale gives decimals.
        let choice = font_choice(30, 1.51, b"/fonts/a.ttf", DEFAULT);
        assert_eq!((choice.size, choice.drawn), (45, 45));
        let choice = font_choice(11, 1.09, b"/fonts/a.ttf", DEFAULT);
        assert_eq!((choice.size, choice.drawn), (11, 11));
        let choice = font_choice(10, 1.05, b"/fonts/a.ttf", DEFAULT);
        assert_eq!((choice.size, choice.drawn), (10, 10));
    }

    #[test]
    fn fonts_keep_the_size_when_the_scale_is_not_positive() {
        // scale <= 0: the requested size is drawn, but the shared key is still size * scale.
        let zero = font_choice(30, 0.0, b"", DEFAULT);
        assert_eq!((zero.size, zero.drawn), (0, 30));
        assert_eq!(zero.path, DEFAULT);

        let negative = font_choice(30, -2.0, b"", DEFAULT);
        assert_eq!((negative.size, negative.drawn), (-60, 30));
        assert_eq!(negative.path, DEFAULT);

        // 0 is replaced by 2 for the letters, but the shared key stays 0.
        let zero_size = font_choice(0, 1.0, b"/f", DEFAULT);
        assert_eq!((zero_size.size, zero_size.drawn), (0, 2));
        let zero_scaled = font_choice(1, 0.4, b"/f", DEFAULT);
        assert_eq!((zero_scaled.size, zero_scaled.drawn), (0, 2));
    }

    #[test]
    fn fonts_use_the_default_path_only_when_the_canonical_one_is_empty() {
        assert_eq!(font_choice(10, 1.0, b"", DEFAULT).path, DEFAULT.to_vec());
        assert_eq!(
            font_choice(10, 1.0, b":/x.ttf", DEFAULT).path,
            b":/x.ttf".to_vec()
        );
        assert_eq!(font_choice(10, 1.0, b"", b"").path, Vec::<u8>::new());
    }

    fn theme_input(original: Option<(i32, &[u8])>) -> ThemeFontInput<'_> {
        ThemeFontInput {
            original,
            has_size_property: true,
            has_path_property: true,
            font_size: None,
            font_path: None,
            screen_width: 1920,
            screen_height: 1080,
            default_path: DEFAULT,
        }
    }

    #[test]
    fn a_theme_without_font_properties_changes_nothing() {
        let mut input = theme_input(Some((20, b"/old.ttf")));
        input.has_size_property = false;
        input.has_path_property = false;
        assert_eq!(theme_font(&input), None);
    }

    #[test]
    fn a_theme_takes_the_defaults_and_the_medium_size() {
        let input = theme_input(None);
        // 0.045 * min(1920, 1080) = 48.6 -> 48
        let result = theme_font(&input).expect("properties are flagged");
        assert_eq!(result.size, 48);
        assert_eq!(result.path, DEFAULT.to_vec());

        // Portrait screens use the width.
        let mut portrait = theme_input(None);
        portrait.screen_width = 600;
        portrait.screen_height = 1200;
        // 0.045 * 600 = 27
        assert_eq!(theme_font(&portrait).expect("flagged").size, 27);

        // An original font keeps its path and size.
        let mut original = theme_input(Some((33, b"/theme/font.ttf")));
        original.screen_width = 640;
        original.screen_height = 480;
        let result = theme_font(&original).expect("flagged");
        assert_eq!(
            (result.size, result.path),
            (33, b"/theme/font.ttf".to_vec())
        );
    }

    #[test]
    fn a_theme_font_size_only_wins_when_it_is_positive() {
        let mut input = theme_input(None);
        input.screen_width = 1080;
        input.screen_height = 1920;
        input.font_size = Some(0.1);
        let result = theme_font(&input).expect("flagged");
        assert_eq!(result.size, 108);

        input.font_size = Some(0.0);
        assert_eq!(theme_font(&input).expect("flagged").size, 48);
        input.font_size = Some(-0.2);
        assert_eq!(theme_font(&input).expect("flagged").size, 48);
        // So small that the truncation gives 0: the size stays.
        input.font_size = Some(0.0001);
        assert_eq!(theme_font(&input).expect("flagged").size, 48);

        // The property flag must be set for fontSize to be read.
        input.font_size = Some(1.0);
        input.has_size_property = false;
        assert_eq!(theme_font(&input).expect("path flagged").size, 48);
    }

    #[test]
    fn a_theme_font_path_only_wins_when_it_is_not_empty() {
        let mut input = theme_input(Some((20, b"/old.ttf")));
        input.font_path = Some(b"/new.ttf");
        assert_eq!(
            theme_font(&input).expect("flagged").path,
            b"/new.ttf".to_vec()
        );

        input.font_path = Some(b"");
        assert_eq!(
            theme_font(&input).expect("flagged").path,
            b"/old.ttf".to_vec()
        );

        input.font_path = Some(b"/new.ttf");
        input.has_path_property = false;
        assert_eq!(
            theme_font(&input).expect("size flagged").path,
            b"/old.ttf".to_vec()
        );

        let mut no_original = theme_input(None);
        no_original.font_path = Some(b"");
        assert_eq!(
            theme_font(&no_original).expect("flagged").path,
            DEFAULT.to_vec()
        );
    }

    #[test]
    fn theme_font_property_flags_match_theme_flags() {
        assert_eq!(THEME_FONT_PATH, 32);
        assert_eq!(THEME_FONT_SIZE, 64);
        assert_eq!(THEME_FONT_PATH & THEME_FONT_SIZE, 0);
    }

    #[test]
    fn pictures_follow_the_dynamic_flag_and_the_resource_prefix() {
        let kept = texture_options(false, b"/home/pic.png", true, false);
        assert_eq!(
            kept,
            TextureOptions {
                is_kept: true,
                is_read_later: false
            }
        );

        // A file of ES starts with ':', whichever character follows.
        for path in [&b":/pic.png"[..], b":pic", b":"] {
            let options = texture_options(true, path, false, true);
            assert!(options.is_kept, "{path:?}");
            assert!(options.is_read_later);
        }

        let options = texture_options(true, b"/home/pic.png", false, true);
        assert!(!options.is_kept);
        assert!(options.is_read_later);

        let forced = texture_options(true, b"/home/pic.png", true, true);
        assert!(!forced.is_kept);
        assert!(!forced.is_read_later);

        let sync = texture_options(true, b"/home/pic.png", false, false);
        assert!(!sync.is_kept);
        assert!(!sync.is_read_later);
    }
}
