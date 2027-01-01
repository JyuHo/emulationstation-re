//! The rules of the views and elements of the themes: the base type and display name of a view,
//! whether an element has the expected type, the component an extra makes and the extras that an
//! import takes.
//!
//! The views, their elements and the components stay in C++, which does the lookups, logs and
//! creates the components; these functions only decide.

/// Where the display name of a view comes from.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DisplayName<'a> {
    /// The view does not exist: its name is shown as it is.
    Name(&'a [u8]),
    /// The view has a display name in the theme.
    Display(&'a [u8]),
    /// The view exists without a display name: its name has to be translated.
    Translate(&'a [u8]),
}

/// `ThemeData::ExtraImportType`: the bits that choose the extras of an import.
pub const WITH_ACTIVATESTORYBOARD: u32 = 1;
pub const WITHOUT_ACTIVATESTORYBOARD: u32 = 2;
pub const PERGAMEEXTRAS: u32 = 4;
pub const ALL_EXTRAS: u32 = WITH_ACTIVATESTORYBOARD | WITHOUT_ACTIVATESTORYBOARD | PERGAMEEXTRAS;

/// The storyboard events that make an element have an activation storyboard.
const ACTIVATION_EVENTS: [&[u8]; 3] = [b"activate", b"activateNext", b"activatePrev"];

/// The base type of a view, or empty when the view does not exist.
pub fn base_type(exists: bool, base_type: &[u8]) -> &[u8] {
    if exists {
        base_type
    } else {
        &[]
    }
}

/// The display name of a view. An existing view with an empty display name is shown with the
/// translation of its name.
pub fn display_name<'a>(exists: bool, view: &'a [u8], display_name: &'a [u8]) -> DisplayName<'a> {
    if !exists {
        DisplayName::Name(view)
    } else if display_name.is_empty() {
        DisplayName::Translate(view)
    } else {
        DisplayName::Display(display_name)
    }
}

/// Whether a view is custom. A missing view is not.
pub fn is_custom_view(exists: bool, is_custom: bool) -> bool {
    exists && is_custom
}

/// What a lookup of an element gives.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Lookup {
    NotFound = 0,
    Mismatch,
    Match,
}

/// Decides what an element lookup gives. A found element matches unless a non-empty expected type
/// is different from its actual type.
pub fn element_lookup(found: bool, actual: &[u8], expected: &[u8]) -> Lookup {
    if !found {
        return Lookup::NotFound;
    }
    if !expected.is_empty() && actual != expected {
        return Lookup::Mismatch;
    }
    Lookup::Match
}

/// Whether an element has the expected type. Both are compared as they are, including empty.
pub fn type_matches(actual: &[u8], expected: &[u8]) -> bool {
    actual == expected
}

/// The component that an extra element makes.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ComponentKind {
    Unknown = 0,
    Component,
    Image,
    Text,
    NinePatch,
    Video,
    ScreenShader,
    StackPanel,
    Clock,
    NetworkIcon,
    BatteryIcon,
    BatteryText,
    WebImage,
    Rating,
    Rectangle,
}

/// The component for the type of a theme element.
pub fn component_kind(kind: &[u8]) -> ComponentKind {
    match kind {
        b"container" | b"control" => ComponentKind::Component,
        b"image" => ComponentKind::Image,
        b"text" => ComponentKind::Text,
        b"ninepatch" => ComponentKind::NinePatch,
        b"video" => ComponentKind::Video,
        b"screenshader" => ComponentKind::ScreenShader,
        b"stackpanel" => ComponentKind::StackPanel,
        b"clock" => ComponentKind::Clock,
        b"networkIcon" => ComponentKind::NetworkIcon,
        b"batteryIcon" => ComponentKind::BatteryIcon,
        b"batteryText" => ComponentKind::BatteryText,
        b"webimage" => ComponentKind::WebImage,
        b"rating" => ComponentKind::Rating,
        b"rectangle" => ComponentKind::Rectangle,
        _ => ComponentKind::Unknown,
    }
}

