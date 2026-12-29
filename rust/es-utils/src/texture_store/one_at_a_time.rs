//! Several threads never read the same archive or video.

use std::collections::HashSet;
use std::sync::{Condvar, Mutex, MutexGuard, PoisonError};

#[derive(Default)]
pub struct OneAtATime {
    used: Mutex<HashSet<Vec<u8>>>,
    one_is_free: Condvar,
}

/// The file is used until this is dropped.
pub struct Used<'a> {
    files: &'a OneAtATime,
    path: &'a [u8],
}

impl OneAtATime {
    fn lock(&self) -> MutexGuard<'_, HashSet<Vec<u8>>> {
        self.used.lock().unwrap_or_else(PoisonError::into_inner)
    }

    /// Waits until no other thread uses it.
    pub fn take<'a>(&'a self, path: &'a [u8]) -> Used<'a> {
        let is_used = |used: &mut HashSet<Vec<u8>>| used.contains(path);
        let used = self.one_is_free.wait_while(self.lock(), is_used);
        let mut used = used.unwrap_or_else(PoisonError::into_inner);
        used.insert(path.to_vec());
        Used { files: self, path }
    }
}

impl Drop for Used<'_> {
    fn drop(&mut self) {
        self.files.lock().remove(self.path);
        self.files.one_is_free.notify_all();
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicU32, Ordering};
    use std::thread;

    #[test]
    fn the_others_wait() {
        let files = OneAtATime::default();
        let inside = AtomicU32::new(0);
        let _other = files.take(b"b");
        thread::scope(|scope| {
            for _ in 0..4 {
                scope.spawn(|| {
                    for _ in 0..50 {
                        let _used = files.take(b"a");
                        assert_eq!(inside.fetch_add(1, Ordering::SeqCst), 0);
                        thread::yield_now();
                        inside.fetch_sub(1, Ordering::SeqCst);
                    }
                });
            }
        });
        assert_eq!(files.lock().len(), 1);
    }
}
