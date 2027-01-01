//! The colored lights of the handheld consoles.

use crate::text::trim;

/// Red, green and blue, from 0 to 255
pub type Color = [i32; 3];

/// What a light of `/sys/class/leds` is, from its path
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Light {
    Other,
    RgVitaPro,
    CubeXx,
    LegionGoS,
    LegionGo,
    /// It has a file with its three colors.
    Color,
    /// It is only on or off.
    Monochrome,
    /// Each color of each light has its own file.
    Addressable,
}

impl Light {
    /// The value of `EsLight` of C++.
    pub fn from_number(number: u8) -> Self {
        match number {
            1 => Light::RgVitaPro,
            2 => Light::CubeXx,
            3 => Light::LegionGoS,
            4 => Light::LegionGo,
            5 => Light::Color,
            6 => Light::Monochrome,
            7 => Light::Addressable,
            _ => Light::Other,
        }
    }
}

/// The kind of driver of the lights (`ApiSystem::LED_TYPE`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Driver {
    None = 0,
    Unified = 1,
    Addressable = 2,
}

impl Driver {
    pub fn from_number(number: u8) -> Self {
        match number {
            1 => Driver::Unified,
            2 => Driver::Addressable,
            _ => Driver::None,
        }
    }
}

/// The models of handheld that ES knows by the name kept for their light.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Model {
    Other = 0,
    Rg55G1,
    RgVitaPro,
    CubeXx,
    LegionGoS,
    LegionGo,
    Monochrome,
    NotFound,
}

/// The model of a light, from the name kept in `LED_COLOUR_NAME`.
pub fn model(name: &[u8]) -> Model {
    match name {
        b"rg55g1" => Model::Rg55G1,
        b"rg_vita_pro" => Model::RgVitaPro,
        b"cubexx" => Model::CubeXx,
        b"legiongos" => Model::LegionGoS,
        b"legiongo" => Model::LegionGo,
        b"monochrome" => Model::Monochrome,
        b"notfound" => Model::NotFound,
        _ => Model::Other,
    }
}

/// Whether the script of the handheld sets the colours of this model.
pub fn script_colours(model: Model) -> bool {
    matches!(
        model,
        Model::Rg55G1 | Model::RgVitaPro | Model::CubeXx | Model::LegionGoS | Model::LegionGo
    )
}

/// Whether the settings hold the brightness of this model (the script colour models).
pub fn config_brightness(model: Model) -> bool {
    script_colours(model)
}

/// Whether the script sets the brightness of this model (only the RG 55G1).
pub fn script_brightness(model: Model) -> bool {
    model == Model::Rg55G1
}

/// Whether setting the brightness writes the settings and then the colours (CubeXX, RG Vita Pro, Legion Go S and
/// Legion Go).
pub fn config_colours_brightness(model: Model) -> bool {
    matches!(
        model,
        Model::RgVitaPro | Model::CubeXx | Model::LegionGoS | Model::LegionGo
    )
}

/// Whether the light is a monochrome one.
pub fn is_monochrome(name: &[u8]) -> bool {
    model(name) == Model::Monochrome
}

/// Whether the light of this name is one of the script colour models.
pub fn uses_script_colours(name: &[u8]) -> bool {
    script_colours(model(name))
}

/// What a `/sys/class/leds` entry gives during the search of the unified light.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Scan {
    Other = 0,
    Addressable = 1,
    RgVitaPro = 2,
    CubeXx = 3,
    LegionGoS = 4,
    LegionGo = 5,
    Unified = 6,
    Monochrome = 7,
}

/// What the search does with one entry.
pub enum EntryScan {
    Other,
    Addressable,
    Found(Scan, Vec<u8>),
}

