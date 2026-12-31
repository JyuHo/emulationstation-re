//! The pure state and rules around the motion sensors of the pads and the light guns: the calibration session,
//! the checks of a reading, the events of a gun and the moving average that stabilizes its aim.

use crate::motion::{self, Calibration, Collector, CollectorResult, Sample, Tilt};
use std::collections::VecDeque;

pub const CALIBRATION_SAMPLES: i32 = 90;

/// `MotionCalibrationStage` of `ControllerMotionTypes.h`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(u8)]
pub enum Stage {
    #[default]
    Idle = 0,
    Running = 1,
    Done = 2,
    Unstable = 3,
    Failed = 4,
}

/// The state of the calibration of the selected pad.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct CalibrationStatus {
    pub stage: Stage,
    pub device_id: i32,
    pub samples: i32,
    pub target: i32,
}

/// The end of a calibration collection.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Collected {
    pub samples: i32,
    pub target: i32,
    pub result: CollectorResult,
    pub calibration: Option<Calibration>,
}

/// The calibration session of `ControllerMotion`: the collector and its status.
#[derive(Default)]
pub struct MotionState {
    status: CalibrationStatus,
    collector: Option<Collector>,
}

impl MotionState {
    pub fn status(&self) -> CalibrationStatus {
        self.status
    }

    /// A pad changed: a running calibration is cancelled and marked as failed.
    pub fn rebuild(&mut self) {
        let was_calibrating = self.collector.is_some() && self.status.stage == Stage::Running;
        self.collector = None;
        if was_calibrating {
            self.status.stage = Stage::Failed;
            self.status.samples = 0;
        }
    }

    /// Starts a calibration of a pad that exists.
    pub fn start(&mut self, device_id: i32) {
        self.collector = Some(Collector::new(CALIBRATION_SAMPLES));
        self.status = CalibrationStatus {
            stage: Stage::Running,
            device_id,
            samples: 0,
            target: CALIBRATION_SAMPLES,
        };
    }

    /// Cancels a running calibration and forgets its status, as `cancelCalibration`.
    pub fn cancel(&mut self) {
        let was_running = self.status.stage == Stage::Running;
        self.collector = None;
        if was_running {
            self.status = CalibrationStatus::default();
        }
    }

    /// Drops the collector when a reset starts for the pad, before the file is cleared.
    pub fn drop_collector_for(&mut self, device_id: i32) {
        if self.status.device_id == device_id && self.status.stage == Stage::Running {
            self.collector = None;
        }
    }

    /// Forgets the status after the calibration of a pad was cleared from the file.
    pub fn clear_status(&mut self, device_id: i32) {
        if self.status.device_id == device_id {
            self.status = CalibrationStatus::default();
        }
    }

    /// Adds a reading of the pad being calibrated. Returns the end of the collection when it is complete (or before,
    /// when the readings are too unstable or too few), as `finishCalibration` did.
    pub fn add_sample(&mut self, device_id: i32, sample: &Sample) -> Option<Collected> {
        let collector = self.collector.as_mut()?;
        if device_id != self.status.device_id {
            return None;
        }
        if !collector.add(*sample) {
            self.status.samples = collector.count();
            return None;
        }
        let samples = collector.count();
        let target = collector.target();
        self.status.samples = samples;
        self.status.target = target;
        let result = collector.finish();
        self.collector = None;
        match result {
            Ok(calibration) => Some(Collected {
                samples,
                target,
                result: CollectorResult::Done,
                calibration: Some(calibration),
            }),
            Err(result) => {
                self.status.stage = if result == CollectorResult::Unstable {
                    Stage::Unstable
                } else {
                    Stage::Failed
                };
                Some(Collected {
                    samples,
                    target,
                    result,
                    calibration: None,
                })
            }
        }
    }

    /// The file of the calibration was saved, or could not be.
    pub fn finish_saved(&mut self, saved: bool) {
        self.status.stage = if saved { Stage::Done } else { Stage::Failed };
    }
}

/// Whether a reading of the sensors is usable: finite, and with gravity near its usual strength.
pub fn sample_valid(sample: &Sample) -> bool {
    sample.is_valid()
}

/// The reading of a pad shown by the calibration page: calibrated when it has a calibration.
pub fn live_sample(calibrated: bool, calibration: &Calibration, sample: &Sample) -> Sample {
    if calibrated {
        calibration.apply(sample)
    } else {
        *sample
    }
}

