//! The motion sensors of the pads: the reports of the controllers, their calibration, and the tilt of the pad.
//!
//! The values are the ones of SDL: the gyroscope in radians per second and the accelerometer in metres per second
//! squared. The calibration keeps the average of the gyroscope at rest as its bias, and the direction of gravity
//! when the pad lies flat as its neutral tilt.

use crate::numbers::general;
use crate::replace::{replace, Kind};
use crate::xml::{self, Document, Error};
use crate::xml_tree::{children, Tree, ROOT};
use std::io;
use std::path::Path;

const GRAVITY: f32 = 9.80665;
const DEG_TO_RAD: f32 = std::f32::consts::PI / 180.0;

/// The units that SDL gives when it has no calibration data of the controller.
const SONY_GYRO_SCALE: f32 = DEG_TO_RAD / 16.0;
const SONY_ACCEL_SCALE: f32 = GRAVITY / 8192.0;
const SWITCH_GYRO_SCALE: f32 = DEG_TO_RAD / 14.2842;
const SWITCH_ACCEL_SCALE: f32 = GRAVITY / 4096.0;

/// A vector of three axes.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Vec3 {
    pub x: f32,
    pub y: f32,
    pub z: f32,
}

impl Vec3 {
    pub const fn new(x: f32, y: f32, z: f32) -> Self {
        Self { x, y, z }
    }

    pub fn dot(self, other: Self) -> f32 {
        self.x * other.x + self.y * other.y + self.z * other.z
    }

    pub fn cross(self, other: Self) -> Self {
        Self::new(
            self.y * other.z - self.z * other.y,
            self.z * other.x - self.x * other.z,
            self.x * other.y - self.y * other.x,
        )
    }

    pub fn length(self) -> f32 {
        self.dot(self).sqrt()
    }

    pub fn is_finite(self) -> bool {
        self.x.is_finite() && self.y.is_finite() && self.z.is_finite()
    }

    pub fn normalized(self) -> Option<Self> {
        let length = self.length();
        (length > 1e-6 && length.is_finite())
            .then(|| Self::new(self.x / length, self.y / length, self.z / length))
    }

    fn sub(self, other: Self) -> Self {
        Self::new(self.x - other.x, self.y - other.y, self.z - other.z)
    }

    fn mul(self, factor: f32) -> Self {
        Self::new(self.x * factor, self.y * factor, self.z * factor)
    }
}

/// A reading of the gyroscope and the accelerometer of a pad.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Sample {
    pub gyro: Vec3,
    pub accel: Vec3,
}

impl Sample {
    pub fn is_valid(&self) -> bool {
        if !self.gyro.is_finite() || !self.accel.is_finite() {
            return false;
        }
        let gravity = self.accel.length();
        (1.0..=30.0).contains(&gravity)
    }
}

/// What was measured when the pad was still: the zero of the gyroscope and the direction of gravity when flat.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Calibration {
    pub gyro_bias: Vec3,
    pub accel_neutral: Vec3,
}

impl Calibration {
    pub fn is_valid(&self) -> bool {
        if !self.gyro_bias.is_finite() || !self.accel_neutral.is_finite() {
            return false;
        }
        let length = self.accel_neutral.length();
        length > 0.5 && length < 1.5
    }

    /// The reading with the zero of the gyroscope removed.
    pub fn apply(&self, sample: &Sample) -> Sample {
        if !self.is_valid() {
            return *sample;
        }
        Sample {
            gyro: sample.gyro.sub(self.gyro_bias),
            accel: sample.accel,
        }
    }
}

/// The tilt of the pad, in degrees: to the right and towards the top edge (down on a screen).
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Tilt {
    pub right: f32,
    pub down: f32,
}