/// Whether an extra element is imported by `import_type`. `has_storyboard` is only asked when the
/// element is an extra and the flags need to know whether it has an activation storyboard.
pub fn extra_included(
    extra: i32,
    import_type: u32,
    mut has_storyboard: impl FnMut(&[u8]) -> bool,
) -> bool {
    if extra == 0 {
        return false;
    }
    if import_type == ALL_EXTRAS {
        return true;
    }
    let has_activation = ACTIVATION_EVENTS.iter().any(|event| has_storyboard(event));
    if (import_type & WITH_ACTIVATESTORYBOARD) == WITH_ACTIVATESTORYBOARD && has_activation {
        return true;
    }
    if (import_type & WITHOUT_ACTIVATESTORYBOARD) == WITHOUT_ACTIVATESTORYBOARD && !has_activation {
        return true;
    }
    (import_type & PERGAMEEXTRAS) == PERGAMEEXTRAS && extra == 3
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn base_types() {
        let odd = b"a\0b\xff";
        assert_eq!(base_type(true, b"basic"), b"basic");
        assert_eq!(base_type(true, odd), odd);
        assert_eq!(base_type(true, b""), b"");
        assert_eq!(base_type(false, b"basic"), b"");
        assert_eq!(base_type(false, odd), b"");
    }

    #[test]
    fn display_names() {
        assert_eq!(
            display_name(false, b"grid", b"shown"),
            DisplayName::Name(b"grid")
        );
        assert_eq!(
            display_name(false, b"a\0b", b""),
            DisplayName::Name(b"a\0b")
        );
        assert_eq!(
            display_name(true, b"grid", b"shown"),
            DisplayName::Display(b"shown")
        );
        assert_eq!(
            display_name(true, b"grid", b"a\0b"),
            DisplayName::Display(b"a\0b")
        );
        assert_eq!(
            display_name(true, b"grid", b""),
            DisplayName::Translate(b"grid")
        );
        assert_eq!(
            display_name(true, b"\xff\0", b""),
            DisplayName::Translate(b"\xff\0")
        );
    }

    #[test]
    fn custom_views() {
        assert!(!is_custom_view(false, false));
        assert!(!is_custom_view(false, true));
        assert!(!is_custom_view(true, false));
        assert!(is_custom_view(true, true));
    }

    #[test]
    fn lookups() {
        assert_eq!(element_lookup(false, b"text", b"image"), Lookup::NotFound);
        assert_eq!(element_lookup(false, b"text", b"text"), Lookup::NotFound);
        assert_eq!(element_lookup(false, b"text", b""), Lookup::NotFound);
        assert_eq!(element_lookup(true, b"text", b"image"), Lookup::Mismatch);
        assert_eq!(element_lookup(true, b"text", b"text"), Lookup::Match);
        assert_eq!(element_lookup(true, b"text", b""), Lookup::Match);
        assert_eq!(element_lookup(true, b"", b""), Lookup::Match);
        assert_eq!(element_lookup(true, b"", b"text"), Lookup::Mismatch);
        assert_eq!(element_lookup(true, b"a\0b", b"a\0c"), Lookup::Mismatch);
        assert_eq!(element_lookup(true, b"a\0b", b"a\0b"), Lookup::Match);
        assert_eq!(element_lookup(true, b"a\0b", b"a"), Lookup::Mismatch);
    }

    #[test]
    fn type_filters() {
        assert!(type_matches(b"", b""));
        assert!(type_matches(b"text", b"text"));
        assert!(type_matches(b"a\0b\xff", b"a\0b\xff"));
        assert!(!type_matches(b"text", b""));
        assert!(!type_matches(b"", b"text"));
        assert!(!type_matches(b"text", b"Text"));
        assert!(!type_matches(b"a\0b", b"a"));
    }

    #[test]
    fn component_kinds() {
        let known: [(&[u8], ComponentKind); 15] = [
            (b"container", ComponentKind::Component),
            (b"control", ComponentKind::Component),
            (b"image", ComponentKind::Image),
            (b"text", ComponentKind::Text),
            (b"ninepatch", ComponentKind::NinePatch),
            (b"video", ComponentKind::Video),
            (b"screenshader", ComponentKind::ScreenShader),
            (b"stackpanel", ComponentKind::StackPanel),
            (b"clock", ComponentKind::Clock),
            (b"networkIcon", ComponentKind::NetworkIcon),
            (b"batteryIcon", ComponentKind::BatteryIcon),
            (b"batteryText", ComponentKind::BatteryText),
            (b"webimage", ComponentKind::WebImage),
            (b"rating", ComponentKind::Rating),
            (b"rectangle", ComponentKind::Rectangle),
        ];
        for (name, kind) in known {
            assert_eq!(component_kind(name), kind);
        }
        for name in [
            &b""[..],
            b"Text",
            b"IMAGE",
            b"container ",
            b"batteryicon",
            b"unknown",
            b"text\0",
            b"\xff",
        ] {
            assert_eq!(component_kind(name), ComponentKind::Unknown);
        }
    }

    #[test]
    fn extras() {
        let activation = [b"activate".as_slice(), b"activateNext", b"activatePrev"];
        let with = |extra: i32, import_type: u32, has_activation: bool| {
            let mut asked = Vec::new();
            let included = extra_included(extra, import_type, |event| {
                asked.push(event.to_vec());
                has_activation && activation.contains(&event)
            });
            (included, asked)
        };

        for extra in [0, 1, 2, 3, 4, 99, -1] {
            for import_type in 0u32..16 {
                for has_activation in [false, true] {
                    let (included, asked) = with(extra, import_type, has_activation);
                    let expected = if extra == 0 {
                        false
                    } else if import_type == ALL_EXTRAS {
                        true
                    } else {
                        (import_type & WITH_ACTIVATESTORYBOARD != 0 && has_activation)
                            || (import_type & WITHOUT_ACTIVATESTORYBOARD != 0 && !has_activation)
                            || (import_type & PERGAMEEXTRAS != 0 && extra == 3)
                    };
                    assert_eq!(
                        included, expected,
                        "extra {extra} type {import_type} activation {has_activation}"
                    );
                    let should_ask = extra != 0 && import_type != ALL_EXTRAS;
                    assert_eq!(
                        !asked.is_empty(),
                        should_ask,
                        "event queries for extra {extra} type {import_type}"
                    );
                    if should_ask {
                        assert_eq!(asked[0], b"activate", "the order of the event queries");
                    }
                }
            }
        }

        assert!(
            with(3, ALL_EXTRAS, false).0,
            "all extras ignores the storyboards"
        );
        assert!(
            with(3, PERGAMEEXTRAS, false).0,
            "the extras of a game have their number"
        );
        assert!(
            !with(2, PERGAMEEXTRAS, false).0,
            "only extra 3 is kept by PERGAMEEXTRAS"
        );
        assert!(
            !with(1, 8, false).0,
            "an unknown flag does not import an extra"
        );
        let mut asked = 0;
        assert!(extra_included(1, WITH_ACTIVATESTORYBOARD, |event| {
            asked += 1;
            event == b"activate"
        }));
        assert_eq!(asked, 1, "the queries stop at the first event");
    }
}
