//! The keys and the mouse that a pad gives to an emulator, as the `.keys` file of the game says. The pad is only read:
//! the emulator still sees its buttons.

use crate::game_pads::{Binding, Kind};
use crate::key_codes::{find, is_modifier};
use crate::keyboard::Mapping;
use std::collections::{BTreeMap, BTreeSet};

/// A control of a pad, by its name in ES.
pub struct Input<'a> {
    pub name: &'a [u8],
    pub binding: Binding,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Event {
    Key { code: u16, is_pressed: bool },
    Button { code: u16, is_pressed: bool },
    Move { x: i32, y: i32 },
}

/// The buttons of the pad that press these keys.
struct Action {
    triggers: Vec<Binding>,
    /// One of the buttons is enough
    any: bool,
    keys: Vec<u16>,
    mouse: Vec<u16>,
    is_active: bool,
}

/// An axis that moves the mouse.
#[derive(Clone, Copy)]
struct Axis {
    id: i32,
    is_reversed: bool,
    /// What is less than a pixel waits for the next time
    rest: f64,
}

#[derive(Default)]
struct Pad {
    actions: Vec<Action>,
    /// The two axes
    mouse: Option<[Axis; 2]>,
}

/// How many actions hold each key: the last one releases it.
#[derive(Default)]
struct Held(BTreeMap<u16, usize>);

impl Held {
    /// Whether the key has just been pressed.
    fn press(&mut self, code: u16) -> bool {
        let count = self.0.entry(code).or_default();
        *count += 1;
        *count == 1
    }

    /// Whether nothing holds the key any more.
    fn release(&mut self, code: u16) -> bool {
        let Some(count) = self.0.get_mut(&code) else {
            return false;
        };
        *count -= 1;
        *count == 0 && self.0.remove(&code).is_some()
    }
}

#[derive(Default)]
pub struct PadToKey {
    pads: Vec<Pad>,
    keys: Held,
    buttons: Held,
}

/// ES only knows the left and the top of a stick: the other sides are the same axes.
const OTHER_SIDES: [(&[u8], &[u8]); 4] = [
    (b"joystick1down", b"joystick1up"),
    (b"joystick1right", b"joystick1left"),
    (b"joystick2down", b"joystick2up"),
    (b"joystick2right", b"joystick2left"),
];

fn binding(inputs: &[Input], name: &[u8]) -> Option<Binding> {
    let input = inputs.iter().find(|input| input.name == name)?;
    Some(input.binding)
}

fn trigger(inputs: &[Input], name: &[u8]) -> Option<Binding> {
    if let Some(binding) = binding(inputs, name) {
        return (binding.kind != Kind::Key).then_some(binding);
    }
    let (_, other) = OTHER_SIDES.iter().find(|(side, _)| *side == name)?;
    let binding = binding(inputs, other).filter(|binding| binding.kind == Kind::Axis)?;
    Some(Binding {
        value: binding.value.wrapping_neg(),
        ..binding
    })
}

/// The axes of `joystick1` or `joystick2`.
fn stick(inputs: &[Input], name: &[u8]) -> Option<[Axis; 2]> {
    let axis = |side: &[u8]| {
        let binding = binding(inputs, &[name, side].concat())?;
        (binding.kind == Kind::Axis).then_some(Axis {
            id: binding.id,
            is_reversed: binding.value >= 0,
            rest: 0.0,
        })
    };
    Some([axis(b"left")?, axis(b"up")?])
}

/// Nothing if the pad does not have all the buttons, or if there is no key to press.
fn action(mapping: &Mapping, inputs: &[Input]) -> Option<Action> {
    let triggers = mapping.triggers.iter().map(|name| trigger(inputs, name));
    let triggers = triggers.collect::<Option<Vec<_>>>()?;
    let mut action = Action {
        triggers,
        any: mapping.mode == b"any",
        keys: Vec::new(),
        mouse: Vec::new(),
        is_active: false,
    };
    for name in &mapping.targets {
        let Some(code) = find(name) else {
            continue;
        };
        if name.starts_with(b"BTN_") {
            action.mouse.push(code);
        } else {
            action.keys.push(code);
        }
    }
    // Ctrl + Q is not Q, then Ctrl
    action.keys.sort_by_key(|&code| !is_modifier(code));
    let is_useful =
        !(action.triggers.is_empty() || action.keys.is_empty() && action.mouse.is_empty());
    is_useful.then_some(action)
}

