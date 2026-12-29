//! The motion sensors of the pads: the reports of the controllers and their calibration.

use crate::bytes;
use crate::settings::to_path;
use crate::text::Text;
use es_utils::motion::{
    self, Calibration, Collector, CollectorResult, Sample, SensorKind, Tilt, TiltEvents,
    TiltNavigator,
};

#[no_mangle]
pub extern "C" fn es_motion_sensor_kind(vendor: u16, product: u16) -> SensorKind {
    motion::sensor_kind(vendor, product)
}

/// Reads a raw HID report. False if it is not a report of a sensor.
///
/// # Safety
/// `data` points to `length` readable bytes, and `out` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_motion_parse_report(
    vendor: u16,
    product: u16,
    data: *const u8,
    length: usize,
    out: &mut Sample,
) -> bool {
    // SAFETY: guaranteed by the caller
    let report = unsafe { bytes(data, length) };
    let Some(sample) = motion::parse_report(motion::sensor_kind(vendor, product), report) else {
        return false;
    };
    *out = sample;
    true
}

#[no_mangle]
pub extern "C" fn es_motion_calibration_valid(calibration: &Calibration) -> bool {
    calibration.is_valid()
}

#[no_mangle]
pub extern "C" fn es_motion_apply(calibration: &Calibration, sample: &Sample, out: &mut Sample) {
    *out = calibration.apply(sample);
}

#[no_mangle]
pub extern "C" fn es_motion_tilt(
    calibration: &Calibration,
    sample: &Sample,
    out: &mut Tilt,
) -> bool {
    let Some(tilt) = motion::tilt(calibration, sample) else {
        return false;
    };
    *out = tilt;
    true
}

#[no_mangle]
pub extern "C" fn es_tilt_navigator_new() -> *mut TiltNavigator {
    Box::into_raw(Box::new(TiltNavigator::new()))
}

/// # Safety
/// `navigator` comes from `es_tilt_navigator_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_tilt_navigator_free(navigator: *mut TiltNavigator) {
    if !navigator.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(navigator) });
    }
}

/// One step of the tilt navigation: the directions to release and press, 0 when there is none.
///
/// # Safety
/// `navigator` comes from `es_tilt_navigator_new`, and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_tilt_navigator_update(
    navigator: &mut TiltNavigator,
    delta: i32,
    has_tilt: bool,
    right: f32,
    down: f32,
    sensitivity: Text,
    speed: Text,
    enabled: bool,
) -> TiltEvents {
    // SAFETY: guaranteed by the caller
    let (sensitivity, speed) = unsafe { (sensitivity.get(), speed.get()) };
    let tilt = has_tilt.then_some(Tilt { right, down });
    navigator.update(
        delta,
        tilt,
        motion::tilt_settings(sensitivity, speed),
        enabled,
    )
}

/// Forgets the direction that was held, and gives it so that it can be released.
#[no_mangle]
pub extern "C" fn es_tilt_navigator_reset(navigator: &mut TiltNavigator) -> i32 {
    navigator.reset()
}

#[no_mangle]
pub extern "C" fn es_motion_collector_new(target: i32) -> *mut Collector {
    Box::into_raw(Box::new(Collector::new(target)))
}

/// # Safety
/// `collector` comes from `es_motion_collector_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_motion_collector_free(collector: *mut Collector) {
    if !collector.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(collector) });
    }
}

#[no_mangle]
pub extern "C" fn es_motion_collector_add(collector: &mut Collector, sample: &Sample) -> bool {
    collector.add(*sample)
}

#[no_mangle]
pub extern "C" fn es_motion_collector_count(collector: &Collector) -> i32 {
    collector.count()
}

#[no_mangle]
pub extern "C" fn es_motion_collector_target(collector: &Collector) -> i32 {
    collector.target()
}

/// True and the calibration in `out` when the readings were still enough.
#[no_mangle]
pub extern "C" fn es_motion_collector_finish(
    collector: &Collector,
    out: &mut Calibration,
) -> CollectorResult {
    match collector.finish() {
        Ok(calibration) => {
            *out = calibration;
            CollectorResult::Done
        }
        Err(result) => result,
    }
}

/// The calibration of a pad in the file, if it has one.
///
/// # Safety
/// The texts are valid, and `out` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_motion_load(
    path: Text,
    guid: Text,
    name: Text,
    out: &mut Calibration,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, guid, name) = unsafe { (path.get(), guid.get(), name.get()) };
    // SAFETY: the file path came from a valid text
    let Some(calibration) = motion::load(to_path(path), guid, name) else {
        return false;
    };
    *out = calibration;
    true
}

/// Saves the calibration of a pad. True if the file was written.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_motion_save(
    path: Text,
    guid: Text,
    name: Text,
    calibration: &Calibration,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, guid, name) = unsafe { (path.get(), guid.get(), name.get()) };
    // SAFETY: the file path came from a valid text
    motion::save(to_path(path), guid, name, calibration).is_ok()
}

/// Removes the calibration of a pad. True if the file was written.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_motion_clear(path: Text, guid: Text, name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, guid, name) = unsafe { (path.get(), guid.get(), name.get()) };
    // SAFETY: the file path came from a valid text
    motion::clear(to_path(path), guid, name).is_ok()
}
