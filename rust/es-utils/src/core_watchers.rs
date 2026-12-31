//! The state and the decisions of the watchers: when each one is checked, who listens to their
//! changes, and whether the battery or the network changed since the last reading.
//!
//! The thread, the mutexes and the condition variable stay in C++ (`WatchersManager.cpp`); this module
//! keeps the lists, the times and the state, so their rules are tested without threads.

use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, MutexGuard, PoisonError};

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

/// One watcher and the next time it has to be asked, in nanoseconds of `steady_clock`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
struct Watcher {
    component: usize,
    next_check_ns: i64,
}

/// What the round of watchers asks to C++: whether one is enabled, how often it is checked and its check.
pub trait Host {
    fn is_running(&self) -> bool;
    fn enabled(&self, component: usize) -> bool;
    fn update_time(&self, component: usize) -> i32;
    fn check(&self, component: usize) -> bool;
    /// The check returned true.
    fn changed(&self, component: usize);
}

/// All the watchers of ES and the listeners of their changes.
pub struct Watchers {
    watchers: Mutex<Vec<Watcher>>,
    notifications: Mutex<Vec<usize>>,
    running: AtomicBool,
    paused: AtomicBool,
}

impl Default for Watchers {
    fn default() -> Self {
        Self {
            watchers: Mutex::default(),
            notifications: Mutex::default(),
            running: AtomicBool::new(false),
            paused: AtomicBool::new(false),
        }
    }
}

fn milliseconds(value: i32) -> i64 {
    i64::from(value) * 1_000_000
}

impl Watchers {
    pub fn new() -> Self {
        Self::default()
    }

    /// Adds a watcher, checked for the first time after `initial_ms` milliseconds.
    pub fn register(&self, component: usize, now_ns: i64, initial_ms: i32) {
        let mut watchers = lock(&self.watchers);
        watchers.push(Watcher {
            component,
            next_check_ns: now_ns.saturating_add(milliseconds(initial_ms)),
        });
    }

    /// Makes the next check of a watcher now. Only the first one of that component, as before.
    pub fn reset(&self, component: usize, now_ns: i64) {
        let mut watchers = lock(&self.watchers);
        if let Some(watcher) = watchers
            .iter_mut()
            .find(|watcher| watcher.component == component)
        {
            watcher.next_check_ns = now_ns;
        }
    }

    pub fn components(&self) -> Vec<usize> {
        lock(&self.watchers)
            .iter()
            .map(|watcher| watcher.component)
            .collect()
    }

    pub fn component_count(&self) -> usize {
        lock(&self.watchers).len()
    }

    pub fn component_at(&self, index: usize) -> Option<usize> {
        lock(&self.watchers)
            .get(index)
            .map(|watcher| watcher.component)
    }

    pub fn clear_components(&self) {
        lock(&self.watchers).clear();
    }

    /// Goes through the watchers that are due, once, with the same `now` for all of them.
    pub fn run_round(&self, host: &impl Host, now_ns: i64) {
        let mut watchers = lock(&self.watchers);
        for watcher in watchers.iter_mut() {
            if !host.is_running() {
                return;
            }
            if !host.enabled(watcher.component) {
                continue;
            }
            if now_ns < watcher.next_check_ns {
                continue;
            }
            if host.check(watcher.component) {
                host.changed(watcher.component);
            }
            watcher.next_check_ns =
                now_ns.saturating_add(milliseconds(host.update_time(watcher.component)));
        }
    }

    pub fn add_notification(&self, listener: usize) {
        lock(&self.notifications).push(listener);
    }

    /// Removes the first listener that is this one.
    pub fn remove_notification(&self, listener: usize) {
        let mut notifications = lock(&self.notifications);
        if let Some(index) = notifications.iter().position(|item| *item == listener) {
            notifications.remove(index);
        }
    }

    pub fn notification_count(&self) -> usize {
        lock(&self.notifications).len()
    }

    pub fn notification_at(&self, index: usize) -> Option<usize> {
        lock(&self.notifications).get(index).copied()
    }

    pub fn set_running(&self, value: bool) {
        self.running.store(value, Ordering::Release);
    }

    pub fn is_running(&self) -> bool {
        self.running.load(Ordering::Acquire)
    }

