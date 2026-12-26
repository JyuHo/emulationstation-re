//! The stage of the views, that `ViewController` owns.

use crate::text::Text;
use es_utils::game_views::Transition;
use es_utils::geometry::{Transform, Vector};
use es_utils::view_stage::{self, Event, Launch, Seen, Stage, Style};

#[no_mangle]
pub extern "C" fn es_stage_new() -> Box<Stage> {
    Box::default()
}

#[no_mangle]
pub extern "C" fn es_stage_free(stage: Option<Box<Stage>>) {
    drop(stage);
}

/// It stays at the same place as long as the stage.
#[no_mangle]
pub extern "C" fn es_stage_seen(stage: &Stage) -> &Seen {
    &stage.seen
}

#[no_mangle]
pub extern "C" fn es_stage_put(stage: &mut Stage, x: f32) {
    stage.put(x);
}

#[no_mangle]
pub extern "C" fn es_stage_follow(stage: &mut Stage, by: f32) {
    stage.follow(by);
}

#[no_mangle]
pub extern "C" fn es_stage_stop(stage: &mut Stage) {
    stage.stop();
}

#[no_mangle]
pub extern "C" fn es_stage_go(stage: &mut Stage, to: &Vector, transition: Transition) -> bool {
    stage.go(*to, transition)
}

#[no_mangle]
pub extern "C" fn es_stage_launch(stage: &mut Stage, launch: &Launch) -> bool {
    stage.launch(*launch)
}

#[no_mangle]
pub extern "C" fn es_stage_come_back(stage: &mut Stage, is_after_game: bool) {
    stage.come_back(is_after_game);
}

#[no_mangle]
pub extern "C" fn es_stage_update(stage: &mut Stage, time: i32, screen: &[f32; 2]) -> Event {
    stage.update(time, *screen)
}

#[no_mangle]
pub extern "C" fn es_stage_help_opacity(stage: &Stage) -> u8 {
    stage.help_opacity()
}

#[no_mangle]
pub extern "C" fn es_stage_shows(
    camera: &Transform,
    place: &[f32; 2],
    size: &[f32; 2],
    screen: &[f32; 2],
) -> bool {
    view_stage::shows(camera, *place, *size, *screen)
}

/// How the view leaves for a game.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_launch_style(
    of_games: Text,
    of_lists: Text,
    is_instant: bool,
) -> Style {
    // SAFETY: guaranteed by the caller
    let (of_games, of_lists) = unsafe { (of_games.get(), of_lists.get()) };
    Style::new(of_games, of_lists, is_instant)
}