impl Axis {
    /// How many pixels the mouse moves: faster and faster out of the middle of the stick.
    fn pixels(&mut self, place: i32) -> i32 {
        const DEAD_ZONE: i32 = 6000;
        const MAX_SPEED: f64 = 48.0; // each time the pads are read

        let far = f64::from(place.saturating_abs() - DEAD_ZONE).max(0.0);
        let far = (far / f64::from(32767 - DEAD_ZONE)).min(1.0);
        let speed = far * far * MAX_SPEED;
        let is_back = (place < 0) != self.is_reversed;
        self.rest += if is_back { -speed } else { speed };
        let pixels = self.rest.trunc();
        self.rest -= pixels;
        pixels as i32
    }
}

impl PadToKey {
    /// Adds the pad of a player. False if the file says nothing that it can do.
    pub fn add(&mut self, mappings: &[Mapping], inputs: &[Input]) -> bool {
        let mut pad = Pad::default();
        for mapping in mappings {
            match &mapping.kind[..] {
                b"mouse" => {
                    let names = mapping.triggers.iter();
                    let names =
                        names.filter(|name| matches!(&name[..], b"joystick1" | b"joystick2"));
                    if let Some(stick) = names.filter_map(|name| stick(inputs, name)).next_back() {
                        pad.mouse = Some(stick);
                    }
                }
                // a sequence is not held
                b"" | b"key" if mapping.mode != b"sequence" => {
                    pad.actions.extend(action(mapping, inputs));
                }
                _ => {}
            }
        }
        let is_useful = !pad.actions.is_empty() || pad.mouse.is_some();
        if is_useful {
            self.pads.push(pad);
        }
        is_useful
    }

    /// All the keys that can be pressed.
    pub fn keys(&self) -> BTreeSet<u16> {
        let actions = self.pads.iter().flat_map(|pad| &pad.actions);
        actions.flat_map(|action| &action.keys).copied().collect()
    }

    pub fn has_mouse(&self) -> bool {
        let needs = |pad: &Pad| {
            pad.mouse.is_some() || pad.actions.iter().any(|action| !action.mouse.is_empty())
        };
        self.pads.iter().any(needs)
    }

    /// How many actions there are, and how many sticks move the mouse.
    pub fn counts(&self) -> (usize, usize) {
        let actions = self.pads.iter().map(|pad| pad.actions.len()).sum();
        let sticks = self.pads.iter().filter(|pad| pad.mouse.is_some());
        (actions, sticks.count())
    }

    /// Reads the pads, and gives what changes. `state` gives a control of a pad: see [`Binding::is_pressed`].
    pub fn poll(&mut self, state: impl Fn(usize, Kind, i32) -> i32, mut send: impl FnMut(Event)) {
        for (at, pad) in self.pads.iter_mut().enumerate() {
            if let Some(axes) = &mut pad.mouse {
                let [x, y] = axes.each_mut().map(|axis| {
                    let place = state(at, Kind::Axis, axis.id);
                    axis.pixels(place)
                });
                if (x, y) != (0, 0) {
                    send(Event::Move { x, y });
                }
            }
            for action in &mut pad.actions {
                let is_pressed =
                    |trigger: &Binding| trigger.is_pressed(state(at, trigger.kind, trigger.id));
                let is_active = if action.any {
                    action.triggers.iter().any(is_pressed)
                } else {
                    action.triggers.iter().all(is_pressed)
                };
                action.set(is_active, &mut self.keys, &mut self.buttons, &mut send);
            }
        }
    }

    /// Releases everything.
    pub fn stop(&mut self, mut send: impl FnMut(Event)) {
        for action in self.pads.iter_mut().flat_map(|pad| &mut pad.actions) {
            action.set(false, &mut self.keys, &mut self.buttons, &mut send);
        }
    }
}

impl Action {
    fn set(
        &mut self,
        is_active: bool,
        keys: &mut Held,
        buttons: &mut Held,
        send: &mut impl FnMut(Event),
    ) {
        if std::mem::replace(&mut self.is_active, is_active) == is_active {
            return;
        }
        let is_pressed = is_active;
        if is_active {
            for &code in self.keys.iter().filter(|&&code| keys.press(code)) {
                send(Event::Key { code, is_pressed });
            }
            for &code in self.mouse.iter().filter(|&&code| buttons.press(code)) {
                send(Event::Button { code, is_pressed });
            }
        } else {
            for &code in self
                .mouse
                .iter()
                .rev()
                .filter(|&&code| buttons.release(code))
            {
                send(Event::Button { code, is_pressed });
            }
            for &code in self.keys.iter().rev().filter(|&&code| keys.release(code)) {
                send(Event::Key { code, is_pressed });
            }
        }
    }
}

