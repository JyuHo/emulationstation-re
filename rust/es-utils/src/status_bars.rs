//! The two bars at the bottom of the screen: the help, then the pads, the network and the battery.

/// The widths of a prompt of the help.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Prompt {
    pub icon: f32,
    pub text: f32,
}

/// One prompt takes four columns of the grid: its icon, a space, its text, a larger space. In the languages read from
/// right to left the text comes first.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct PromptColumns {
    /// Its place in the list
    pub prompt: usize,
    pub icon: usize,
    pub text: usize,
    /// As parts of the width of the bar
    pub widths: [f32; 4],
}

/// The prompts that have room, in the order of the screen, and the width of the bar. `clock` is the width that the
/// clock takes, 0 without one.
pub fn help(
    prompts: &[Prompt],
    screen: f32,
    clock: f32,
    is_rtl: bool,
) -> (f32, Vec<PromptColumns>) {
    let space = screen * 0.0042;
    let large_space = space * 2.0;
    let room = (screen - if clock > 0.0 { clock } else { large_space }).trunc();

    let mut width = 0.0;
    let mut shown = 0;
    for prompt in prompts {
        // The prompt that has no room is counted too
        width += prompt.icon + prompt.text + space + large_space;
        if width >= room {
            break;
        }
        shown += 1;
    }

    let columns = |place: usize| {
        let prompt = prompt_at(place, shown, is_rtl)?;
        let Prompt { icon, text } = prompts[prompt];
        let (icon_column, text_column, widths) = if is_rtl {
            (2, 0, [text, large_space, icon, space])
        } else {
            (0, 2, [icon, space, text, large_space])
        };
        Some(PromptColumns {
            prompt,
            icon: place * 4 + icon_column,
            text: place * 4 + text_column,
            widths: widths.map(|part| part / width),
        })
    };
    (width, (0..shown).filter_map(columns).collect())
}

/// The prompt that is at a place of the screen, from the left.
pub fn prompt_at(place: usize, shown: usize, is_rtl: bool) -> Option<usize> {
    let last = shown.checked_sub(1)?;
    if is_rtl {
        last.checked_sub(place)
    } else {
        Some(place).filter(|place| *place <= last)
    }
}

/// Where the content of the second bar is: `Alignment` of `Font.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Side {
    Left,
    Center,
    Right,
}

/// A pad, a gun, the network or the battery.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Item {
    /// Of the text after the picture. Less than 0 without one
    pub text: f32,
    /// A picture takes a whole number of pixels, a shape does not
    pub has_picture: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct ItemPlace {
    pub picture: f32,
    pub text: f32,
}

/// The items are squares of the height of the bar.
pub fn place(items: &[Item], size: [f32; 2], spacing: f32, side: Side) -> Vec<ItemPlace> {
    let step = size[1] + spacing;
    let mut width = 0.0_f32;
    for item in items {
        width = (width + step).trunc();
        if item.text >= 0.0 {
            width = (width + (item.text + spacing)).trunc();
        }
    }

    let mut x = match side {
        Side::Left => 0.0,
        Side::Center => size[0] / 2.0 - width / 2.0,
        Side::Right => size[0] - width,
    };
    let place = |item: &Item| {
        let picture = x;
        x += if item.has_picture { step.trunc() } else { step };
        let text = x;
        if item.text >= 0.0 {
            x += item.text.trunc() + spacing;
        }
        ItemPlace { picture, text }
    };
    items.iter().map(place).collect()
}

/// The place of a picture in its square: left, top, right, bottom. None if it is empty.
pub fn picture(x: f32, size: [f32; 2], pixels: [f32; 2]) -> Option<[f32; 4]> {
    if pixels.contains(&0.0) {
        return None;
    }
    let round = |value: f32| (f64::from(value) + 0.5).trunc() as f32;
    let scale = [size[0] / pixels[0], size[1] / pixels[1]];
    let [width, height] = if scale[0] < scale[1] {
        [
            pixels[0] * scale[0],
            round(pixels[1] * scale[0]).min(size[1]),
        ]
    } else {
        let height = round(pixels[1] * scale[1]);
        [((height / pixels[1]) * pixels[0]).min(size[0]), height]
    };
    if width == 0.0 || height == 0.0 {
        return None;
    }
    let left = x + size[1] / 2.0 - width / 2.0;
    Some([left, size[1] / 2.0 - height / 2.0, left + width, height])
}

