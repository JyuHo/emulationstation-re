//! The pads while a game runs: the emulator has the focus, and ES reads them again with the buttons the player chose.

/// What a control of the pad is, in the order of `InputBinding::Type` in the launcher.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Button,
    Axis,
    Hat,
    Key,
}

impl Kind {
    pub fn from_number(kind: i32) -> Self {
        match kind {
            0 => Kind::Button,
            1 => Kind::Axis,
            2 => Kind::Hat,
            _ => Kind::Key,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Binding {
    pub kind: Kind,
    pub id: i32,
    /// The direction of an axis, or the one of a hat
    pub value: i32,
}

/// How far an axis goes before it counts, out of 32767.
const PRESSED_AXIS: i32 = 16000;

impl Binding {
    /// `state` is what the pad gives for this control: 1 for a button, the directions of a hat, the place of an axis.
    pub fn is_pressed(&self, state: i32) -> bool {
        match self.kind {
            Kind::Button => state != 0,
            Kind::Hat => state & self.value != 0,
            Kind::Axis if self.value < 0 => state < -PRESSED_AXIS,
            Kind::Axis => state > PRESSED_AXIS,
            Kind::Key => false,
        }
    }
}

/// A pad of ES, or one that is connected.
#[derive(Clone, Copy, Debug)]
pub struct Pad<'a> {
    /// `/dev/input/event5`, if it is known
    pub path: &'a [u8],
    pub guid: &'a [u8],
}

/// Finds a pad of ES among those that are connected: by its path, else by its kind and its place. Two pads of the same
/// kind can change places: with `in_any_place`, the first one is better than none.
pub fn find(pad: Pad, place: i32, connected: &[Pad], in_any_place: bool) -> Option<usize> {
    let by_path = connected
        .iter()
        .position(|other| !pad.path.is_empty() && other.path == pad.path);
    let same = |(at, other): (usize, &Pad)| {
        let is_there = place < 0 || usize::try_from(place) == Ok(at);
        (other.guid == pad.guid).then_some((at, is_there))
    };
    let mut by_kind = connected.iter().enumerate().filter_map(same);
    by_path.or_else(|| {
        let first = by_kind.next()?;
        let there = std::iter::once(first)
            .chain(by_kind)
            .find(|(_, is_there)| *is_there);
        there.or(in_any_place.then_some(first)).map(|(at, _)| at)
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pressed() {
        let binding = |kind, value| Binding { kind, id: 0, value };
        assert!(binding(Kind::Button, 1).is_pressed(1) && !binding(Kind::Button, 1).is_pressed(0));
        assert!(binding(Kind::Hat, 4).is_pressed(5) && !binding(Kind::Hat, 4).is_pressed(1));
        assert!(
            binding(Kind::Axis, 1).is_pressed(16001) && !binding(Kind::Axis, 1).is_pressed(16000)
        );
        assert!(
            binding(Kind::Axis, -1).is_pressed(-16001)
                && !binding(Kind::Axis, -1).is_pressed(20000)
        );
        assert!(!binding(Kind::Key, 1).is_pressed(1));
    }

    #[test]
    fn finds_the_pads() {
        let pad = |path: &'static str, guid: &'static str| Pad {
            path: path.as_bytes(),
            guid: guid.as_bytes(),
        };
        let connected = [pad("/1", "x"), pad("/2", "y"), pad("", "x")];
        assert_eq!(find(pad("/2", "x"), 0, &connected, false), Some(1));
        assert_eq!(find(pad("", "x"), 2, &connected, false), Some(2));
        assert_eq!(find(pad("/9", "x"), -1, &connected, false), Some(0));
        assert_eq!(find(pad("", "x"), 1, &connected, false), None);
        assert_eq!(find(pad("", "x"), 1, &connected, true), Some(0));
        assert_eq!(find(pad("", "z"), -1, &connected, true), None);
    }
}
