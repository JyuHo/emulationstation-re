//! The windows of RetroAchievements.

use es_utils::achievements_window::{self as window, Bar, Row, Summary, SummaryPlaces, Won};

#[no_mangle]
pub extern "C" fn es_achievements_row(width: f32, height: f32, title: f32, text: f32) -> Row {
    window::row([width, height], title, text)
}

#[no_mangle]
pub extern "C" fn es_achievements_percent(won: Won) -> i32 {
    won.percent()
}

#[no_mangle]
pub extern "C" fn es_achievements_bar(
    width: f32,
    height: f32,
    screen_height: f32,
    won: Won,
) -> Bar {
    window::bar([width, height], screen_height, &won)
}

#[no_mangle]
pub extern "C" fn es_achievements_summary(sizes: Summary) -> SummaryPlaces {
    window::summary(&sizes)
}
