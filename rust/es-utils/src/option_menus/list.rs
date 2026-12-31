//! The menu of a list of games.

use super::{entry, group, own, page, Action, Entry};
use crate::settings_page::tr;
use crate::system_view_settings;

pub mod fact {
    //! What is true of the list.

    /// The list is the result of a search.
    pub const SEARCH: u32 = 1 << 0;
    /// The filters are switched off for good.
    pub const NO_FILTERS: u32 = 1 << 1;
    /// A filter is in use.
    pub const FILTERED: u32 = 1 << 2;
    /// The view knows how to go to a random game.
    pub const SIMPLE_VIEW: u32 = 1 << 3;
    /// A custom collection. A dynamic one is too.
    pub const CUSTOM: u32 = 1 << 4;
    /// A collection made by a filter.
    pub const DYNAMIC: u32 = 1 << 5;
    /// A dynamic collection can be made of it.
    pub const CAN_COLLECT: u32 = 1 << 6;
    /// The interface is not locked.
    pub const FULL: u32 = 1 << 7;
    /// The theme has several styles for the lists.
    pub const STYLES: u32 = 1 << 8;
    /// The emulators of the system have options.
    pub const SYSTEM_OPTIONS: u32 = 1 << 9;
    /// The game has a pad to keyboard profile.
    pub const KEYS: u32 = 1 << 10;
    /// The system has one.
    pub const SYSTEM_KEYS: u32 = 1 << 11;
}
use fact::*;

pub const ENTRIES: &[Entry] = &[
    group(tr("NAVIGATION")).unless(SEARCH),
    entry(tr("RESET FILTERS"), Action::ResetFilters)
        .when(FILTERED)
        .unless(SEARCH | NO_FILTERS),
    own(Action::TextFilter).unless(SEARCH | NO_FILTERS),
    own(Action::Filters).unless(SEARCH | NO_FILTERS),
    entry(tr("SELECT RANDOM GAME"), Action::RandomGame)
        .when(SIMPLE_VIEW)
        .unless(SEARCH),
    own(Action::Letters).unless(SEARCH),
    own(Action::Sort).unless(SEARCH),
    group(tr("DYNAMIC COLLECTION")).when(DYNAMIC).unless(SEARCH),
    own(Action::CollectionFilters).when(DYNAMIC).unless(SEARCH),
    group(tr("CUSTOM COLLECTION"))
        .when(CUSTOM)
        .unless(SEARCH | DYNAMIC),
    entry(tr("DELETE COLLECTION"), Action::DeleteCollection)
        .when(CUSTOM)
        .unless(SEARCH),
    group(tr("COLLECTION"))
        .when(CAN_COLLECT)
        .unless(SEARCH | CUSTOM),
    entry(
        tr("CREATE NEW DYNAMIC COLLECTION"),
        Action::CreateCollection,
    )
    .when(CAN_COLLECT)
    .unless(SEARCH | CUSTOM),
    group(tr("VIEW OPTIONS")).when(FULL).unless(SEARCH),
    own(Action::ViewStyle).when(FULL | STYLES).unless(SEARCH),
    page(tr("VIEW CUSTOMIZATION"), Action::Customize)
        .when(FULL)
        .unless(SEARCH),
    group(tr("OPTIONS")).when(FULL | SYSTEM_OPTIONS),
    page(tr("VIEW PAD TO KEYBOARD INFORMATION"), Action::ViewKeys)
        .when(FULL | SYSTEM_OPTIONS | KEYS),
    page(
        tr("VIEW PAD TO KEYBOARD INFORMATION"),
        Action::ViewSystemKeys,
    )
    .when(FULL | SYSTEM_OPTIONS | SYSTEM_KEYS)
    .unless(KEYS),
    page(tr("ADVANCED SYSTEM OPTIONS"), Action::Advanced).when(FULL | SYSTEM_OPTIONS),
];

