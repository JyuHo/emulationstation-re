//! The effects of the themes: the files of the shaders, the values that a theme gives them, and the part of the screen
//! that they change.

use crate::color;
use crate::numbers::{to_double, to_float, to_integer};
use crate::text::{replace, trim};
use std::collections::BTreeMap;

/// The code of a shader for the driver: which part of the file it is, after the line of its version. A file without this
/// line gets `version`.
pub fn code(file: &[u8], part: &[u8], version: &[u8]) -> Vec<u8> {
    let find = |text: &[u8], word: &[u8]| text.windows(word.len()).position(|place| place == word);
    let end = find(file, b"#version").and_then(|start| {
        let line = start + file[start..].iter().position(|byte| *byte == b'\n')? + 1;
        (line < file.len()).then_some(line)
    });
    let (first, rest) = match end {
        Some(end) => file.split_at(end),
        None => (version, file),
    };
    [first, part, b"\n", rest].concat()
}

/// A `.glslp` file: shaders that are used one after the other.
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Preset {
    /// Their paths, as they are written in the file or from its folder
    pub shaders: Vec<Vec<u8>>,
    /// The values for all of them, that a theme can change
    pub parameters: BTreeMap<Vec<u8>, Vec<u8>>,
}

pub fn preset(file: &[u8]) -> Preset {
    let mut values = BTreeMap::new();
    for line in file.split(|byte| *byte == b'\n') {
        let Some(equal) = line.iter().position(|byte| *byte == b'=') else {
            continue;
        };
        if matches!(line[0], b'#' | b';') {
            continue;
        }
        let mut value = Vec::new();
        replace(&line[equal + 1..], b"\"", b"", |piece| {
            value.extend_from_slice(piece);
        });
        let (key, value) = (trim(&line[..equal]), trim(&value));
        if !key.is_empty() && !value.is_empty() {
            values.insert(key.to_vec(), value.to_vec());
        }
    }

    let count = values
        .get(b"shaders".as_slice())
        .map_or(0, |count| to_integer(count));
    // A wrong number would be long to count
    let shaders = (0..count.min(MOST_SHADERS))
        .filter_map(|index| values.get(format!("shader{index}").as_bytes()))
        .map(|shader| {
            let is_complete = matches!(shader[0], b':' | b'/' | b'.');
            let folder: &[u8] = if is_complete { b"" } else { b"./" };
            [folder, shader].concat()
        })
        .collect();

    let names = values.get(b"parameters".as_slice());
    let parameters = names
        .into_iter()
        .flat_map(|names| names.split(|byte| *byte == b';'))
        .filter_map(|name| Some((name.to_vec(), values.get(name)?.clone())))
        .collect();
    Preset {
        shaders,
        parameters,
    }
}

const MOST_SHADERS: i32 = 1000;

/// The four numbers that a theme gives to a shader: a color, as `ff8000`, a color that was changed to a number, as
/// `4286578943.000000`, or numbers.
pub fn four_numbers(value: &[u8]) -> [f32; 4] {
    let has = |byte| value.contains(&byte);
    let color = if value != b"0" && value != b"1" && !has(b' ') && !has(b'.') {
        color::parse(value).unwrap_or(0)
    } else if value.windows(3).any(|word| word == b".00") {
        to_double(value) as u32
    } else {
        return place(value);
    };
    color.to_be_bytes().map(|part| f32::from(part) / 255.0)
}

/// Four numbers, or one or two that are used again.
fn place(text: &[u8]) -> [f32; 4] {
    let mut numbers = Vec::with_capacity(4);
    let mut rest = text;
    while numbers.len() < 4 {
        while let [b' ', after @ ..] = rest {
            rest = after;
        }
        if rest.is_empty() || rest[0] == 0 {
            break;
        }
        numbers.push(next_number(&mut rest));
    }
    match numbers[..] {
        [a, b, c, d] => [a, b, c, d],
        [a, b] => [a, b, a, b],
        [a] => [a; 4],
        _ => [0.0; 4],
    }
}

/// It is 0 when there is something else than digits, and the next number then starts there.
fn next_number(text: &mut &[u8]) -> f32 {
    let is_negative = text[0] == b'-';
    if matches!(text[0], b'-' | b'+') {
        *text = &text[1..];
    }
    let Some((value, _)) = digits(text, true) else {
        return 0.0;
    };
    let mut number = if is_negative { -value } else { value } as f32;
    if let [b'.', after @ ..] = *text {
        *text = after;
        let Some((decimals, weight)) = digits(text, false) else {
            return 0.0;
        };
        number = value as f32 + decimals as f32 / weight as f32;
        if is_negative {
            number = -number;
        }
    }
    number
}