/// The tilt of the pad from its neutral direction. The axes of the sensor are those of SDL: X to the right,
/// Y up and Z towards the user.
pub fn tilt(calibration: &Calibration, sample: &Sample) -> Option<Tilt> {
    if !calibration.is_valid() || !sample.accel.is_finite() {
        return None;
    }
    let up = calibration.accel_neutral.normalized()?;
    let current = sample.accel.normalized()?;
    let x_axis = Vec3::new(1.0, 0.0, 0.0);
    let mut right = x_axis.sub(up.mul(x_axis.dot(up)));
    if right.length() < 1e-4 {
        let z_axis = Vec3::new(0.0, 0.0, 1.0);
        right = z_axis.sub(up.mul(z_axis.dot(up)));
    }
    let right = right.normalized()?;
    // With the pad flat (up = +Y), the top edge points to -Z, and up x right is -Z.
    let forward = up.cross(right).normalized()?;
    let right_angle = (-current.dot(right)).atan2(current.dot(up));
    let down_angle = (-current.dot(forward)).atan2(current.dot(up));
    Some(Tilt {
        right: right_angle.to_degrees(),
        down: down_angle.to_degrees(),
    })
}

/// The directions of the tilt navigation, as the C interface numbers them.
pub const TILT_UP: i32 = 1;
pub const TILT_DOWN: i32 = 2;
pub const TILT_LEFT: i32 = 3;
pub const TILT_RIGHT: i32 = 4;

/// What the menus do when the pad tilts.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct TiltSettings {
    /// Degrees needed to start moving in a direction.
    pub deadzone: f32,
    /// Degrees under which a direction that moves stops.
    pub release: f32,
    /// Milliseconds before a direction moves again.
    pub initial_delay: i32,
    /// Milliseconds between two moves while the pad stays tilted.
    pub repeat: i32,
}

/// The rows of the settings that name a sensitivity and a speed.
pub fn tilt_settings(sensitivity: &[u8], speed: &[u8]) -> TiltSettings {
    let (deadzone, release) = match sensitivity {
        b"low" => (16.0, 11.0),
        b"high" => (6.0, 4.0),
        _ => (10.0, 7.0),
    };
    let (initial_delay, repeat) = match speed {
        b"slow" => (600, 300),
        b"fast" => (180, 90),
        _ => (350, 160),
    };
    TiltSettings {
        deadzone,
        release,
        initial_delay,
        repeat,
    }
}

/// The input events that the tilt navigation asks to send: a release, a press, or both when the direction changes.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct TiltEvents {
    pub release: i32,
    pub press: i32,
}

/// The direction that the menu has while the pad is tilted. A direction is pressed once, then again after the
/// initial delay and every repeat interval, and released when the pad comes back to its centre.
#[derive(Default)]
pub struct TiltNavigator {
    held: i32,
    timer: i32,
}

impl TiltNavigator {
    pub fn new() -> Self {
        Self::default()
    }

    /// Forgets the direction that was held, and gives it so that the caller can release it.
    pub fn reset(&mut self) -> i32 {
        std::mem::take(&mut self.held)
    }

    fn threshold(&self, direction: i32, settings: TiltSettings) -> f32 {
        if self.held == direction {
            settings.release
        } else {
            settings.deadzone
        }
    }

    fn direction(&self, tilt: Tilt, settings: TiltSettings) -> i32 {
        let x = if tilt.right >= self.threshold(TILT_RIGHT, settings) {
            Some(TILT_RIGHT)
        } else if tilt.right <= -self.threshold(TILT_LEFT, settings) {
            Some(TILT_LEFT)
        } else {
            None
        };
        let y = if tilt.down >= self.threshold(TILT_DOWN, settings) {
            Some(TILT_DOWN)
        } else if tilt.down <= -self.threshold(TILT_UP, settings) {
            Some(TILT_UP)
        } else {
            None
        };
        match (x, y) {
            (Some(right), Some(_)) if tilt.right.abs() >= tilt.down.abs() => right,
            (Some(_), Some(down)) => down,
            (Some(right), None) => right,
            (None, Some(down)) => down,
            (None, None) => 0,
        }
    }

    /// One step of the navigation. `delta` is in milliseconds.
    pub fn update(
        &mut self,
        delta: i32,
        tilt: Option<Tilt>,
        settings: TiltSettings,
        enabled: bool,
    ) -> TiltEvents {
        let desired = if enabled {
            tilt.map_or(0, |tilt| self.direction(tilt, settings))
        } else {
            0
        };
        if desired != self.held {
            let events = TiltEvents {
                release: self.held,
                press: desired,
            };
            self.held = desired;
            self.timer = if desired != 0 {
                settings.initial_delay
            } else {
                0
            };
            return events;
        }
        if self.held == 0 {
            return TiltEvents::default();
        }
        self.timer -= delta.max(0);
        if self.timer <= 0 {
            self.timer = settings.repeat.max(1);
            return TiltEvents {
                release: 0,
                press: self.held,
            };
        }
        TiltEvents::default()
    }
}

