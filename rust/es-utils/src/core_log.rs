//! What the log of ES keeps and decides: the level that the settings ask for, the lines and their
//! format, the rotation of the files, and the queue that the writer thread drains.
//!
//! The file, the thread, the condition variable and the signals stay in C++ (`Log.cpp`); this module
//! holds the state and the rules, so they are the same in the tests.

use std::sync::atomic::{AtomicBool, AtomicI32, AtomicU32, Ordering};
use std::sync::{Mutex, MutexGuard, PoisonError};

pub const LEVEL_ERROR: i32 = 0;
pub const LEVEL_WARNING: i32 = 1;
pub const LEVEL_INFO: i32 = 2;
pub const LEVEL_DEBUG: i32 = 3;
pub const LEVEL_DISABLED: i32 = -1;

/// The number of logs that are kept beside the current one (the old `kMaxArchives`).
pub const MAX_ARCHIVES: usize = 4;
/// The file is flushed after this many batches (the old `kFsyncEveryNBatches`).
pub const FSYNC_EVERY_N_BATCHES: u32 = 8;

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

/// The level that `Debug` and `LogLevel` choose: a `LogLevel` of C++, or -1 when the log is off.
pub fn configured_level(debug: bool, setting: &[u8]) -> i32 {
    if debug {
        return LEVEL_DEBUG;
    }
    match setting {
        b"debug" => LEVEL_DEBUG,
        b"information" => LEVEL_INFO,
        b"warning" => LEVEL_WARNING,
        b"error" => LEVEL_ERROR,
        b"" => LEVEL_ERROR, // empty is the default of the old code
        _ => LEVEL_DISABLED,
    }
}

/// The word that names a level in a line. An unknown level is written as INFO, as the old switch did.
pub fn level_tag(level: i32) -> &'static str {
    match level {
        LEVEL_ERROR => "ERROR",
        LEVEL_WARNING => "WARNING",
        LEVEL_DEBUG => "DEBUG",
        _ => "INFO",
    }
}

/// The fields of a local date and time, as `localtime_r` gives them in C++.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DateTime {
    pub year: i32,
    pub month: i32,
    pub day: i32,
    pub hour: i32,
    pub minute: i32,
    pub second: i32,
}

/// The beginning of a log line: `YYYY-MM-DD HH:MM:SS\t[thread]\tLEVEL\t`.
pub fn format_prefix(time: DateTime, thread_id: u64, level: i32) -> Vec<u8> {
    format!(
        "{:04}-{:02}-{:02} {:02}:{:02}:{:02}\t[{}]\t{}\t",
        time.year,
        time.month,
        time.day,
        time.hour,
        time.minute,
        time.second,
        thread_id,
        level_tag(level)
    )
    .into_bytes()
}

/// The paths that logging rotates: the current file, the one that is removed and the renames, in order.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RotationPlan {
    pub log_path: Vec<u8>,
    pub remove_path: Option<Vec<u8>>,
    pub renames: Vec<(Vec<u8>, Vec<u8>)>,
}

impl RotationPlan {
    pub fn new(folder: &[u8], max_archives: usize) -> Self {
        let mut base = folder.to_vec();
        base.extend_from_slice(b"/es_log");
        let mut log_path = base.clone();
        log_path.extend_from_slice(b".txt");

        let mut plan = RotationPlan {
            log_path,
            remove_path: None,
            renames: Vec::new(),
        };
        if max_archives == 0 {
            return plan;
        }

        let archive = |index: usize| {
            let mut path = base.clone();
            path.push(b'.');
            path.extend_from_slice(index.to_string().as_bytes());
            path.extend_from_slice(b".txt");
            path
        };

        plan.remove_path = Some(archive(max_archives - 1));
        for index in (0..max_archives - 1).rev() {
            plan.renames.push((archive(index), archive(index + 1)));
        }
        plan.renames.push((plan.log_path.clone(), archive(0)));
        plan
    }
}