/// The digits until a blank, or until a point, and 10 for each one.
fn digits(text: &mut &[u8], until_point: bool) -> Option<(i64, i64)> {
    let (mut value, mut weight) = (0i64, 1i64);
    while let [byte, after @ ..] = *text {
        match byte {
            b' ' | 0 => break,
            b'.' if until_point => break,
            b'0'..=b'9' => {
                value = value.wrapping_mul(10).wrapping_add(i64::from(byte - b'0'));
                weight = weight.wrapping_mul(10);
            }
            _ => return None,
        }
        *text = after;
    }
    Some((value, weight))
}

/// The part of the screen that an effect changes, and the size of the picture it works on.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Area {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
    pub picture_width: i32,
    pub picture_height: i32,
}

/// Nothing when it is out of the screen, at the left or at the top. `smaller`: how many times the picture is smaller than
/// what it shows.
pub fn area(place: [f32; 4], smaller: f32) -> Option<Area> {
    let [mut x, mut y, mut width, mut height] = place.map(|value| value as i32);
    for (start, size) in [(&mut x, &mut width), (&mut y, &mut height)] {
        if *start < 0 {
            *size = size.wrapping_add(*start);
            *start = 0;
            if *size <= 0 {
                return None;
            }
        }
    }
    Some(Area {
        x,
        y,
        width,
        height,
        picture_width: (width as f32 / smaller) as i32,
        picture_height: (height as f32 / smaller) as i32,
    })
}

/// A blur does not need all the pixels: how many times its picture can be smaller.
pub fn smaller_for_blur(blur: &[u8]) -> f32 {
    // As in C++, for what is not a number
    let smaller = to_float(blur) / 5.0;
    if smaller < 1.0 {
        1.0
    } else {
        smaller
    }
}

/// The corners of the picture of an effect, on the screen then in the picture.
pub fn corners(area: &Area, is_turned: bool) -> [[f32; 4]; 4] {
    let (x, y) = (area.x as f32, area.y as f32);
    let (right, bottom) = (x + area.width as f32, y + area.height as f32);
    // The pictures of OpenGL start from the bottom
    let (first, last) = if is_turned { (1.0, 0.0) } else { (0.0, 1.0) };
    [
        [x, y, first, last],
        [x, bottom, first, first],
        [right, y, last, last],
        [right, bottom, last, first],
    ]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn codes() {
        let code =
            |file: &str| String::from_utf8(code(file.as_bytes(), b"#define A", b"#version 1\n"));
        assert_eq!(code("x").as_deref(), Ok("#version 1\n#define A\nx"));
        assert_eq!(
            code("//\n#version 3\nx").as_deref(),
            Ok("//\n#version 3\n#define A\nx")
        );
        assert_eq!(
            code("#version 3\n").as_deref(),
            Ok("#version 1\n#define A\n#version 3\n")
        );
    }

    #[test]
    fn presets() {
        let preset = preset(
            b"shaders = \"3\"\r\nshader0 = a/b.glsl\nshader2=:/c.glsl\n#shader1 = d\n;x = 1\nparameters = \"p;q;r\"\np = 0.5\nr=\n",
        );
        assert_eq!(
            preset.shaders,
            [b"./a/b.glsl".to_vec(), b":/c.glsl".to_vec()]
        );
        assert_eq!(preset.parameters.len(), 1);
        assert_eq!(preset.parameters[b"p".as_slice()], b"0.5");
    }

    #[test]
    fn numbers() {
        assert_eq!(four_numbers(b"ff0000"), [1.0, 0.0, 0.0, 1.0]);
        assert_eq!(four_numbers(b"4278190335.000000"), [1.0, 0.0, 0.0, 1.0]);
        assert_eq!(four_numbers(b"1"), [1.0; 4]);
        assert_eq!(four_numbers(b"0.5 -2"), [0.5, -2.0, 0.5, -2.0]);
        assert_eq!(four_numbers(b"1 2 3 4"), [1.0, 2.0, 3.0, 4.0]);
        assert_eq!(four_numbers(b"1 2 3"), [0.0; 4]);
        assert_eq!(four_numbers(b"1 2x 3"), [1.0, 0.0, 0.0, 0.0]);
    }

    #[test]
    fn areas() {
        let area = area([-10.0, 5.9, 30.0, 40.0], 2.0).expect("on the screen");
        assert_eq!((area.x, area.y, area.width, area.height), (0, 5, 20, 40));
        assert_eq!((area.picture_width, area.picture_height), (10, 20));
        assert_eq!(super::area([0.0, -10.0, 5.0, 10.0], 1.0), None);
        assert_eq!(corners(&area, false)[3], [20.0, 45.0, 1.0, 0.0]);
        assert_eq!(corners(&area, true)[0], [0.0, 5.0, 1.0, 0.0]);
        assert_eq!(smaller_for_blur(b"2"), 1.0);
        assert_eq!(smaller_for_blur(b"20"), 4.0);
    }
}
