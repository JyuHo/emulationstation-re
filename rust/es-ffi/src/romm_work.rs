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