#[cfg(test)]
mod tests {
    use super::*;

    const PROMPTS: [Prompt; 3] = [
        Prompt {
            icon: 20.0,
            text: 100.0,
        },
        Prompt {
            icon: 30.0,
            text: 50.0,
        },
        Prompt {
            icon: 20.0,
            text: 70.0,
        },
    ];

    #[test]
    fn help_bar() {
        let (width, columns) = help(&PROMPTS, 1000.0, 0.0, false);
        assert!((width - 327.8).abs() < 0.01);
        assert_eq!(columns.len(), 3);
        assert_eq!(
            (columns[1].prompt, columns[1].icon, columns[1].text),
            (1, 4, 6)
        );
        let total: f32 = columns.iter().flat_map(|prompt| prompt.widths).sum();
        assert!((total - 1.0).abs() < 0.001);

        // The clock takes the room of the last one
        assert_eq!(help(&PROMPTS, 1000.0, 700.0, false).1.len(), 2);
        assert_eq!(help(&[], 1000.0, 0.0, false), (0.0, vec![]));
    }

    #[test]
    fn right_to_left() {
        let (_, columns) = help(&PROMPTS, 1000.0, 700.0, true);
        let order: Vec<_> = columns.iter().map(|prompt| prompt.prompt).collect();
        assert_eq!(order, [1, 0]);
        assert_eq!((columns[1].icon, columns[1].text), (6, 4));
        // A click does what is written under the mouse
        for (place, prompt) in columns.iter().enumerate() {
            assert_eq!(prompt_at(place, 2, true), Some(prompt.prompt));
        }
        assert_eq!(prompt_at(2, 2, true), None);
        assert_eq!(prompt_at(2, 2, false), None);
        assert_eq!(prompt_at(1, 2, false), Some(1));
        assert_eq!(prompt_at(0, 0, false), None);
    }

    #[test]
    fn items() {
        let pad = Item {
            text: -1.0,
            has_picture: true,
        };
        let battery = Item {
            text: 30.5,
            has_picture: true,
        };
        let places = |items: &[Item], side| {
            let places = place(items, [200.0, 10.5], 2.0, side);
            places
                .iter()
                .map(|item| (item.picture, item.text))
                .collect::<Vec<_>>()
        };
        assert_eq!(
            places(&[pad, battery], Side::Left),
            [(0.0, 12.0), (12.0, 24.0)]
        );
        // The texts go with the pads when another one comes
        assert_eq!(places(&[battery], Side::Right), [(156.0, 168.0)]);
        assert_eq!(
            places(&[battery, pad], Side::Right),
            [(144.0, 156.0), (188.0, 200.0)]
        );
        assert_eq!(places(&[pad], Side::Center), [(94.0, 106.0)]);
        let shape = Item {
            has_picture: false,
            ..pad
        };
        assert_eq!(places(&[shape, shape], Side::Left)[1].0, 12.5);
    }

    #[test]
    fn pictures() {
        assert_eq!(
            picture(5.0, [100.0, 10.0], [64.0, 64.0]),
            Some([5.0, 0.0, 15.0, 10.0])
        );
        assert_eq!(
            picture(0.0, [100.0, 10.0], [32.0, 64.0]),
            Some([2.5, 0.0, 7.5, 10.0])
        );
        assert_eq!(
            picture(0.0, [20.0, 10.0], [64.0, 16.0]),
            Some([-5.0, 2.5, 15.0, 5.0])
        );
        assert_eq!(picture(0.0, [20.0, 10.0], [0.0, 16.0]), None);
    }
}
