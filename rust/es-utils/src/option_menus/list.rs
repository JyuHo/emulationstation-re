//! The menu of a list of games.

use super::{entry, group, own, page, Action, Entry};
use crate::settings_page::tr;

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