    pub fn set_paused(&self, value: bool) {
        self.paused.store(value, Ordering::Release);
    }

    pub fn is_paused(&self) -> bool {
        self.paused.load(Ordering::Acquire)
    }
}

/// The battery of the machine, as the watcher keeps it.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Battery {
    pub has_battery: bool,
    pub level: i32,
    pub is_charging: bool,
}

/// Whether a new reading of the battery differs from the previous one.
pub fn battery_changed(previous: Battery, next: Battery) -> bool {
    next.has_battery != previous.has_battery
        || next.is_charging != previous.is_charging
        || next.level != previous.level
}

impl Battery {
    /// Takes a new reading and says whether it differs from the previous one.
    pub fn update(&mut self, info: Battery) -> bool {
        let changed = battery_changed(*self, info);
        *self = info;
        changed
    }
}

/// The network of the machine, as the watcher keeps it.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Network {
    ip: Vec<u8>,
    is_connected: bool,
    is_plane_mode: bool,
    is_plane_mode_supported: bool,
}

impl Network {
    /// `read_plane_mode_supported`: what the external activity handler answered when the watcher was made.
    pub fn new(external_activity: bool, read_plane_mode_supported: bool) -> Self {
        Self::with_plane_mode_supported(external_activity && read_plane_mode_supported)
    }

    pub fn with_plane_mode_supported(is_plane_mode_supported: bool) -> Self {
        Self {
            ip: Vec::new(),
            is_connected: false,
            is_plane_mode: false,
            is_plane_mode_supported,
        }
    }

    /// The plane mode is already gated by its support when the caller knows it.
    pub fn update_plane_mode(&mut self, ip: &[u8], plane_mode_enabled: bool) -> bool {
        self.update(ip, plane_mode_enabled, true)
    }

    pub fn update(&mut self, ip: &[u8], plane_mode_enabled: bool, external_activity: bool) -> bool {
        let plane_mode = self.is_plane_mode_supported && external_activity && plane_mode_enabled;
        let changed = ip != self.ip.as_slice() || plane_mode != self.is_plane_mode;
        self.ip = ip.to_vec();
        self.is_connected = !ip.is_empty();
        self.is_plane_mode = plane_mode;
        changed
    }

    pub fn is_connected(&self) -> bool {
        self.is_connected
    }

    pub fn is_plane_mode(&self) -> bool {
        self.is_plane_mode
    }

    pub fn is_plane_mode_supported(&self) -> bool {
        self.is_plane_mode_supported
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};

    const MS: i64 = 1_000_000;

    struct FakeHost {
        running: Cell<bool>,
        enabled: RefCell<Vec<bool>>,
        check: RefCell<Vec<bool>>,
        update: RefCell<Vec<i32>>,
        checked: RefCell<Vec<usize>>,
        changed: RefCell<Vec<usize>>,
        update_time_calls: Cell<usize>,
        stop_after: Cell<Option<usize>>,
    }

    impl FakeHost {
        fn new(enabled: &[bool], check: &[bool], update: &[i32]) -> Self {
            Self {
                running: Cell::new(true),
                enabled: RefCell::new(enabled.to_vec()),
                check: RefCell::new(check.to_vec()),
                update: RefCell::new(update.to_vec()),
                checked: RefCell::new(Vec::new()),
                changed: RefCell::new(Vec::new()),
                update_time_calls: Cell::new(0),
                stop_after: Cell::new(None),
            }
        }
    }

    impl Host for FakeHost {
        fn is_running(&self) -> bool {
            self.running.get()
        }

        fn enabled(&self, component: usize) -> bool {
            self.enabled.borrow()[component]
        }

        fn update_time(&self, component: usize) -> i32 {
            self.update_time_calls.set(self.update_time_calls.get() + 1);
            self.update.borrow()[component]
        }

        fn check(&self, component: usize) -> bool {
            let values = self.check.borrow();
            let result = values[component];
            drop(values);
            self.checked.borrow_mut().push(component);
            if self.stop_after.get() == Some(component) {
                self.running.set(false);
            }
            result
        }

        fn changed(&self, component: usize) {
            self.changed.borrow_mut().push(component);
        }
    }

