//! How the details of a game come and go.

use es_utils::details_motion::{self, Change, Motion, Selected, Stories, Story};

#[no_mangle]
pub extern "C" fn es_details_has_activation(stories: &Stories) -> bool {
    stories.has_activation()
}

#[no_mangle]
pub extern "C" fn es_details_story(stories: &Stories, comes: bool, by: i32) -> Story {
    stories.choose(comes, by)
}

#[no_mangle]
pub extern "C" fn es_details_change(
    is_shown: bool,
    has_game: bool,
    is_clearing: bool,
    is_only_media: bool,
) -> Change {
    details_motion::change(is_shown, has_game, is_clearing, is_only_media)
}

#[no_mangle]
pub extern "C" fn es_details_motion(stories: &Stories, comes: bool, is_replaced: bool) -> Motion {
    details_motion::motion(stories, comes, is_replaced)
}

#[no_mangle]
pub extern "C" fn es_details_fade_time(comes: bool, is_replaced: bool) -> i32 {
    details_motion::fade_time(comes, is_replaced)
}

#[no_mangle]
pub extern "C" fn es_details_select(
    has_activation: bool,
    has_game: bool,
    by: i32,
    is_same: bool,
) -> Selected {
    details_motion::select(has_activation, has_game, by, is_same)
}

#[no_mangle]
pub extern "C" fn es_details_is_over(is_moving: bool, newer: usize) -> bool {
    details_motion::is_over(is_moving, newer)
}
