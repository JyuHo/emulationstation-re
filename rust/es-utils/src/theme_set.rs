//! The rules of the theme sets: hidden folders, the path of a theme and the chosen set.

/// Whether a folder of themes is skipped because its name starts with a dot.
pub fn hidden(name: &[u8]) -> bool {
    name.starts_with(b".")
}

/// The path of the theme of a system in a theme set.
pub fn theme_path(set_path: &[u8], system: &[u8]) -> Vec<u8> {
    [set_path, b"/", system, b"/theme.xml"].concat()
}

/// The place of the chosen theme set among the names in map order, and whether the setting has to
/// be changed to the first one. None when there is no theme set.
pub fn choose(names: &[&[u8]], selected: &[u8]) -> Option<(usize, bool)> {
    if names.is_empty() {
        return None;
    }
    if let Some(place) = names.iter().position(|name| *name == selected) {
        return Some((place, false));
    }
    Some((0, true))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hidden_names_start_with_a_dot() {
        assert!(hidden(b"."));
        assert!(hidden(b".hidden"));
        assert!(hidden(b".."));
        assert!(hidden(b".a\0b"));
        assert!(!hidden(b""));
        assert!(!hidden(b"a"));
        assert!(!hidden(b"a.b"));
        assert!(!hidden(b"\0."));
        assert!(!hidden(b"\xff."));
    }

    #[test]
    fn the_theme_path_joins_the_set_and_the_system() {
        assert_eq!(
            theme_path(b"/themes/dark", b"snes"),
            b"/themes/dark/snes/theme.xml"
        );
        assert_eq!(theme_path(b"", b""), b"//theme.xml");
        assert_eq!(theme_path(b"a\0b", b"c\0d"), b"a\0b/c\0d/theme.xml");
    }

    #[test]
    fn the_setting_chooses_a_set_or_the_first_one() {
        let names: [&[u8]; 3] = [b"a", b"b", b"c"];
        assert_eq!(choose(&[], b"a"), None);
        assert_eq!(choose(&names, b"a"), Some((0, false)));
        assert_eq!(choose(&names, b"b"), Some((1, false)));
        assert_eq!(choose(&names, b"c"), Some((2, false)));
        assert_eq!(choose(&names, b"missing"), Some((0, true)));
        assert_eq!(choose(&names, b""), Some((0, true)));
        let odd: [&[u8]; 2] = [b"a\0b", b"\xff"];
        assert_eq!(choose(&odd, b"a\0b"), Some((0, false)));
        assert_eq!(choose(&odd, b"a\0c"), Some((0, true)));
    }
}