/// Whether the sort chosen in the page of a list is kept when it closes: not on a placeholder, unless it is the
/// bundle of the custom collections.
pub fn save_sort(from_placeholder: bool, is_bundle: bool) -> bool {
    !from_placeholder || is_bundle
}

/// The view mode as it is kept: `automatic` is empty.
pub fn view_mode(current: &[u8]) -> &[u8] {
    system_view_settings::view_mode(current)
}

/// Whether closing the page empties the subsets of the theme: the view mode changed.
pub fn clears_subsets(current_mode: &[u8], selected_mode: &[u8]) -> bool {
    current_mode != view_mode(selected_mode)
}

/// The beginning of the name of the subsets of a theme.
pub fn subset_prefix(theme_folder: &[u8]) -> Vec<u8> {
    [b"subset.".as_slice(), theme_folder, b"."].concat()
}

/// What the page of a list asks ES to load again when it closes.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct CloseEffects {
    pub reload_theme: bool,
    pub reload_collection: bool,
    pub reload_game_list: bool,
}

pub fn close_effects(
    view_mode_changed: bool,
    filters_changed: bool,
    is_collection: bool,
    is_bundle: bool,
) -> CloseEffects {
    let reload_theme = view_mode_changed;
    let reload_collection = !view_mode_changed && filters_changed && is_collection && !is_bundle;
    let changed = filters_changed || view_mode_changed;
    CloseEffects {
        reload_theme,
        reload_collection,
        reload_game_list: changed && !reload_collection,
    }
}

/// Whether the index of a list is forgotten after the text filter has changed: it is empty.
pub fn filter_removes_index(is_filtered: bool) -> bool {
    !is_filtered
}

/// The sort shown as chosen: an unknown number falls back to the first sort.
pub fn sort_id(current: u32, count: usize) -> u32 {
    if current as usize >= count {
        0
    } else {
        current
    }
}

#[cfg(test)]
mod page_tests {
    use super::*;

    #[test]
    fn the_sort_of_a_placeholder_is_not_kept() {
        assert!(save_sort(false, false));
        assert!(save_sort(false, true));
        assert!(!save_sort(true, false));
        assert!(save_sort(true, true));
    }

    #[test]
    fn the_view_mode_empties_the_subsets_when_it_changes() {
        assert_eq!(view_mode(b"automatic"), b"");
        assert_eq!(view_mode(b"detailed"), b"detailed");
        assert!(!clears_subsets(b"", b"automatic"));
        assert!(clears_subsets(b"", b"detailed"));
        assert!(clears_subsets(b"detailed", b"automatic"));
        assert!(!clears_subsets(b"detailed", b"detailed"));
        assert_eq!(subset_prefix(b"nes"), b"subset.nes.");
    }

    #[test]
    fn what_is_loaded_again_after_the_page() {
        let nothing = close_effects(false, false, false, false);
        assert_eq!(nothing, CloseEffects::default());
        assert_eq!(
            close_effects(false, true, true, false),
            CloseEffects {
                reload_theme: false,
                reload_collection: true,
                reload_game_list: false
            }
        );
        assert_eq!(
            close_effects(true, false, true, false),
            CloseEffects {
                reload_theme: true,
                reload_collection: false,
                reload_game_list: true
            }
        );
        assert_eq!(
            close_effects(false, true, false, false),
            CloseEffects {
                reload_theme: false,
                reload_collection: false,
                reload_game_list: true
            }
        );
        assert_eq!(
            close_effects(false, true, true, true),
            CloseEffects {
                reload_theme: false,
                reload_collection: false,
                reload_game_list: true
            }
        );
    }

    #[test]
    fn an_empty_filter_and_an_unknown_sort() {
        assert!(filter_removes_index(false));
        assert!(!filter_removes_index(true));
        assert_eq!(sort_id(0, 0), 0);
        assert_eq!(sort_id(0, 3), 0);
        assert_eq!(sort_id(3, 3), 0);
        assert_eq!(sort_id(2, 3), 2);
    }
}
