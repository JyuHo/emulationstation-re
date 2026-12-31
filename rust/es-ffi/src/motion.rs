//! The motion sensors of the pads: the reports of the controllers and their calibration.

use crate::bytes;
use crate::settings::to_path;
use crate::text::{sink, Append, Text};
use es_utils::motion::{
    self, Calibration, Collector, CollectorResult, Sample, SensorKind, Status, Tilt,
};
use es_utils::settings_page::Label as PageLabel;
use es_utils::theme_page::Shown;
use std::ffi::c_void;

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

/// What is given to C++ for a piece of text of the calibration page.
#[repr(C)]
pub struct MotionPiece {
    text: Text,
    is_translated: bool,
}

impl From<Shown<'_>> for MotionPiece {
    fn from(piece: Shown) -> Self {
        Self {
            text: piece.text.into(),
            is_translated: piece.is_translated,
        }
    }
}

type Say = unsafe extern "C" fn(context: *mut c_void, piece: MotionPiece);
type Measure = unsafe extern "C" fn(context: *mut c_void, piece: MotionPiece) -> f32;

/// The labels of the calibration page, measured by C++ to find the width left for the values.
///
/// # Safety
/// `measure` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_motion_value_width(
    menu_width: f32,
    context: *mut c_void,
    measure: Measure,
) -> f32 {
    motion::value_width(menu_width, |label: PageLabel| {
        let piece = MotionPiece {
            text: label.text.as_bytes().into(),
            is_translated: label.is_translated,
        };
        // SAFETY: guaranteed by the caller
        unsafe { measure(context, piece) }
    })
}

/// The status of the calibration of the selected pad.
///
/// # Safety
/// The template is valid and `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_motion_status_text(
    status: &Status,
    calibrating_template: Text,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let template = unsafe { calibrating_template.get() };
    let mut out = |piece: Shown| {
        // SAFETY: guaranteed by the caller
        unsafe { say(context, piece.into()) }
    };
    motion::status_text(status, template, &mut out);
}

/// The values of the gyroscope, or a dash without a reading.
///
/// # Safety
/// `sample` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_motion_gyro_text(
    has_sample: bool,
    sample: &Sample,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    if has_sample {
        out(&motion::gyro_text(sample));
    } else {
        out(b"-");
    }
}

/// The values of the accelerometer, or a dash without a reading.
///
/// # Safety
/// `sample` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_motion_accel_text(
    has_sample: bool,
    sample: &Sample,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    if has_sample {
        out(&motion::accel_text(sample));
    } else {
        out(b"-");
    }
}

/// The tilt of the selected pad.
///
/// # Safety
/// The template is valid, `tilt` is valid, and `say` accepts `context`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_motion_tilt_text(
    has_sample: bool,
    has_tilt: bool,
    calibrated: bool,
    tilt: &Tilt,
    template: Text,
    context: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let template = unsafe { template.get() };
    let mut out = |piece: Shown| {
        // SAFETY: guaranteed by the caller
        unsafe { say(context, piece.into()) }
    };
    motion::tilt_text(has_sample, has_tilt, calibrated, tilt, template, &mut out);
}

/// Counts the time of the calibration page: true when the values have to be read again.
#[no_mangle]
pub extern "C" fn es_motion_refresh_due(timer: &mut i32, delta: i32) -> bool {
    motion::refresh_due(timer, delta)
}