/// The family of reports of a controller that has motion sensors.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SensorKind {
    None = 0,
    Ds4 = 1,
    Ds5 = 2,
    Switch = 3,
    SwitchRight = 4,
}

/// The parser of the reports of a controller, if it has motion sensors.
pub fn sensor_kind(vendor: u16, product: u16) -> SensorKind {
    match (vendor, product) {
        (0x054c, 0x05c4 | 0x09cc | 0x0ba0) => SensorKind::Ds4,
        (0x054c, 0x0ce6 | 0x0df2) => SensorKind::Ds5,
        (0x057e, 0x2007) => SensorKind::SwitchRight,
        (0x057e, 0x2006 | 0x2009 | 0x200e) => SensorKind::Switch,
        _ => SensorKind::None,
    }
}

fn le_i16(data: &[u8], at: usize) -> f32 {
    let low = data[at] as u16;
    let high = data[at + 1] as u16;
    (low | (high << 8)) as i16 as f32
}

fn axes(data: &[u8], gyro: usize, accel: usize, gyro_scale: f32, accel_scale: f32) -> Sample {
    let gyro = Vec3::new(
        le_i16(data, gyro) * gyro_scale,
        le_i16(data, gyro + 2) * gyro_scale,
        le_i16(data, gyro + 4) * gyro_scale,
    );
    let accel = Vec3::new(
        le_i16(data, accel) * accel_scale,
        le_i16(data, accel + 2) * accel_scale,
        le_i16(data, accel + 4) * accel_scale,
    );
    Sample { gyro, accel }
}

/// Reads a raw HID report of the controller. The report includes its identifier.
pub fn parse_report(kind: SensorKind, report: &[u8]) -> Option<Sample> {
    match kind {
        SensorKind::Ds4 => parse_ds4(report),
        SensorKind::Ds5 => parse_ds5(report),
        SensorKind::Switch => parse_switch(report, false),
        SensorKind::SwitchRight => parse_switch(report, true),
        SensorKind::None => None,
    }
}

fn parse_ds4(report: &[u8]) -> Option<Sample> {
    let payload = match *report.first()? {
        0x01 if report.len() >= 25 => &report[1..],
        0x11..=0x19 if report.len() >= 27 => &report[3..],
        _ => return None,
    };
    Some(axes(payload, 12, 18, SONY_GYRO_SCALE, SONY_ACCEL_SCALE))
}

fn parse_ds5(report: &[u8]) -> Option<Sample> {
    let payload = match *report.first()? {
        0x01 if report.len() >= 28 => &report[1..],
        0x31 if report.len() >= 29 => &report[2..],
        _ => return None,
    };
    Some(axes(payload, 15, 21, SONY_GYRO_SCALE, SONY_ACCEL_SCALE))
}

fn parse_switch(report: &[u8], right: bool) -> Option<Sample> {
    if !matches!(report.first(), Some(0x30 | 0x31)) || report.len() < 25 {
        return None;
    }
    let payload = &report[1..];
    // The controller state is 12 bytes, then the first of the three IMU samples.
    let values = &payload[12..24];
    let gyro_scale = if right {
        -SWITCH_GYRO_SCALE
    } else {
        SWITCH_GYRO_SCALE
    };
    let accel_scale = if right {
        -SWITCH_ACCEL_SCALE
    } else {
        SWITCH_ACCEL_SCALE
    };
    // SDL puts the axes of every controller in the order of PlayStation: X right, Y up, Z towards the user.
    // The controller has X towards the triggers, Y to the left and Z up. The right Joy-Con has its sensor
    // turned around, which negates X and Y.
    let gyro = Vec3::new(
        -le_i16(values, 8) * gyro_scale,
        le_i16(values, 10) * gyro_scale,
        -le_i16(values, 6) * SWITCH_GYRO_SCALE,
    );
    let accel = Vec3::new(
        -le_i16(values, 2) * accel_scale,
        le_i16(values, 4) * accel_scale,
        -le_i16(values, 0) * SWITCH_ACCEL_SCALE,
    );
    Some(Sample { gyro, accel })
}

