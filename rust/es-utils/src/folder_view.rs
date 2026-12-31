//! What the lists of a folder show or hide: hidden files, games for children and hidden extensions.

use crate::case::lower;
use crate::path::extension;
use crate::text::split;

/// The filters that a folder listing applies.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Filter {
    pub show_hidden: bool,
    pub filter_kid: bool,
    /// In lower case, without the point, as the setting lists them.
    pub hidden_extensions: Vec<Vec<u8>>,
}

fn lower_extensions(setting: &[u8]) -> Vec<Vec<u8>> {
    let lowered = lower(setting);
    let mut extensions = Vec::new();
    split(&lowered, b';', false, |part| extensions.push(part.to_vec()));
    extensions
}

/// Whether the hidden files of a folder are shown when a list is read recursively.
pub fn show_hidden(global: bool, scoped: &[u8], is_kiosk: bool) -> bool {
    match scoped {
        b"1" => true,
        b"0" => false,
        _ => global && !is_kiosk,
    }
}

/// Whether the hidden files of a folder are shown in the view of its children. Without filters disabled, the kiosk
/// mode hides them whatever the setting of the system says.
pub fn show_hidden_in_view(
    global: bool,
    scoped: &[u8],
    force_disable_filters: bool,
    is_kiosk: bool,
) -> bool {
    let mut show = match scoped {
        b"1" => true,
        b"0" => false,
        _ => global,
    };
    if !force_disable_filters && is_kiosk {
        show = false;
    }
    show
}

impl Filter {
    /// The filter of `FolderData::getFilesRecursive`. `hidden_extensions` only applies to the games of a game
    /// system when the walk only wants games.
    #[allow(clippy::too_many_arguments)]
    pub fn recursive(
        global_show_hidden: bool,
        scoped_show_hidden: &[u8],
        is_kiosk: bool,
        is_kid: bool,
        wants_only_games: bool,
        is_game_system: bool,
        is_collection: bool,
        hidden_extensions: &[u8],
    ) -> Self {
        Filter {
            show_hidden: show_hidden(global_show_hidden, scoped_show_hidden, is_kiosk),
            filter_kid: is_kid,
            hidden_extensions: if wants_only_games && is_game_system && !is_collection {
                lower_extensions(hidden_extensions)
            } else {
                Vec::new()
            },
        }
    }

    /// The filter of `FolderData::getChildrenListToDisplay`.
    #[allow(clippy::too_many_arguments)]
    pub fn for_view(
        global_show_hidden: bool,
        scoped_show_hidden: &[u8],
        force_disable_filters: bool,
        is_kiosk: bool,
        is_kid: bool,
        is_game_system: bool,
        is_collection: bool,
        hidden_extensions: &[u8],
    ) -> Self {
        Filter {
            show_hidden: show_hidden_in_view(
                global_show_hidden,
                scoped_show_hidden,
                force_disable_filters,
                is_kiosk,
            ),
            filter_kid: !force_disable_filters && is_kid,
            hidden_extensions: if is_game_system && !is_collection {
                lower_extensions(hidden_extensions)
            } else {
                Vec::new()
            },
        }
    }

    /// Whether the extension of a file name is one that the system hides.
    pub fn hidden_by_extension(&self, file_name: &[u8]) -> bool {
        if self.hidden_extensions.is_empty() {
            return false;
        }
        let extension = lower(extension(file_name, false));
        self.hidden_extensions
            .iter()
            .any(|hidden| hidden.as_slice() == extension)
    }

    /// The filter that a recursive walk asks.
    pub fn hides_recursive(&self, hidden: bool, kid_game: bool, file_name: &[u8]) -> bool {
        (!self.show_hidden && hidden)
            || (self.filter_kid && !kid_game)
            || self.hidden_by_extension(file_name)
    }

    /// The filter of the children of a folder: the kid mode and the hidden extensions only concern the games.
    pub fn hides_view(
        &self,
        hidden: bool,
        kid_game: bool,
        is_game: bool,
        file_name: &[u8],
    ) -> bool {
        (!self.show_hidden && hidden)
            || (self.filter_kid && is_game && !kid_game)
            || (is_game && self.hidden_by_extension(file_name))
    }
}

/// The only game that a folder shows, if it has one. Hidden games are left out unless they are shown.
pub fn unique_game(hidden: &[bool], show_hidden: bool) -> Option<usize> {
    let mut found = None;
    for (place, is_hidden) in hidden.iter().enumerate() {
        if *is_hidden && !show_hidden {
            continue;
        }
        if found.is_some() {
            return None;
        }
        found = Some(place);
    }
    found
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hidden_files_and_modes() {
        assert!(show_hidden(true, b"", false));
        assert!(!show_hidden(true, b"", true));
        assert!(show_hidden(false, b"1", true));
        assert!(!show_hidden(true, b"0", false));
        assert!(!show_hidden_in_view(true, b"1", false, true));
        assert!(show_hidden_in_view(true, b"1", true, true));
        assert!(!show_hidden_in_view(false, b"0", true, false));
        assert!(!show_hidden_in_view(false, b"", true, true));
        assert!(show_hidden_in_view(true, b"", false, false));
    }

    #[test]
    fn filters_of_the_lists() {
        let filter = Filter::recursive(true, b"", false, true, true, true, false, b"ISO;Zip");
        assert!(filter.filter_kid);
        assert!(filter.hidden_by_extension(b"/roms/a.zip"));
        assert!(filter.hidden_by_extension(b"/roms/a.ZIP"));
        assert!(!filter.hidden_by_extension(b"/roms/a.sfc"));
        assert!(filter.hides_recursive(false, false, b"a.sfc"));
        assert!(filter.hides_recursive(true, true, b"a.zip"));
        assert!(!filter.hides_recursive(false, true, b"a.sfc"));

        let folders = Filter::recursive(true, b"", false, true, false, true, false, b"zip");
        assert!(folders.hidden_extensions.is_empty());
        assert!(!folders.hidden_by_extension(b"a.zip"));

        let collection = Filter::recursive(true, b"", false, false, true, true, true, b"zip");
        assert!(collection.hidden_extensions.is_empty());

        let view = Filter::for_view(true, b"", false, false, true, true, false, b"zip");
        assert!(view.hides_view(false, false, true, b"a.sfc"));
        assert!(!view.hides_view(false, false, false, b"a.sfc"));
        assert!(view.hides_view(false, true, true, b"a.zip"));
        assert!(!view.hides_view(false, false, false, b"a.zip"));
        let no_filters = Filter::for_view(true, b"1", true, false, true, true, false, b"zip");
        assert!(!no_filters.filter_kid && no_filters.show_hidden);
        assert!(no_filters.hides_view(false, true, true, b"a.zip"));
    }

    #[test]
    fn folders_with_one_game() {
        assert_eq!(unique_game(&[], true), None);
        assert_eq!(unique_game(&[false], false), Some(0));
        assert_eq!(unique_game(&[false, false], true), None);
        assert_eq!(unique_game(&[true, false], false), Some(1));
        assert_eq!(unique_game(&[true, false], true), None);
        assert_eq!(unique_game(&[true, true], false), None);
    }
}
