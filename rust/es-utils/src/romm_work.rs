//! How many background workers `RomM` uses, and the decisions of its work queue.

/// Number of parallel workers to use now: CPU cores - 1, between 1 and 4, reduced when the load average is high.
/// `cores` less than 1 is treated as one core, and a negative `load` means unknown.
pub fn background_workers(cores: i32, load: f64) -> i32 {
    let cores = if cores <= 0 { 1 } else { cores };
    let mut workers = (cores - 1).clamp(1, 4);
    if load >= f64::from(cores) * 0.75 {
        workers = 1;
    } else if load >= f64::from(cores) * 0.5 {
        workers = (workers / 2).max(1);
    }
    workers
}

/// How many threads run a queue of `count` items: at most `workers` and at least one, except none when the queue is
/// empty. The comparison with the count is the one of the `int` of C++, so a count above `i32::MAX` gives one worker.
pub fn run_workers(count: usize, workers: i32) -> i32 {
    if count == 0 {
        return 0;
    }
    workers.min(count as i32).max(1)
}

/// Whether a background thread keeps waiting: a game runs or the work is paused, unless stopped or aborted.
pub fn waits_for_game(game_running: bool, paused: bool, stop: bool, aborted: bool) -> bool {
    (game_running || paused) && !stop && !aborted
}

/// Whether background work may continue: neither stopped nor aborted.
pub fn work_continues(stop: bool, aborted: bool) -> bool {
    !stop && !aborted
}

/// Whether the index taken from the shared counter is an item of the queue.
pub fn is_work_item(index: usize, count: usize) -> bool {
    index < count
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn chooses_background_workers() {
        assert_eq!(background_workers(0, -1.0), 1);
        assert_eq!(background_workers(-3, -1.0), 1);
        assert_eq!(background_workers(1, -1.0), 1);
        assert_eq!(background_workers(2, -1.0), 1);
        assert_eq!(background_workers(3, -1.0), 2);
        assert_eq!(background_workers(4, -1.0), 3);
        assert_eq!(background_workers(5, -1.0), 4);
        assert_eq!(background_workers(16, -1.0), 4);
        // Half load halves the workers, three quarters leave one
        assert_eq!(background_workers(8, 4.0), 2);
        assert_eq!(background_workers(8, 5.9), 2);
        assert_eq!(background_workers(8, 6.0), 1);
        assert_eq!(background_workers(3, 1.5), 1);
        assert_eq!(background_workers(5, 2.5), 2);
        assert_eq!(background_workers(5, 3.75), 1);
        assert_eq!(background_workers(8, f64::NAN), 4);
        assert_eq!(background_workers(8, f64::INFINITY), 1);
    }

    #[test]
    fn runs_a_work_queue() {
        assert_eq!(run_workers(0, 4), 0);
        assert_eq!(run_workers(1, 4), 1);
        assert_eq!(run_workers(3, 4), 3);
        assert_eq!(run_workers(10, 4), 4);
        assert_eq!(run_workers(10, 0), 1);
        assert_eq!(run_workers(10, -2), 1);

        assert!(waits_for_game(true, false, false, false));
        assert!(waits_for_game(false, true, false, false));
        assert!(!waits_for_game(true, true, true, false));
        assert!(!waits_for_game(true, true, false, true));
        assert!(!waits_for_game(false, false, false, false));

        assert!(work_continues(false, false));
        assert!(!work_continues(true, false));
        assert!(!work_continues(false, true));

        assert!(!is_work_item(0, 0));
        assert!(is_work_item(0, 1));
        assert!(is_work_item(9, 10));
        assert!(!is_work_item(10, 10));
    }
}