/// What the collector says when the calibration ends.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum CollectorResult {
    Done = 0,
    NoSamples = 1,
    Unstable = 2,
    BadSensor = 3,
}

const GYRO_STD_MAX: f32 = 0.08;
const ACCEL_STD_MAX: f32 = 0.8;

/// Collects readings of a pad at rest and makes its calibration.
#[derive(Default)]
pub struct Collector {
    target: i32,
    count: i32,
    gyro_sum: [f64; 3],
    gyro_square: [f64; 3],
    accel_sum: [f64; 3],
    accel_square: [f64; 3],
}

impl Collector {
    pub fn new(target: i32) -> Self {
        Self {
            target: target.max(1),
            ..Self::default()
        }
    }

    pub fn count(&self) -> i32 {
        self.count
    }

    pub fn target(&self) -> i32 {
        self.target
    }

    /// Adds one reading. It is complete once `count` reaches `target`, and the readings after that are left out.
    pub fn add(&mut self, sample: Sample) -> bool {
        if self.count >= self.target {
            return true;
        }
        if !sample.is_valid() {
            return false;
        }
        let gyro = [sample.gyro.x, sample.gyro.y, sample.gyro.z];
        let accel = [sample.accel.x, sample.accel.y, sample.accel.z];
        for axis in 0..3 {
            let g = f64::from(gyro[axis]);
            let a = f64::from(accel[axis]);
            self.gyro_sum[axis] += g;
            self.gyro_square[axis] += g * g;
            self.accel_sum[axis] += a;
            self.accel_square[axis] += a * a;
        }
        self.count += 1;
        self.count >= self.target
    }

    pub fn finish(&self) -> Result<Calibration, CollectorResult> {
        if self.count == 0 {
            return Err(CollectorResult::NoSamples);
        }
        let count = f64::from(self.count);
        let mut gyro = [0f64; 3];
        let mut accel = [0f64; 3];
        for axis in 0..3 {
            let g_mean = self.gyro_sum[axis] / count;
            let a_mean = self.accel_sum[axis] / count;
            let g_var = (self.gyro_square[axis] / count - g_mean * g_mean).max(0.0);
            let a_var = (self.accel_square[axis] / count - a_mean * a_mean).max(0.0);
            if g_var.sqrt() > f64::from(GYRO_STD_MAX) || a_var.sqrt() > f64::from(ACCEL_STD_MAX) {
                return Err(CollectorResult::Unstable);
            }
            gyro[axis] = g_mean;
            accel[axis] = a_mean;
        }
        let accel = Vec3::new(accel[0] as f32, accel[1] as f32, accel[2] as f32);
        let accel_neutral = accel.normalized().ok_or(CollectorResult::BadSensor)?;
        let calibration = Calibration {
            gyro_bias: Vec3::new(gyro[0] as f32, gyro[1] as f32, gyro[2] as f32),
            accel_neutral,
        };
        calibration
            .is_valid()
            .then_some(calibration)
            .ok_or(CollectorResult::BadSensor)
    }
}

/// The name of the file of the calibrations in the folder of the configuration.
pub const FILE_NAME: &str = "es_motion.cfg";

fn attribute<'a>(node: xml::Node<'a>, name: &[u8]) -> &'a [u8] {
    node.attribute(name).unwrap_or_default()
}

fn float(node: xml::Node, name: &[u8]) -> Option<f32> {
    let text = std::str::from_utf8(attribute(node, name)).ok()?;
    let value = text.trim().parse::<f32>().ok()?;
    value.is_finite().then_some(value)
}

fn read_node(node: xml::Node) -> Option<Calibration> {
    let calibration = Calibration {
        gyro_bias: Vec3::new(
            float(node, b"gyroX")?,
            float(node, b"gyroY")?,
            float(node, b"gyroZ")?,
        ),
        accel_neutral: Vec3::new(
            float(node, b"accelX")?,
            float(node, b"accelY")?,
            float(node, b"accelZ")?,
        ),
    };
    calibration.is_valid().then_some(calibration)
}