/// The line of a `StopWatch`: its message, then the elapsed milliseconds and `ms`.
pub fn elapsed_message(message: &[u8], elapsed_ms: i32) -> Vec<u8> {
    let mut out = message.to_vec();
    out.push(b' ');
    out.extend_from_slice(elapsed_ms.to_string().as_bytes());
    out.extend_from_slice(b"ms");
    out
}

#[derive(Clone, Debug, PartialEq, Eq)]
struct Line {
    level: i32,
    text: Vec<u8>,
}

#[derive(Default)]
struct Queue {
    write: Vec<Line>,
    drain: Vec<Line>,
}

/// The state that the background writer of C++ drains. Its buffers are behind a mutex, the other flags
/// are atomics, as they were in `AsyncLogger`.
pub struct LogState {
    queue: Mutex<Queue>,
    enabled: AtomicBool,
    level: AtomicI32,
    emergency: AtomicBool,
    shutdown: AtomicBool,
    debug_to_stderr: AtomicBool,
    batch_count: AtomicU32,
}

impl Default for LogState {
    fn default() -> Self {
        Self {
            queue: Mutex::default(),
            enabled: AtomicBool::new(false),
            level: AtomicI32::new(LEVEL_INFO),
            emergency: AtomicBool::new(false),
            shutdown: AtomicBool::new(false),
            debug_to_stderr: AtomicBool::new(false),
            batch_count: AtomicU32::new(0),
        }
    }
}

/// A batch of lines that the writer drains outside the lock.
pub struct Batch {
    lines: Vec<Line>,
    debug_to_stderr: bool,
}

impl Batch {
    pub fn len(&self) -> usize {
        self.lines.len()
    }

    pub fn is_empty(&self) -> bool {
        self.lines.is_empty()
    }

    /// The line at `index` and whether it is mirrored on stderr.
    pub fn line(&self, index: usize) -> Option<(&[u8], bool)> {
        let line = self.lines.get(index)?;
        let to_stderr = line.level == LEVEL_ERROR || self.debug_to_stderr;
        Some((&line.text, to_stderr))
    }
}

impl LogState {
    pub fn new() -> Self {
        Self::default()
    }

    /// Opens the log for writing: the level, whether debug lines go to stderr too, and enabled.
    pub fn open(&self, level: i32, debug_to_stderr: bool) {
        {
            let mut queue = lock(&self.queue);
            queue.write.reserve(256);
            queue.drain.reserve(256);
        }
        self.level.store(level, Ordering::Relaxed);
        self.debug_to_stderr
            .store(debug_to_stderr, Ordering::Relaxed);
        self.shutdown.store(false, Ordering::Relaxed);
        self.enabled.store(true, Ordering::Release);
    }

    /// Disables the log. Returns false if it was already disabled.
    pub fn disable(&self) -> bool {
        if !self.enabled.load(Ordering::Acquire) {
            return false;
        }
        self.enabled.store(false, Ordering::Release);
        true
    }

    pub fn is_enabled(&self) -> bool {
        self.enabled.load(Ordering::Acquire)
    }

    pub fn set_level(&self, level: i32) {
        self.level.store(level, Ordering::Relaxed);
    }

    pub fn level(&self) -> i32 {
        self.level.load(Ordering::Relaxed)
    }

    /// Adds a line to the buffer that the writer will take.
    pub fn enqueue(&self, level: i32, text: Vec<u8>) {
        lock(&self.queue).write.push(Line { level, text });
    }

    /// What the writer waits for: lines to write, a shutdown, or a flush request.
    pub fn needs_work(&self) -> bool {
        if self.shutdown.load(Ordering::Acquire) || self.emergency.load(Ordering::Acquire) {
            return true;
        }
        !lock(&self.queue).write.is_empty()
    }

    pub fn set_shutdown(&self, value: bool) {
        self.shutdown.store(value, Ordering::Release);
    }

