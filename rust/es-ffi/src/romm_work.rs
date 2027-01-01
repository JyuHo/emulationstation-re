//! The background workers of `RomM` and their work queue.

use es_utils::romm_work;

/// Number of parallel workers to use now, from CPU cores and load average (negative: unknown).
#[no_mangle]
pub extern "C" fn es_romm_background_workers(cores: i32, load: f64) -> i32 {
    romm_work::background_workers(cores, load)
}

/// How many threads run a queue of `count` items; 0 when there is nothing to do.
#[no_mangle]
pub extern "C" fn es_romm_run_workers(count: usize, workers: i32) -> i32 {
    romm_work::run_workers(count, workers)
}

/// Whether a background thread keeps waiting while a game runs or the work is paused.
#[no_mangle]
pub extern "C" fn es_romm_wait_for_game(
    game_running: bool,
    paused: bool,
    stop: bool,
    aborted: bool,
) -> bool {
    romm_work::waits_for_game(game_running, paused, stop, aborted)
}

/// Whether background work may continue: neither stopped nor aborted.
#[no_mangle]
pub extern "C" fn es_romm_work_continues(stop: bool, aborted: bool) -> bool {
    romm_work::work_continues(stop, aborted)
}

/// Whether the index taken from the shared counter is an item of the queue.
#[no_mangle]
pub extern "C" fn es_romm_work_is_item(index: usize, count: usize) -> bool {
    romm_work::is_work_item(index, count)
}