/// The tilt of a pad shown by the calibration page: only calibrated pads with a reading have one.
pub fn live_tilt(
    calibrated: bool,
    has_sample: bool,
    calibration: &Calibration,
    sample: &Sample,
) -> Option<Tilt> {
    if !calibrated || !has_sample {
        return None;
    }
    motion::tilt(calibration, sample)
}

/// The action of a key event of a light gun.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum GunKeyAction {
    None = 0,
    CalibrationStart = 1,
    CalibrationStop = 2,
    Left = 3,
    Right = 4,
    Middle = 5,
    Select = 6,
    Up = 7,
    Down = 8,
    LeftPad = 9,
    RightPad = 10,
}

/// The kernel codes used by the guns (`linux/input-event-codes.h`).
pub const KEY_CONFIG: i32 = 171;
pub const BTN_1: i32 = 0x101;
pub const BTN_5: i32 = 0x105;
pub const BTN_6: i32 = 0x106;
pub const BTN_7: i32 = 0x107;
pub const BTN_8: i32 = 0x108;
pub const BTN_LEFT: i32 = 0x110;
pub const BTN_RIGHT: i32 = 0x111;
pub const BTN_MIDDLE: i32 = 0x112;

/// What a key event of a gun does, and whether the button is down.
pub fn gun_key_action(code: i32, value: i32) -> (GunKeyAction, bool) {
    match code {
        KEY_CONFIG => (
            if value == 1 {
                GunKeyAction::CalibrationStart
            } else {
                GunKeyAction::CalibrationStop
            },
            false,
        ),
        BTN_LEFT => (GunKeyAction::Left, value != 0),
        BTN_RIGHT => (GunKeyAction::Right, value != 0),
        BTN_MIDDLE => (GunKeyAction::Middle, value != 0),
        BTN_1 => (GunKeyAction::Select, value != 0),
        BTN_5 => (GunKeyAction::Up, value != 0),
        BTN_6 => (GunKeyAction::Down, value != 0),
        BTN_7 => (GunKeyAction::LeftPad, value != 0),
        BTN_8 => (GunKeyAction::RightPad, value != 0),
        _ => (GunKeyAction::None, false),
    }
}

/// The buttons of a gun that are sent to ES.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct GunButtons {
    pub up: bool,
    pub down: bool,
    pub left: bool,
    pub right: bool,
    pub start: bool,
    pub select: bool,
}

/// A button of a gun that changed, with its kernel code and new state.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct GunButtonEvent {
    pub code: i32,
    pub pressed: bool,
}

/// The buttons of a gun that changed since `before`, in the order of `GunManager::updateGuns`.
pub fn gun_button_events(before: &GunButtons, now: &GunButtons) -> Vec<GunButtonEvent> {
    let mut events = Vec::with_capacity(6);
    let pairs = [
        (before.up, now.up, BTN_5),
        (before.down, now.down, BTN_6),
        (before.left, now.left, BTN_7),
        (before.right, now.right, BTN_8),
        (before.start, now.start, BTN_MIDDLE),
        (before.select, now.select, BTN_1),
    ];
    for (old, new, code) in pairs {
        if old != new {
            events.push(GunButtonEvent { code, pressed: new });
        }
    }
    events
}

/// The normalized place of a gun on an axis, as `updateGunPosition` computes it.
pub fn normalized_position(value: i32, minimum: i32, maximum: i32) -> f32 {
    value.wrapping_sub(minimum) as f32 / maximum.wrapping_sub(minimum) as f32
}

/// Whether a gun moved further than its tolerance.
pub fn gun_position_changed(before: (f32, f32), after: (f32, f32), tolerance: f32) -> bool {
    (before.0 - after.0).abs() > tolerance || (before.1 - after.1).abs() > tolerance
}

/// Whether the gun has been idle for more than five seconds (`Gun::isLastTickElapsed`).
pub fn gun_tick_elapsed(now: u64, last_tick: i32, calibrating: bool) -> bool {
    if calibrating {
        return false;
    }
    last_tick == 0 || now.wrapping_sub(last_tick as i64 as u64) > 5000
}

/// The moving average of the aim of a gun (`Stabilizer` of `GunManagerInput.cpp`).
pub struct Stabilizer {
    window_size: usize,
    buffer: VecDeque<(f32, f32)>,
}