    pub fn is_shutdown(&self) -> bool {
        self.shutdown.load(Ordering::Acquire)
    }

    /// Swaps the buffers and takes what was written since the last batch.
    pub fn take_batch(&self) -> Batch {
        let mut queue = lock(&self.queue);
        {
            let Queue { write, drain } = &mut *queue;
            std::mem::swap(write, drain);
        }
        let lines = std::mem::take(&mut queue.drain);
        Batch {
            lines,
            debug_to_stderr: self.debug_to_stderr.load(Ordering::Relaxed),
        }
    }

    pub fn emergency(&self) -> bool {
        self.emergency.load(Ordering::Acquire)
    }

    pub fn set_emergency(&self, value: bool) {
        self.emergency.store(value, Ordering::Release);
    }

    /// Reads the flush request and clears it.
    pub fn take_emergency(&self) -> bool {
        self.emergency.swap(false, Ordering::AcqRel)
    }

    /// Counts a batch; true when the file has to be flushed.
    pub fn count_batch(&self) -> bool {
        let count = self
            .batch_count
            .fetch_add(1, Ordering::Relaxed)
            .wrapping_add(1);
        count % FSYNC_EVERY_N_BATCHES == 0
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn levels_follow_the_settings() {
        assert_eq!(configured_level(true, b"debug"), LEVEL_DEBUG);
        assert_eq!(configured_level(true, b"anything"), LEVEL_DEBUG);
        assert_eq!(configured_level(false, b"debug"), LEVEL_DEBUG);
        assert_eq!(configured_level(false, b"information"), LEVEL_INFO);
        assert_eq!(configured_level(false, b"warning"), LEVEL_WARNING);
        assert_eq!(configured_level(false, b"error"), LEVEL_ERROR);
        assert_eq!(configured_level(false, b""), LEVEL_ERROR);
        assert_eq!(configured_level(false, b"off"), LEVEL_DISABLED);
        assert_eq!(configured_level(false, b"DEBUG"), LEVEL_DISABLED);
        assert_eq!(configured_level(false, b"error "), LEVEL_DISABLED);
    }

    #[test]
    fn tags_and_prefixes_match_the_old_lines() {
        assert_eq!(level_tag(LEVEL_ERROR), "ERROR");
        assert_eq!(level_tag(LEVEL_WARNING), "WARNING");
        assert_eq!(level_tag(LEVEL_INFO), "INFO");
        assert_eq!(level_tag(LEVEL_DEBUG), "DEBUG");
        assert_eq!(level_tag(42), "INFO");
        assert_eq!(level_tag(-1), "INFO");

        let time = DateTime {
            year: 2026,
            month: 12,
            day: 31,
            hour: 7,
            minute: 5,
            second: 9,
        };
        assert_eq!(
            format_prefix(time, 4242, LEVEL_WARNING),
            b"2026-12-31 07:05:09\t[4242]\tWARNING\t"
        );
        assert_eq!(
            format_prefix(
                DateTime {
                    year: 999,
                    ..DateTime::default()
                },
                0,
                LEVEL_DEBUG
            ),
            b"0999-00-00 00:00:00\t[0]\tDEBUG\t"
        );
    }

    #[test]
    fn rotation_orders_the_archives() {
        let plan = RotationPlan::new(b"/home/me/state", MAX_ARCHIVES);
        assert_eq!(plan.log_path, b"/home/me/state/es_log.txt");
        assert_eq!(
            plan.remove_path,
            Some(b"/home/me/state/es_log.3.txt".to_vec())
        );
        assert_eq!(
            plan.renames,
            [
                (
                    b"/home/me/state/es_log.2.txt".to_vec(),
                    b"/home/me/state/es_log.3.txt".to_vec()
                ),
                (
                    b"/home/me/state/es_log.1.txt".to_vec(),
                    b"/home/me/state/es_log.2.txt".to_vec()
                ),
                (
                    b"/home/me/state/es_log.0.txt".to_vec(),
                    b"/home/me/state/es_log.1.txt".to_vec()
                ),
                (
                    b"/home/me/state/es_log.txt".to_vec(),
                    b"/home/me/state/es_log.0.txt".to_vec()
                ),
            ]
        );

        let one = RotationPlan::new(b"", 1);
        assert_eq!(one.log_path, b"/es_log.txt");
        assert_eq!(one.remove_path, Some(b"/es_log.0.txt".to_vec()));
        assert_eq!(
            one.renames,
            [(b"/es_log.txt".to_vec(), b"/es_log.0.txt".to_vec())]
        );

        let none = RotationPlan::new(b"/x", 0);
        assert_eq!(none.remove_path, None);
        assert!(none.renames.is_empty());
    }

    #[test]
    fn elapsed_lines_keep_the_old_text() {
        assert_eq!(elapsed_message(b"Loading", 0), b"Loading 0ms");
        assert_eq!(elapsed_message(b"", 1234), b" 1234ms");
        assert_eq!(elapsed_message(b"x", -5), b"x -5ms");
    }

    #[test]
    fn the_writer_drains_swapped_batches() {
        let state = LogState::new();
        assert!(!state.is_enabled());
        assert!(!state.needs_work());

        // Lines can be queued before the log is open, as the old queue did.
        state.enqueue(LEVEL_INFO, b"before".to_vec());
        assert!(state.needs_work());

        state.open(LEVEL_DEBUG, true);
        assert!(state.is_enabled());
        assert_eq!(state.level(), LEVEL_DEBUG);
        state.enqueue(LEVEL_WARNING, b"warn".to_vec());
        state.enqueue(LEVEL_ERROR, b"err".to_vec());

        let batch = state.take_batch();
        assert_eq!(batch.len(), 3);
        assert_eq!(batch.line(0), Some((&b"before"[..], true)));
        assert_eq!(batch.line(1), Some((&b"warn"[..], true)));
        assert_eq!(batch.line(2), Some((&b"err"[..], true)));
        assert_eq!(batch.line(3), None);
        // Taken lines are gone; the writer's buffer is ready again.
        assert!(!state.needs_work());
        assert!(state.take_batch().is_empty());

        // stderr only mirrors errors unless debug goes there too.
        state.open(LEVEL_INFO, false);
        state.enqueue(LEVEL_INFO, b"info".to_vec());
        state.enqueue(LEVEL_ERROR, b"boom".to_vec());
        let batch = state.take_batch();
        assert_eq!(batch.line(0), Some((&b"info"[..], false)));
        assert_eq!(batch.line(1), Some((&b"boom"[..], true)));
    }

    #[test]
    fn flush_requests_shutdown_and_batch_count() {
        let state = LogState::new();
        state.open(LEVEL_INFO, false);
        assert!(state.disable());
        assert!(!state.disable());
        assert!(!state.is_enabled());

        state.set_emergency(true);
        assert!(state.emergency());
        assert!(state.needs_work());
        assert!(state.take_emergency());
        assert!(!state.take_emergency());
        assert!(!state.emergency());

        state.set_shutdown(true);
        assert!(state.is_shutdown());
        assert!(state.needs_work());
        state.open(LEVEL_INFO, false);
        assert!(!state.is_shutdown());
        assert!(state.is_enabled());

        // The first flush is after the 8th batch, and again 8 batches later.
        assert!(!state.count_batch()); // 1
        assert!(!state.count_batch()); // 2
        assert!(!state.count_batch()); // 3
        assert!(!state.count_batch()); // 4
        assert!(!state.count_batch()); // 5
        assert!(!state.count_batch()); // 6
        assert!(!state.count_batch()); // 7
        assert!(state.count_batch()); // 8
        for _ in 0..7 {
            assert!(!state.count_batch());
        }
        assert!(state.count_batch()); // 16
    }
}
