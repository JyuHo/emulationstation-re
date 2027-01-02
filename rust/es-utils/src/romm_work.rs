//! How many background workers `RomM` uses, and the decisions of its work queue.

use crate::romm_server::Host;
use std::fs;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering::SeqCst};
use std::thread;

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

static IS_GAME_RUNNING: AtomicBool = AtomicBool::new(false);

/// The work waits for the end of the game.
pub fn set_game_running(is_running: bool) {
    IS_GAME_RUNNING.store(is_running, SeqCst);
}

/// Returns when no game runs, or when the work is stopped.
pub fn wait_for_game(host: &dyn Host, is_stopped: &dyn Fn() -> bool) {
    while IS_GAME_RUNNING.load(SeqCst) && !is_stopped() {
        host.sleep(200);
    }
}

/// How busy the device is, or -1 when it is not known
fn load_average() -> f64 {
    let text = fs::read_to_string("/proc/loadavg").unwrap_or_default();
    let first = text.split_whitespace().next();
    first.and_then(|load| load.parse().ok()).unwrap_or(-1.0)
}

/// How many threads can work now.
pub fn workers() -> i32 {
    let cores = thread::available_parallelism().map_or(1, usize::from);
    background_workers(cores.try_into().unwrap_or(i32::MAX), load_average())
}

/// Does `work` for each number below `count`, with several threads that leave the device to the rest. They take nothing
/// new when the work is stopped, and wait while a game runs.
pub fn run(
    host: &dyn Host,
    count: usize,
    workers: i32,
    is_stopped: &(dyn Fn() -> bool + Sync),
    work: &(dyn Fn(usize) + Sync),
) {
    let threads = run_workers(count, workers);
    if threads == 0 {
        return;
    }
    let next = AtomicUsize::new(0);
    let take_all = || {
        host.lower_priority();
        loop {
            wait_for_game(host, is_stopped);
            if is_stopped() {
                break;
            }
            let item = next.fetch_add(1, SeqCst);
            if item >= count {
                break;
            }
            work(item);
        }
    };
    thread::scope(|scope| {
        for _ in 1..threads {
            scope.spawn(take_all);
        }
        take_all(); // this thread works too
    });
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_server::fake::FakeHost;
    use std::sync::Mutex;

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
    }

    #[test]
    fn does_all_the_work() {
        let host = FakeHost::default();
        let done = Mutex::new(Vec::new());
        let never = || false;
        run(&host, 50, 4, &never, &|item| {
            done.lock().unwrap().push(item)
        });
        let mut items = std::mem::take(&mut *done.lock().unwrap());
        items.sort_unstable();
        assert!(items.into_iter().eq(0..50));

        run(&host, 0, 4, &never, &|_| unreachable!());
        let is_stopped = || done.lock().unwrap().len() == 3;
        run(&host, 50, 1, &is_stopped, &|item| {
            done.lock().unwrap().push(item);
        });
        assert_eq!(*done.lock().unwrap(), [0, 1, 2]);
    }
}