/// Classifies one entry. `exists` is only called for a light that has a color file, with `entry/multi_intensity`.
pub fn scan_entry(light: Light, entry: &[u8], exists: impl Fn(&[u8]) -> bool) -> EntryScan {
    let found = |scan, name: &[u8]| EntryScan::Found(scan, name.to_vec());
    match light {
        Light::RgVitaPro => found(Scan::RgVitaPro, b"rg_vita_pro"),
        Light::CubeXx => found(Scan::CubeXx, b"cubexx"),
        Light::LegionGoS => found(Scan::LegionGoS, b"legiongos"),
        Light::LegionGo => found(Scan::LegionGo, b"legiongo"),
        Light::Color => {
            let path = [entry, &b"/multi_intensity"[..]].concat();
            if exists(&path) {
                EntryScan::Found(Scan::Unified, path)
            } else {
                EntryScan::Other
            }
        }
        Light::Monochrome => found(Scan::Monochrome, b"monochrome"),
        Light::Addressable => EntryScan::Addressable,
        Light::Other => EntryScan::Other,
    }
}

/// The name of the RG 55 G1 light when its joypad file exists.
pub fn special(led_set_exists: bool) -> Option<&'static [u8]> {
    led_set_exists.then_some(b"rg55g1")
}

/// What the search gives when no unified light was found: the addressable driver, or the not found name.
pub fn fallback(found_addressable: bool) -> (Driver, &'static [u8]) {
    if found_addressable {
        (Driver::Addressable, b"")
    } else {
        (Driver::None, b"notfound")
    }
}

/// The nodes of the Ayn Odin monochrome LEDs.
const MONO_NODES: [&str; 4] = ["left_joystick", "right_joystick", "left_side", "right_side"];

/// The paths of the monochrome LEDs for `suffix` (`trigger`, `brightness`), in the order of the nodes.
pub fn mono_node_paths(suffix: &[u8]) -> Vec<Vec<u8>> {
    MONO_NODES
        .iter()
        .map(|node| [&b"/sys/class/leds/"[..], node.as_bytes(), &b"/"[..], suffix].concat())
        .collect()
}

/// Keeps a colour between 0 and 255.
pub fn clamp_color(color: Color) -> Color {
    color.map(|value| value.clamp(0, 255))
}

/// The power state of the monochrome LEDs: 1 when a component is on, else 0.
pub fn monochrome_power(color: Color) -> i32 {
    if color.iter().any(|value| *value > 0) {
        1
    } else {
        0
    }
}

fn contains(text: &[u8], part: &[u8]) -> bool {
    text.windows(part.len()).any(|at| at == part)
}

/// Whether a light is one of the `rgb:l`/`rgb:r` pair.
pub fn is_rgb_pair(light: &[u8]) -> bool {
    contains(light, b"/rgb:l") || contains(light, b"/rgb:r")
}

/// Where the colours of a light are written (`ApiSystem::setLEDColours`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ColourTarget {
    None = 0,
    Script = 1,
    Monochrome = 2,
    RgbPairs = 3,
    File = 4,
    Addressable = 5,
}

/// The branch that writes the colours of a light.
pub fn colour_target(driver: Driver, name: &[u8]) -> ColourTarget {
    match driver {
        Driver::None => ColourTarget::None,
        Driver::Addressable => ColourTarget::Addressable,
        Driver::Unified => {
            let model = model(name);
            if name.is_empty() || model == Model::NotFound {
                ColourTarget::None
            } else if script_colours(model) {
                ColourTarget::Script
            } else if model == Model::Monochrome {
                ColourTarget::Monochrome
            } else if contains(name, b"rgb:l") {
                ColourTarget::RgbPairs
            } else {
                ColourTarget::File
            }
        }
    }
}

/// Where the colours of the unified light are read (`ApiSystem::getLED`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ReadPlan {
    None = 0,
    White = 1,
    Settings = 2,
    File = 3,
}

/// The branch that reads the colours of the light.
pub fn read_plan(driver: Driver, name: &[u8]) -> ReadPlan {
    match driver {
        Driver::None => ReadPlan::None,
        Driver::Addressable => ReadPlan::Settings,
        Driver::Unified => {
            let model = model(name);
            if model == Model::Monochrome {
                ReadPlan::White
            } else if script_colours(model) {
                ReadPlan::Settings
            } else {
                ReadPlan::File
            }
        }
    }
}