impl Default for Stabilizer {
    fn default() -> Self {
        Self::new()
    }
}

impl Stabilizer {
    pub fn new() -> Self {
        let window_size = 6;
        Self {
            window_size,
            buffer: std::iter::repeat_n((0.0, 0.0), window_size).collect(),
        }
    }

    pub fn add(&mut self, x: f32, y: f32) {
        self.buffer.push_back((x, y));
        if self.buffer.len() > self.window_size {
            self.buffer.pop_front();
        }
    }

    pub fn position(&self) -> (f32, f32) {
        if self.buffer.is_empty() {
            return (0.0, 0.0);
        }
        let (sum_x, sum_y) = self
            .buffer
            .iter()
            .fold((0.0f32, 0.0f32), |(x, y), (px, py)| (x + px, y + py));
        let count = self.buffer.len() as f32;
        (sum_x / count, sum_y / count)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::motion::Vec3;

    fn still(x: f32, y: f32, z: f32) -> Sample {
        Sample {
            gyro: Vec3::new(0.0, 0.0, 0.0),
            accel: Vec3::new(x, y, z),
        }
    }

    #[test]
    fn readings_are_checked() {
        assert!(sample_valid(&still(0.0, 9.8, 0.0)));
        assert!(sample_valid(&still(0.0, 1.0, 0.0)));
        assert!(sample_valid(&still(0.0, 30.0, 0.0)));
        assert!(!sample_valid(&still(0.0, 0.99, 0.0)));
        assert!(!sample_valid(&still(0.0, 30.01, 0.0)));
        let mut bad = still(0.0, 9.8, 0.0);
        bad.gyro.x = f32::NAN;
        assert!(!sample_valid(&bad));
    }

    #[test]
    fn calibration_session() {
        let mut state = MotionState::default();
        assert_eq!(state.status().stage, Stage::Idle);
        state.start(7);
        assert_eq!(state.status().device_id, 7);
        assert_eq!(state.status().target, 90);
        assert_eq!(state.status().stage, Stage::Running);

        let going = state.add_sample(7, &still(0.0, 9.8, 0.0));
        assert!(going.is_none());
        assert_eq!(state.status().samples, 1);
        assert!(state.add_sample(8, &still(0.0, 9.8, 0.0)).is_none());
        assert_eq!(state.status().samples, 1);

        let mut last = None;
        for _ in 1..CALIBRATION_SAMPLES {
            last = state.add_sample(7, &still(0.0, 9.8, 0.0));
        }
        let collected = last.expect("the collection ends");
        assert_eq!(collected.samples, 90);
        assert_eq!(collected.target, 90);
        assert_eq!(collected.result, CollectorResult::Done);
        assert!(collected.calibration.is_some());
        // The collector is finished; the stage waits for the file
        assert_eq!(state.status().stage, Stage::Running);
        assert!(state.add_sample(7, &still(0.0, 9.8, 0.0)).is_none());
        state.finish_saved(true);
        assert_eq!(state.status().stage, Stage::Done);

        // Unstable readings fail at the end
        state.start(7);
        for _ in 0..CALIBRATION_SAMPLES {
            let _ = state.add_sample(7, &still(0.0, 9.8, 0.0));
        }
        state.finish_saved(true);
        state.start(7);
        let mut unstable = None;
        for index in 0..CALIBRATION_SAMPLES {
            let sample = if index % 2 == 0 {
                still(0.0, 9.8, 0.0)
            } else {
                still(0.0, 12.0, 0.0)
            };
            unstable = state.add_sample(7, &sample);
        }
        let collected = unstable.expect("the collection ends");
        assert_eq!(collected.result, CollectorResult::Unstable);
        assert_eq!(state.status().stage, Stage::Unstable);

        // A pad change cancels a running calibration as failed
        state.start(9);
        state.rebuild();
        assert_eq!(state.status().stage, Stage::Failed);
        assert_eq!(state.status().samples, 0);
        state.start(9);
        state.cancel();
        assert_eq!(state.status(), CalibrationStatus::default());

        // Resetting drops the collector first, then clears the status after the file
        state.start(4);
        state.drop_collector_for(5);
        assert!(state.add_sample(4, &still(0.0, 9.8, 0.0)).is_none());
        assert_eq!(state.status().stage, Stage::Running);
        state.drop_collector_for(4);
        assert_eq!(state.status().stage, Stage::Running);
        state.clear_status(4);
        assert_eq!(state.status(), CalibrationStatus::default());
    }

    #[test]
    fn calibration_save_failure() {
        let mut state = MotionState::default();
        state.start(1);
        for _ in 0..CALIBRATION_SAMPLES {
            let _ = state.add_sample(1, &still(0.0, 9.8, 0.0));
        }
        state.finish_saved(false);
        assert_eq!(state.status().stage, Stage::Failed);
    }

    #[test]
    fn live_values() {
        let calibration = Calibration {
            gyro_bias: Vec3::new(0.1, 0.2, 0.3),
            accel_neutral: Vec3::new(0.0, 1.0, 0.0),
        };
        let sample = Sample {
            gyro: Vec3::new(1.1, 2.2, 3.3),
            accel: Vec3::new(0.0, 9.80665, 0.0),
        };
        let raw = live_sample(false, &calibration, &sample);
        assert_eq!(raw, sample);
        let applied = live_sample(true, &calibration, &sample);
        assert!((applied.gyro.x - 1.0).abs() < 1e-5);
        assert!(live_tilt(false, true, &calibration, &sample).is_none());
        assert!(live_tilt(true, false, &calibration, &sample).is_none());
        assert!(live_tilt(true, true, &calibration, &sample).is_some());
    }

    #[test]
    fn gun_key_codes() {
        assert_eq!(
            gun_key_action(KEY_CONFIG, 1),
            (GunKeyAction::CalibrationStart, false)
        );
        assert_eq!(
            gun_key_action(KEY_CONFIG, 0),
            (GunKeyAction::CalibrationStop, false)
        );
        assert_eq!(
            gun_key_action(KEY_CONFIG, -1),
            (GunKeyAction::CalibrationStop, false)
        );
        assert_eq!(gun_key_action(BTN_LEFT, 2), (GunKeyAction::Left, true));
        assert_eq!(gun_key_action(BTN_RIGHT, 0), (GunKeyAction::Right, false));
        assert_eq!(gun_key_action(BTN_MIDDLE, 1), (GunKeyAction::Middle, true));
        assert_eq!(gun_key_action(BTN_1, 1), (GunKeyAction::Select, true));
        assert_eq!(gun_key_action(BTN_5, 1), (GunKeyAction::Up, true));
        assert_eq!(gun_key_action(BTN_8, 0), (GunKeyAction::RightPad, false));
        assert_eq!(gun_key_action(999, 1), (GunKeyAction::None, false));
    }

    #[test]
    fn gun_buttons_and_position() {
        let before = GunButtons::default();
        let now = GunButtons {
            right: true,
            select: true,
            ..GunButtons::default()
        };
        assert_eq!(
            gun_button_events(&before, &now),
            [
                GunButtonEvent {
                    code: BTN_8,
                    pressed: true
                },
                GunButtonEvent {
                    code: BTN_1,
                    pressed: true
                }
            ]
        );
        assert!(gun_button_events(&now, &now).is_empty());
        assert_eq!(normalized_position(5, 0, 10), 0.5);
        assert_eq!(normalized_position(-5, -10, 10), 0.25);
        assert!(normalized_position(0, 0, 0).is_nan());
        assert!(!gun_position_changed((0.5, 0.5), (0.51, 0.5), 0.01));
        assert!(gun_position_changed((0.5, 0.5), (0.52, 0.5), 0.01));
        assert!(gun_position_changed((0.5, 0.5), (0.5, 0.4), 0.01));
        assert!(gun_tick_elapsed(1000, 0, false));
        assert!(!gun_tick_elapsed(1000, 1000, false));
        assert!(!gun_tick_elapsed(6000, 1000, false));
        assert!(gun_tick_elapsed(6001, 1000, false));
        assert!(!gun_tick_elapsed(10000, 1000, true));
    }

    #[test]
    fn stabilizer_average() {
        let mut stabilizer = Stabilizer::new();
        assert_eq!(stabilizer.position(), (0.0, 0.0));
        stabilizer.add(6.0, 12.0);
        assert_eq!(stabilizer.position(), (1.0, 2.0));
        for _ in 0..5 {
            stabilizer.add(6.0, 12.0);
        }
        assert_eq!(stabilizer.position(), (6.0, 12.0));
        stabilizer.add(0.0, 0.0);
        assert_eq!(stabilizer.position(), (5.0, 10.0));
    }
}