/// Whether a virtual device can replay the mappings: a keyboard or a mouse, and at least one pad.
pub fn enabled(has_keyboard: bool, has_mouse: bool, has_pads: bool) -> bool {
    (has_keyboard || has_mouse) && has_pads
}

#[cfg(test)]
mod tests {
    use super::*;

    fn input(name: &'static str, kind: Kind, id: i32, value: i32) -> Input<'static> {
        let binding = Binding { kind, id, value };
        Input {
            name: name.as_bytes(),
            binding,
        }
    }

    fn mapping(kind: &str, triggers: &[&str], mode: &str, targets: &[&str]) -> Mapping {
        let set = |names: &[&str]| names.iter().map(|name| name.as_bytes().to_vec()).collect();
        Mapping {
            triggers: set(triggers),
            kind: kind.into(),
            mode: mode.into(),
            targets: set(targets),
            description: Vec::new(),
        }
    }

    fn pad() -> [Input<'static>; 5] {
        [
            input("hotkey", Kind::Button, 0, 1),
            input("start", Kind::Button, 1, 1),
            input("joystick1left", Kind::Axis, 0, -1),
            input("joystick1up", Kind::Axis, 1, -1),
            input("a", Kind::Key, 4, 1),
        ]
    }

    #[test]
    fn chords() {
        let mut keys = PadToKey::default();
        let mappings = [
            mapping(
                "key",
                &["hotkey", "start"],
                "all",
                &["KEY_Q", "KEY_LEFTCTRL"],
            ),
            mapping("", &["hotkey", "start"], "any", &["KEY_Q", "BTN_LEFT"]),
            mapping("key", &["a"], "", &["KEY_A"]),
            mapping("key", &["b"], "", &["KEY_B"]),
            mapping("exec", &["start"], "", &["KEY_C"]),
            mapping("key", &["start"], "sequence", &["KEY_D"]),
            mapping("key", &["start"], "", &["KEY_NONE"]),
        ];
        assert!(keys.add(&mappings, &pad()));
        assert_eq!((keys.counts(), keys.has_mouse()), ((2, 0), true));
        assert_eq!(keys.keys().into_iter().collect::<Vec<_>>(), [16, 29]);

        let mut poll = |buttons: [i32; 2]| {
            let mut events = Vec::new();
            keys.poll(|_, _, id| buttons[id as usize], |event| events.push(event));
            events
        };
        let key = |code, is_pressed| Event::Key { code, is_pressed };
        let left = |is_pressed| Event::Button {
            code: 0x110,
            is_pressed,
        };
        assert_eq!(poll([0, 0]), []);
        assert_eq!(poll([1, 0]), [key(16, true), left(true)]);
        assert_eq!(poll([1, 1]), [key(29, true)]); // Q is already pressed
        assert_eq!(poll([1, 1]), []);
        assert_eq!(poll([0, 1]), [key(29, false)]);
        let mut events = Vec::new();
        keys.stop(|event| events.push(event));
        assert_eq!(events, [left(false), key(16, false)]);
    }

    #[test]
    fn sticks() {
        let mut keys = PadToKey::default();
        let mappings = [
            mapping("mouse", &["joystick1"], "", &[]),
            mapping("key", &["joystick1down"], "", &["KEY_DOWN"]),
        ];
        assert!(keys.add(&mappings, &pad()));
        assert_eq!(keys.counts(), (1, 1));
        let mut events = Vec::new();
        keys.poll(
            |_, _, id| [-32768, 32767][id as usize],
            |event| events.push(event),
        );
        let down = Event::Key {
            code: 108,
            is_pressed: true,
        };
        assert_eq!(events, [Event::Move { x: -48, y: 48 }, down]);

        // half a pixel each time
        let mut axis = Axis {
            id: 0,
            is_reversed: true,
            rest: 0.0,
        };
        let moves: Vec<_> = (0..4).map(|_| axis.pixels(8733)).collect();
        assert_eq!(moves, [0, -1, 0, -1]);
        assert_eq!(axis.pixels(6000), 0);
    }

    #[test]
    fn nothing_to_do() {
        let mut keys = PadToKey::default();
        assert!(!keys.add(&[], &pad()));
        assert!(!keys.add(&[mapping("mouse", &["joystick2"], "", &[])], &pad()));
        assert!(!keys.has_mouse() && keys.keys().is_empty());
    }
    #[test]
    fn enabled_when_there_is_a_device_and_a_pad() {
        assert!(enabled(true, false, true));
        assert!(enabled(false, true, true));
        assert!(enabled(true, true, true));
        assert!(!enabled(false, false, true));
        assert!(!enabled(true, true, false));
    }
}