    #[test]
    fn watchers_are_checked_when_their_time_comes() {
        let watchers = Watchers::new();
        watchers.register(0, 1000 * MS, 5000);
        let host = FakeHost::new(&[true], &[true], &[2000]);
        // Before the initial delay: nothing is asked, not even enabled.
        watchers.run_round(&host, 5999 * MS);
        assert!(host.checked.borrow().is_empty());
        assert_eq!(host.update_time_calls.get(), 0);

        watchers.run_round(&host, 6000 * MS);
        assert_eq!(*host.checked.borrow(), [0]);
        assert_eq!(*host.changed.borrow(), [0]);
        assert_eq!(host.update_time_calls.get(), 1);

        // The next check is 2000 ms after the time of that round, not after the check.
        watchers.run_round(&host, 7999 * MS);
        assert_eq!(host.checked.borrow().len(), 1);
        watchers.run_round(&host, 8000 * MS);
        assert_eq!(host.checked.borrow().len(), 2);
    }

    #[test]
    fn disabled_watchers_do_not_advance_and_reset_makes_them_due() {
        let watchers = Watchers::new();
        watchers.register(0, 0, 1000);
        watchers.register(1, 0, 1000);
        let host = FakeHost::new(&[false, true], &[true, false], &[500, 700]);
        watchers.run_round(&host, 1000 * MS);
        assert_eq!(*host.checked.borrow(), [1]);
        assert!(host.changed.borrow().is_empty());

        // Watcher 0 was disabled: its time was not moved, so it is due as soon as it is enabled.
        *host.enabled.borrow_mut() = vec![true, false];
        watchers.run_round(&host, 1001 * MS);
        assert_eq!(*host.checked.borrow(), [1, 0]);
        assert_eq!(*host.changed.borrow(), [0]);

        // Reset brings the next check of the first component to now.
        watchers.run_round(&host, 1301 * MS);
        assert_eq!(host.checked.borrow().len(), 2);
        watchers.reset(0, 1301 * MS);
        watchers.run_round(&host, 1301 * MS);
        assert_eq!(host.checked.borrow().len(), 3);
        assert_eq!(host.checked.borrow()[2], 0);
    }

    #[test]
    fn the_round_stops_as_soon_as_it_is_not_running() {
        let watchers = Watchers::new();
        watchers.register(0, 0, 0);
        watchers.register(1, 0, 0);
        let host = FakeHost::new(&[true, true], &[false, false], &[100, 100]);
        host.stop_after.set(Some(0));
        watchers.run_round(&host, 0);
        assert_eq!(*host.checked.borrow(), [0]);
        assert_eq!(host.update_time_calls.get(), 1);

        // Already stopped before the round: nothing is called.
        let host = FakeHost::new(&[true, true], &[false, false], &[100, 100]);
        host.running.set(false);
        watchers.run_round(&host, 0);
        assert!(host.checked.borrow().is_empty());
    }

    #[test]
    fn components_keep_their_order_and_duplicates_reset_the_first_only() {
        let watchers = Watchers::new();
        watchers.register(0, 0, 100);
        watchers.register(0, 0, 100);
        watchers.register(1, 0, 100);
        assert_eq!(watchers.components(), [0, 0, 1]);
        assert_eq!(watchers.component_count(), 3);
        assert_eq!(watchers.component_at(2), Some(1));
        assert_eq!(watchers.component_at(3), None);

        let host = FakeHost::new(&[true, true], &[true, true], &[1000, 1000]);
        // Move only the first watcher of component 0 by resetting at 50; the others stay at 100.
        watchers.reset(0, 50 * MS);
        watchers.run_round(&host, 50 * MS);
        assert_eq!(*host.checked.borrow(), [0]);
        watchers.run_round(&host, 100 * MS);
        assert_eq!(*host.checked.borrow(), [0, 0, 1]);
        watchers.reset(99, 100 * MS);
        watchers.clear_components();
        assert_eq!(watchers.components(), Vec::<usize>::new());
    }