/// The calibration of a pad in the content of the file.
pub fn calibration_read(text: &[u8], guid: &[u8], name: &[u8]) -> Option<Calibration> {
    let text = xml::to_utf8(text);
    let document = Document::parse(&text).ok()?;
    let list = document.root().element(b"motionList")?;
    let found = list.elements(b"motionConfig").find_map(|node| {
        (attribute(node, b"deviceGUID") == guid && attribute(node, b"deviceName") == name)
            .then(|| read_node(node))
            .flatten()
    });
    found
}

fn write_float(value: f32) -> String {
    general(f64::from(value), 9)
}

fn append_calibration(
    tree: &mut Tree,
    list: u32,
    guid: &[u8],
    name: &[u8],
    calibration: &Calibration,
) {
    let node = tree.append(list, b"motionConfig");
    tree.add_attribute(node, b"deviceGUID", guid);
    tree.add_attribute(node, b"deviceName", name);
    for (prefix, vector) in [
        ("gyro", calibration.gyro_bias),
        ("accel", calibration.accel_neutral),
    ] {
        for (axis, value) in [("X", vector.x), ("Y", vector.y), ("Z", vector.z)] {
            let name = format!("{prefix}{axis}");
            tree.add_attribute(node, name.as_bytes(), write_float(value).as_bytes());
        }
    }
}

/// The file without the calibration of this pad, then with the new one if there is one. `None` removes it.
pub fn with_calibration(
    text: &[u8],
    guid: &[u8],
    name: &[u8],
    calibration: Option<&Calibration>,
) -> (Vec<u8>, Option<Error>) {
    if text.is_empty() {
        let mut tree = Tree::default();
        let list = tree.append(ROOT, b"motionList");
        if let Some(calibration) = calibration {
            append_calibration(&mut tree, list, guid, name, calibration);
        }
        return (tree.to_xml(b"\t"), None);
    }
    let (mut tree, error) = Tree::parse(xml::to_utf8(text).into_owned(), false);
    let list = match tree.child(ROOT, b"motionList") {
        ROOT => tree.append(ROOT, b"motionList"),
        list => list,
    };
    for node in children(&tree, Some(list), "motionConfig") {
        let matches = tree.attribute(node, b"deviceGUID") == Some(guid)
            && tree.attribute(node, b"deviceName") == Some(name);
        if matches {
            tree.remove(node);
        }
    }
    if let Some(calibration) = calibration {
        append_calibration(&mut tree, list, guid, name, calibration);
    }
    (tree.to_xml(b"\t"), error)
}

/// The calibration of a pad in the file, if it has one.
pub fn load(path: &Path, guid: &[u8], name: &[u8]) -> Option<Calibration> {
    let text = std::fs::read(path).ok()?;
    calibration_read(&text, guid, name)
}

fn damaged_file(path: &Path) -> std::path::PathBuf {
    let mut name = path.as_os_str().to_os_string();
    name.push(".damaged");
    name.into()
}

/// Saves the calibration of a pad, replacing the one it had. True if the file was damaged before.
pub fn save(path: &Path, guid: &[u8], name: &[u8], calibration: &Calibration) -> io::Result<bool> {
    let old = match std::fs::read(path) {
        Ok(old) => old,
        Err(error) if error.kind() == io::ErrorKind::NotFound => Vec::new(),
        Err(error) => return Err(error),
    };
    let (new_text, error) = with_calibration(&old, guid, name, Some(calibration));
    if error.is_some() && !old.is_empty() {
        std::fs::write(damaged_file(path), &old)?;
    }
    replace(path, &new_text, Kind::Usual)?;
    Ok(error.is_some())
}