pub fn light(path: &[u8]) -> Light {
    let has = |part: &str| path.windows(part.len()).any(|at| at == part.as_bytes());
    // The first that is right: the last ones are more general
    let known = [
        ("joystick-left", Light::RgVitaPro),
        ("rgb:kbd_backlight", Light::CubeXx),
        ("go_s:rgb:joystick_rings", Light::LegionGoS),
        ("go:rgb:joystick_rings", Light::LegionGo),
        ("multicolor", Light::Color),
        (":rgb:joystick_rings", Light::Color),
        ("rgb:l1", Light::Color),
        ("left_joystick", Light::Monochrome),
        ("l:b1", Light::Addressable),
    ];
    let found = known.iter().find(|(part, _)| has(part));
    found.map_or(Light::Other, |(_, light)| *light)
}

fn number(word: &[u8]) -> Option<i32> {
    std::str::from_utf8(word).ok()?.parse().ok()
}

/// The color of a text like `255 0 165`. Nothing if it is not one.
pub fn read(text: &[u8]) -> Option<Color> {
    let mut words = trim(text)
        .split(u8::is_ascii_whitespace)
        .filter(|word| !word.is_empty());
    let mut next = || number(words.next()?);
    Some([next()?, next()?, next()?])
}

/// The text for a light, that has its colors in the order of `channels`: `blue green red` on the Retroid Pocket 5
pub fn write(color: Color, channels: &[u8]) -> String {
    let [red, green, blue] = color.map(|value| value.clamp(0, 255));
    let value = |channel: &[u8]| match channel {
        b"red" => red,
        b"green" => green,
        b"blue" => blue,
        _ => 0,
    };
    let channels = trim(channels).split(|byte| *byte == b' ');
    let values: Vec<_> = channels
        .filter(|channel| !channel.is_empty())
        .map(|channel| value(channel).to_string())
        .collect();
    if values.is_empty() {
        return format!("{red} {green} {blue}");
    }
    values.join(" ")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn known_lights() {
        let light = |name: &str| super::light(format!("/sys/class/leds/{name}").as_bytes());
        assert_eq!(light("joystick-left"), Light::RgVitaPro);
        assert_eq!(light("rgb:kbd_backlight"), Light::CubeXx);
        assert_eq!(light("go_s:rgb:joystick_rings"), Light::LegionGoS);
        assert_eq!(light("go:rgb:joystick_rings"), Light::LegionGo);
        assert_eq!(light("ayaneo:rgb:joystick_rings"), Light::Color);
        assert_eq!(light("rgb:l1"), Light::Color);
        assert_eq!(light("left_joystick"), Light::Monochrome);
        assert_eq!(light("l:b1"), Light::Addressable);
        assert_eq!(light("input3::capslock"), Light::Other);
    }

    #[test]
    fn colors() {
        assert_eq!(read(b"255 0 165\n"), Some([255, 0, 165]));
        assert_eq!(read(b" 1  2 3 4"), Some([1, 2, 3]));
        for wrong in ["", "255 0", "red", "255,0,165", "1 2 99999999999"] {
            assert_eq!(read(wrong.as_bytes()), None, "{wrong}");
        }
    }

    #[test]
    fn order_of_the_colors() {
        assert_eq!(write([1, 2, 3], b""), "1 2 3");
        assert_eq!(write([1, 2, 300], b"blue green red\n"), "255 2 1");
        assert_eq!(write([-1, 2, 3], b"white  red green"), "0 0 2");
    }

    #[test]
    fn models_and_targets() {
        for (name, wanted) in [
            ("rg55g1", Model::Rg55G1),
            ("rg_vita_pro", Model::RgVitaPro),
            ("cubexx", Model::CubeXx),
            ("legiongos", Model::LegionGoS),
            ("legiongo", Model::LegionGo),
            ("monochrome", Model::Monochrome),
            ("notfound", Model::NotFound),
            ("/sys/leds/rgb:l1/multi_intensity", Model::Other),
            ("", Model::Other),
        ] {
            assert_eq!(model(name.as_bytes()), wanted, "{name}");
        }
        assert!(uses_script_colours(b"rg55g1"));
        assert!(uses_script_colours(b"cubexx"));
        assert!(!uses_script_colours(b"monochrome"));
        assert!(!uses_script_colours(b"notfound"));
        assert!(script_brightness(Model::Rg55G1));
        assert!(!script_brightness(Model::CubeXx));
        assert!(config_colours_brightness(Model::LegionGo));
        assert!(!config_colours_brightness(Model::Rg55G1));
        assert!(is_monochrome(b"monochrome"));
        assert!(!is_monochrome(b"cubexx"));

        assert_eq!(clamp_color([-1, 128, 300]), [0, 128, 255]);
        assert_eq!(monochrome_power([0, 0, 1]), 1);
        assert_eq!(monochrome_power([0, 0, 0]), 0);
        assert_eq!(
            mono_node_paths(b"trigger"),
            [
                b"/sys/class/leds/left_joystick/trigger".to_vec(),
                b"/sys/class/leds/right_joystick/trigger".to_vec(),
                b"/sys/class/leds/left_side/trigger".to_vec(),
                b"/sys/class/leds/right_side/trigger".to_vec(),
            ]
        );

        assert_eq!(colour_target(Driver::None, b"x"), ColourTarget::None);
        assert_eq!(
            colour_target(Driver::Addressable, b"x"),
            ColourTarget::Addressable
        );
        assert_eq!(colour_target(Driver::Unified, b""), ColourTarget::None);
        assert_eq!(
            colour_target(Driver::Unified, b"notfound"),
            ColourTarget::None
        );
        assert_eq!(
            colour_target(Driver::Unified, b"rg55g1"),
            ColourTarget::Script
        );
        assert_eq!(
            colour_target(Driver::Unified, b"monochrome"),
            ColourTarget::Monochrome
        );
        assert_eq!(
            colour_target(Driver::Unified, b"/x/rgb:l1/multi_intensity"),
            ColourTarget::RgbPairs
        );
        assert_eq!(
            colour_target(Driver::Unified, b"/x/led"),
            ColourTarget::File
        );

        assert_eq!(read_plan(Driver::None, b""), ReadPlan::None);
        assert_eq!(read_plan(Driver::Addressable, b""), ReadPlan::Settings);
        assert_eq!(read_plan(Driver::Unified, b"monochrome"), ReadPlan::White);
        assert_eq!(read_plan(Driver::Unified, b"cubexx"), ReadPlan::Settings);
        assert_eq!(
            read_plan(Driver::Unified, b"/x/multi_intensity"),
            ReadPlan::File
        );
        assert!(is_rgb_pair(b"/sys/class/leds/rgb:l1"));
        assert!(is_rgb_pair(b"/sys/class/leds/x/rgb:r2"));
        assert!(!is_rgb_pair(b"/sys/class/leds/l:r1"));
    }

    #[test]
    fn scanning_the_lights() {
        let exists = |path: &[u8]| path == b"/sys/class/leds/x/multi_intensity";
        assert!(matches!(
            scan_entry(Light::RgVitaPro, b"/sys/x", |_| false),
            EntryScan::Found(Scan::RgVitaPro, name) if name == b"rg_vita_pro"
        ));
        assert!(matches!(
            scan_entry(Light::Color, b"/sys/class/leds/x", exists),
            EntryScan::Found(Scan::Unified, name) if name == b"/sys/class/leds/x/multi_intensity"
        ));
        assert!(matches!(
            scan_entry(Light::Color, b"/sys/class/leds/y", exists),
            EntryScan::Other
        ));
        assert!(matches!(
            scan_entry(Light::Monochrome, b"x", |_| false),
            EntryScan::Found(Scan::Monochrome, name) if name == b"monochrome"
        ));
        assert!(matches!(
            scan_entry(Light::Addressable, b"x", |_| false),
            EntryScan::Addressable
        ));
        assert!(matches!(
            scan_entry(Light::Other, b"x", |_| false),
            EntryScan::Other
        ));
        assert_eq!(special(true), Some(&b"rg55g1"[..]));
        assert_eq!(special(false), None);
        assert_eq!(fallback(false), (Driver::None, &b"notfound"[..]));
        assert_eq!(fallback(true), (Driver::Addressable, &b""[..]));
    }
}