    #[test]
    fn notifications_are_added_and_the_first_one_is_removed() {
        let watchers = Watchers::new();
        watchers.add_notification(1);
        watchers.add_notification(2);
        watchers.add_notification(1);
        assert_eq!(watchers.notification_count(), 3);
        assert_eq!(watchers.notification_at(0), Some(1));
        watchers.remove_notification(1);
        assert_eq!(watchers.notification_count(), 2);
        assert_eq!(watchers.notification_at(0), Some(2));
        assert_eq!(watchers.notification_at(1), Some(1));
        watchers.remove_notification(42);
        assert_eq!(watchers.notification_count(), 2);
    }

    #[test]
    fn running_and_paused_flags_start_stopped() {
        let watchers = Watchers::new();
        assert!(!watchers.is_running());
        assert!(!watchers.is_paused());
        watchers.set_running(true);
        watchers.set_paused(true);
        assert!(watchers.is_running());
        assert!(watchers.is_paused());
        watchers.set_paused(false);
        watchers.set_running(false);
        assert!(!watchers.is_running());
        assert!(!watchers.is_paused());
    }

    #[test]
    fn battery_changes_only_when_a_field_differs() {
        let mut battery = Battery::default();
        // The first reading with the default values is not a change, as before.
        assert!(!battery.update(Battery::default()));
        assert!(!battery_changed(Battery::default(), Battery::default()));
        assert!(battery_changed(
            Battery::default(),
            Battery {
                has_battery: true,
                ..Battery::default()
            }
        ));
        assert!(battery_changed(
            Battery {
                has_battery: true,
                level: 50,
                is_charging: false
            },
            Battery {
                has_battery: true,
                level: 51,
                is_charging: false
            }
        ));
        let full = Battery {
            has_battery: true,
            level: 100,
            is_charging: true,
        };
        assert!(battery.update(full));
        assert_eq!(battery, full);
        assert!(!battery.update(full));
        assert!(battery.update(Battery { level: 99, ..full }));
        assert!(battery.update(Battery {
            is_charging: false,
            level: 99,
            ..full
        }));
        assert!(battery.update(Battery {
            has_battery: false,
            is_charging: false,
            level: 99,
        }));
        assert!(!battery.update(Battery {
            has_battery: false,
            is_charging: false,
            level: 99,
        }));
    }

    #[test]
    fn network_keeps_the_ip_and_the_plane_mode() {
        let mut network = Network::new(true, true);
        assert!(!network.is_connected());
        assert!(!network.is_plane_mode());
        assert!(network.is_plane_mode_supported());
        // Empty IP, no plane mode: not a change.
        assert!(!network.update(b"", false, true));
        assert!(network.update(b"192.168.1.2", false, true));
        assert!(network.is_connected());
        assert!(!network.is_plane_mode());
        // Same IP: no change.
        assert!(!network.update(b"192.168.1.2", false, true));
        // Plane mode is a change; the IP stays.
        assert!(network.update(b"192.168.1.2", true, true));
        assert!(network.is_plane_mode());
        assert!(!network.update(b"192.168.1.2", true, true));
        // Another address counts as a change even when connected.
        assert!(network.update(b"10.0.0.1", true, true));
        assert!(!network.update(b"10.0.0.1", true, true));
        // Going offline is a change; plane mode is dropped when the handler disappears.
        assert!(network.update(b"", false, true));
        assert!(!network.is_connected());
        assert!(!network.is_plane_mode());
        assert!(network.update(b"10.0.0.1", false, true));
        assert!(network.update(b"10.0.0.1", true, true));
        assert!(network.is_plane_mode());
        assert!(network.update(b"10.0.0.1", true, false));
        assert!(!network.is_plane_mode());
    }

    #[test]
    fn plane_mode_is_never_on_when_it_is_not_supported() {
        for supported in [false, true] {
            for external in [false, true] {
                let mut network = Network::new(external, supported);
                let can_use_plane_mode = external && supported;
                assert_eq!(network.is_plane_mode_supported(), can_use_plane_mode);
                network.update(b"1.2.3.4", true, external);
                assert_eq!(network.is_plane_mode(), can_use_plane_mode);

                let mut known = Network::with_plane_mode_supported(can_use_plane_mode);
                assert_eq!(known.is_plane_mode_supported(), can_use_plane_mode);
                known.update_plane_mode(b"1.2.3.4", true);
                assert_eq!(known.is_plane_mode(), can_use_plane_mode);
            }
        }
    }
}