/// Removes the calibration of a pad.
pub fn clear(path: &Path, guid: &[u8], name: &[u8]) -> io::Result<()> {
    let old = match std::fs::read(path) {
        Ok(old) => old,
        Err(error) if error.kind() == io::ErrorKind::NotFound => return Ok(()),
        Err(error) => return Err(error),
    };
    let (new_text, error) = with_calibration(&old, guid, name, None);
    if error.is_some() {
        std::fs::write(damaged_file(path), &old)?;
    }
    replace(path, &new_text, Kind::Usual)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn le16(value: i16) -> [u8; 2] {
        value.to_le_bytes()
    }

    #[test]
    fn vectors_and_tilt() {
        let close = |a: f32, b: f32| (a - b).abs() < 1e-4;
        let neutral = Calibration {
            gyro_bias: Vec3::default(),
            accel_neutral: Vec3::new(0.0, 1.0, 0.0),
        };
        let flat = Sample {
            gyro: Vec3::default(),
            accel: Vec3::new(0.0, GRAVITY, 0.0),
        };
        let tilt = super::tilt(&neutral, &flat).unwrap();
        assert!(close(tilt.right, 0.0) && close(tilt.down, 0.0));
        // Right side down: gravity goes towards -X.
        let right = Sample {
            accel: Vec3::new(-GRAVITY * 0.5, GRAVITY * 0.8660254, 0.0),
            ..flat
        };
        let tilt = super::tilt(&neutral, &right).unwrap();
        assert!(close(tilt.right, 30.0) && close(tilt.down, 0.0));
        // Top edge down: gravity goes towards +Z.
        let down = Sample {
            accel: Vec3::new(0.0, GRAVITY * 0.8660254, GRAVITY * 0.5),
            ..flat
        };
        let tilt = super::tilt(&neutral, &down).unwrap();
        assert!(close(tilt.right, 0.0) && close(tilt.down, 30.0));
        assert!(super::tilt(&Calibration::default(), &flat).is_none());
    }

    #[test]
    fn tilt_navigation() {
        let settings = tilt_settings(b"normal", b"normal");
        assert_eq!(settings.deadzone, 10.0);
        assert_eq!(tilt_settings(b"low", b"slow").deadzone, 16.0);
        assert_eq!(tilt_settings(b"high", b"fast").repeat, 90);

        let mut nav = TiltNavigator::new();
        let right = Some(Tilt {
            right: 20.0,
            down: 0.0,
        });
        let press = |nav: &mut TiltNavigator, delta, tilt, enabled| {
            nav.update(delta, tilt, settings, enabled)
        };
        assert_eq!(
            press(&mut nav, 16, right, true),
            TiltEvents {
                release: 0,
                press: TILT_RIGHT
            }
        );
        // The first repeat waits for the delay, the next ones for the interval.
        assert_eq!(press(&mut nav, 300, right, true), TiltEvents::default());
        assert_eq!(
            press(&mut nav, 50, right, true),
            TiltEvents {
                release: 0,
                press: TILT_RIGHT
            }
        );
        assert_eq!(
            press(&mut nav, 160, right, true),
            TiltEvents {
                release: 0,
                press: TILT_RIGHT
            }
        );
        // Hysteresis keeps the direction until the release threshold.
        assert_eq!(
            press(
                &mut nav,
                16,
                Some(Tilt {
                    right: 8.0,
                    down: 0.0
                }),
                true
            ),
            TiltEvents::default()
        );
        assert_eq!(
            press(
                &mut nav,
                16,
                Some(Tilt {
                    right: 5.0,
                    down: 0.0
                }),
                true
            ),
            TiltEvents {
                release: TILT_RIGHT,
                press: 0
            }
        );
        // Changing the direction releases the old one and presses the new one.
        assert_eq!(
            press(
                &mut nav,
                16,
                Some(Tilt {
                    right: 20.0,
                    down: 15.0
                }),
                true
            ),
            TiltEvents {
                release: 0,
                press: TILT_RIGHT
            }
        );
        assert_eq!(
            press(
                &mut nav,
                16,
                Some(Tilt {
                    right: 12.0,
                    down: 20.0
                }),
                true
            ),
            TiltEvents {
                release: TILT_RIGHT,
                press: TILT_DOWN
            }
        );
        // Disabling the navigation releases the held direction.
        assert_eq!(
            press(&mut nav, 16, None, false),
            TiltEvents {
                release: TILT_DOWN,
                press: 0
            }
        );
        assert_eq!(press(&mut nav, 16, None, false), TiltEvents::default());
        // A direction that is released by reset is given back once.
        assert_eq!(
            press(
                &mut nav,
                16,
                Some(Tilt {
                    right: 0.0,
                    down: -20.0
                }),
                true
            )
            .press,
            TILT_UP
        );
        let mut other = TiltNavigator::new();
        other.update(16, right, settings, true);
        assert_eq!(other.reset(), TILT_RIGHT);
        assert_eq!(other.reset(), 0);
        assert_eq!(press(&mut nav, 16, None, true).release, TILT_UP);
    }

    #[test]
    fn parse_sony() {
        let mut report = vec![0u8; 64];
        report[0] = 0x01;
        report[1 + 12..1 + 14].copy_from_slice(&le16(16));
        report[1 + 14..1 + 16].copy_from_slice(&le16(-16));
        report[1 + 16..1 + 18].copy_from_slice(&le16(0));
        report[1 + 18..1 + 20].copy_from_slice(&le16(0));
        report[1 + 20..1 + 22].copy_from_slice(&le16(8192));
        report[1 + 22..1 + 24].copy_from_slice(&le16(0));
        let sample = parse_report(SensorKind::Ds4, &report).unwrap();
        assert!((sample.gyro.x - DEG_TO_RAD).abs() < 1e-5);
        assert!((sample.gyro.y + DEG_TO_RAD).abs() < 1e-5);
        assert!((sample.accel.y - GRAVITY).abs() < 1e-4);

        let mut bt = vec![0u8; 78];
        bt[0] = 0x11;
        bt[3 + 12..3 + 14].copy_from_slice(&le16(16));
        bt[3 + 20..3 + 22].copy_from_slice(&le16(8192));
        let sample = parse_report(SensorKind::Ds4, &bt).unwrap();
        assert!((sample.gyro.x - DEG_TO_RAD).abs() < 1e-5);
        assert!((sample.accel.y - GRAVITY).abs() < 1e-4);
        assert!(parse_report(SensorKind::Ds4, &report[..20]).is_none());

        let mut ds5 = vec![0u8; 64];
        ds5[0] = 0x01;
        ds5[1 + 15..1 + 17].copy_from_slice(&le16(16));
        ds5[1 + 21..1 + 23].copy_from_slice(&le16(0));
        ds5[1 + 23..1 + 25].copy_from_slice(&le16(8192));
        let sample = parse_report(SensorKind::Ds5, &ds5).unwrap();
        assert!((sample.gyro.x - DEG_TO_RAD).abs() < 1e-5);
        assert!((sample.accel.y - GRAVITY).abs() < 1e-4);
        let mut ds5_bt = vec![0u8; 78];
        ds5_bt[0] = 0x31;
        ds5_bt[2 + 15..2 + 17].copy_from_slice(&le16(-16));
        ds5_bt[2 + 23..2 + 25].copy_from_slice(&le16(8192));
        let sample = parse_report(SensorKind::Ds5, &ds5_bt).unwrap();
        assert!((sample.gyro.x + DEG_TO_RAD).abs() < 1e-5);
        assert!(parse_report(SensorKind::Ds5, &[0x01; 10]).is_none());
        assert_eq!(sensor_kind(0x054c, 0x09cc), SensorKind::Ds4);
        assert_eq!(sensor_kind(0x054c, 0x0ce6), SensorKind::Ds5);
        assert_eq!(sensor_kind(0x1234, 0x5678), SensorKind::None);
    }

    #[test]
    fn parse_switch() {
        let mut report = vec![0u8; 1 + 12 + 36];
        report[0] = 0x30;
        let at = 1 + 12;
        report[at..at + 2].copy_from_slice(&le16(4096));
        report[at + 2..at + 4].copy_from_slice(&le16(0));
        report[at + 4..at + 6].copy_from_slice(&le16(0));
        report[at + 6..at + 8].copy_from_slice(&le16(0));
        report[at + 8..at + 10].copy_from_slice(&le16(0));
        report[at + 10..at + 12].copy_from_slice(&le16(14));
        let sample = parse_report(SensorKind::Switch, &report).unwrap();
        // X towards the triggers becomes -Z; Y up stays Y.
        assert!((sample.accel.z + GRAVITY).abs() < 1e-4);
        assert!((sample.accel.y).abs() < 1e-4);
        assert!((sample.accel.x).abs() < 1e-4);
        assert!(sample.gyro.x.abs() < 1e-4);
        assert!((sample.gyro.y - 14.0 * SWITCH_GYRO_SCALE).abs() < 1e-4);
        assert!(sample.gyro.z.abs() < 1e-4);
        assert!(parse_report(SensorKind::Switch, &report[..10]).is_none());
        assert_eq!(sensor_kind(0x057e, 0x2009), SensorKind::Switch);
        assert_eq!(sensor_kind(0x057e, 0x2007), SensorKind::SwitchRight);
        let right = parse_report(SensorKind::SwitchRight, &report).unwrap();
        assert!(right.gyro.x.abs() < 1e-4);
        assert!((right.gyro.y + 14.0 * SWITCH_GYRO_SCALE).abs() < 1e-4);
        assert!(right.gyro.z.abs() < 1e-4);
    }

    #[test]
    fn collect_calibration() {
        let sample = Sample {
            gyro: Vec3::new(0.01, -0.02, 0.03),
            accel: Vec3::new(0.0, GRAVITY, 0.0),
        };
        let mut collector = Collector::new(10);
        for _ in 0..9 {
            assert!(!collector.add(sample));
        }
        assert_eq!(collector.count(), 9);
        assert_eq!(collector.target(), 10);
        assert!(collector.add(sample));
        let calibration = collector.finish().unwrap();
        assert_eq!(calibration.gyro_bias, sample.gyro);
        let neutral = calibration.accel_neutral;
        assert!(
            (neutral.x).abs() < 1e-6 && (neutral.y - 1.0).abs() < 1e-6 && neutral.z.abs() < 1e-6
        );
        let applied = calibration.apply(&sample);
        assert_eq!(applied.gyro, Vec3::default());

        let mut empty = Collector::new(5);
        assert_eq!(empty.finish(), Err(CollectorResult::NoSamples));
        assert!(!empty.add(Sample::default()));
        let mut moving = Collector::new(2);
        moving.add(sample);
        moving.add(Sample {
            gyro: Vec3::new(1.0, 0.0, 0.0),
            ..sample
        });
        assert_eq!(moving.finish(), Err(CollectorResult::Unstable));
        let mut bad = Collector::new(1);
        assert!(!bad.add(Sample::default()));
        assert_eq!(bad.finish(), Err(CollectorResult::NoSamples));
    }

    #[test]
    fn calibration_file() {
        let calibration = Calibration {
            gyro_bias: Vec3::new(0.001, -0.002, 0.003),
            accel_neutral: Vec3::new(0.0, 1.0, 0.0),
        };
        let (text, error) = with_calibration(b"", b"guid", b"Pad", Some(&calibration));
        assert!(error.is_none());
        assert_eq!(calibration_read(&text, b"guid", b"Pad"), Some(calibration));
        assert_eq!(calibration_read(&text, b"other", b"Pad"), None);
        assert_eq!(calibration_read(&text, b"guid", b"Other"), None);
        let other = Calibration {
            gyro_bias: Vec3::new(1.0, 2.0, 3.0),
            accel_neutral: Vec3::new(0.0, 0.0, 1.0),
        };
        let (text, _) = with_calibration(&text, b"guid2", b"Two", Some(&other));
        let (text, _) = with_calibration(&text, b"guid", b"Pad", Some(&other));
        assert_eq!(calibration_read(&text, b"guid", b"Pad"), Some(other));
        assert_eq!(calibration_read(&text, b"guid2", b"Two"), Some(other));
        let (text, _) = with_calibration(&text, b"guid", b"Pad", None);
        assert_eq!(calibration_read(&text, b"guid", b"Pad"), None);
        assert_eq!(calibration_read(&text, b"guid2", b"Two"), Some(other));
        assert!(calibration_read(b"<broken", b"guid", b"Pad").is_none());

        let path = std::env::temp_dir().join(format!("es-motion-{}.cfg", std::process::id()));
        let _ = std::fs::remove_file(&path);
        assert_eq!(load(&path, b"guid", b"Pad"), None);
        assert!(!save(&path, b"guid", b"Pad", &calibration).unwrap());
        assert_eq!(load(&path, b"guid", b"Pad"), Some(calibration));
        clear(&path, b"guid", b"Pad").unwrap();
        assert_eq!(load(&path, b"guid", b"Pad"), None);
        std::fs::write(
            &path,
            "<motionList><motionConfig deviceGUID=\"guid\" deviceName=\"Pad\" gyroX=\"1\" gyroY=\"2\" gyroZ=\"3\" accelX=\"0\" accelY=\"1\" accelZ=\"0\" /></motionList>",
        )
        .unwrap();
        assert!(!save(&path, b"guid", b"Pad", &calibration).unwrap());
        std::fs::remove_file(&path).unwrap();
    }
}
