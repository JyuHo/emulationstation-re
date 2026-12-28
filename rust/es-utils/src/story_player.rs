//! Plays a storyboard of a theme on a component: what moves, from when, and what comes back at the end.

use crate::animation::{after_animations, mix_colors, Next, Progress, Rules};
use crate::theme::storyboard::{Animation, Storyboard};
use crate::theme::value::{Kind, Value};
use std::cell::{Cell, RefCell};
use std::collections::{BTreeMap, BTreeSet};
use std::rc::Rc;

const SOUND: &[u8] = b"sound";

/// The value of a property of a component. The numbers are more exact than the ones of the themes: some components
/// write them in the parameters of a shader.
#[derive(Clone, Debug, PartialEq)]
pub enum Property {
    Number(f64),
    Color(u32),
    Bool(bool),
    Text(Rc<[u8]>),
    Pair([f32; 2]),
    Area([f32; 4]),
}

impl From<&Value> for Property {
    fn from(value: &Value) -> Self {
        match value {
            Value::Rect(area) => Property::Area(*area),
            Value::Pair(pair) => Property::Pair(*pair),
            Value::Text(text) => Property::Text(text[..].into()),
            Value::Color(color) => Property::Color(*color),
            Value::Float(number) => Property::Number(f64::from(*number)),
            Value::Bool(is_true) => Property::Bool(*is_true),
        }
    }
}

fn no_text() -> Property {
    Property::Text(Rc::new([]))
}

/// What moves. It can ask the player anything meanwhile, also to stop.
pub trait Actor {
    /// `None` if it does not have it.
    fn property(&self, name: &[u8]) -> Option<Property>;
    fn set_property(&self, name: &[u8], value: &Property);
    /// The screen has to be drawn at each frame, or not any more.
    fn keep_awake(&self, is_playing: bool);
}

/// An animation, whose first and last values may still be the ones of the component.
struct Move {
    kind: Option<Kind>,
    property: Rc<[u8]>,
    from: Option<Property>,
    to: Option<Property>,
    begin: i32,
    rules: Rules,
}

impl From<&Animation> for Move {
    fn from(animation: &Animation) -> Self {
        Move {
            kind: animation.kind,
            property: animation.property[..].into(),
            from: animation.from.as_ref().map(Into::into),
            to: animation.to.as_ref().map(Into::into),
            begin: animation.begin,
            rules: Rules {
                duration: animation.duration,
                repeat: animation.repeat,
                auto_reverse: animation.auto_reverse,
                easing: animation.easing,
            },
        }
    }
}

impl Move {
    fn is_sound(&self) -> bool {
        *self.property == *SOUND
    }

    /// 0 is the first value, 1 the last one. A value of another kind counts as nothing.
    fn at(&self, percent: f32) -> Property {
        let percent = f64::from(percent);
        // What cannot be mixed only changes at the end
        let nearest = if percent >= 0.9999 {
            &self.to
        } else {
            &self.from
        };
        let mix = |from: f32, to: f32| {
            (f64::from(from) * (1.0 - percent) + f64::from(to) * percent) as f32
        };
        match self.kind {
            Some(Kind::Float) => {
                Property::Number(number(&self.from) * (1.0 - percent) + number(&self.to) * percent)
            }
            Some(Kind::Color) => Property::Color(mix_colors(
                color(&self.from),
                color(&self.to),
                percent as f32,
            )),
            Some(Kind::Pair) => {
                let (from, to) = (area(&self.from), area(&self.to));
                Property::Pair([mix(from[0], to[0]), mix(from[1], to[1])])
            }
            Some(Kind::Rect) => {
                let (from, to) = (whole_area(&self.from), whole_area(&self.to));
                Property::Area(std::array::from_fn(|i| mix(from[i], to[i])))
            }
            Some(Kind::Bool) => Property::Bool(matches!(nearest, Some(Property::Bool(true)))),
            Some(Kind::Path | Kind::Text) | None => match nearest {
                Some(Property::Text(text)) => Property::Text(text.clone()),
                _ => no_text(),
            },
        }
    }
}

fn number(value: &Option<Property>) -> f64 {
    match value {
        Some(Property::Number(number)) => *number,
        _ => 0.0,
    }
}

fn color(value: &Option<Property>) -> u32 {
    match value {
        Some(Property::Color(color)) => *color,
        _ => 0,
    }
}

/// A pair is the start of an area.
fn area(value: &Option<Property>) -> [f32; 4] {
    match value {
        Some(Property::Pair([x, y])) => [*x, *y, 0.0, 0.0],
        _ => whole_area(value),
    }
}

fn whole_area(value: &Option<Property>) -> [f32; 4] {
    match value {
        Some(Property::Area(area)) => *area,
        _ => [0.0; 4],
    }
}

#[derive(Default)]
struct Stage {
    moves: Vec<Move>,
    /// The moves that are played, and the ones that are over.
    current: Vec<(usize, Progress)>,
    finished: Vec<usize>,
    time: i32,
    played: i32,
    /// What the component had before the storyboard.
    initial: BTreeMap<Rc<[u8]>, Option<Property>>,
    is_started: bool,
    /// The properties that something else moves.
    disabled: BTreeSet<Vec<u8>>,
}

impl Stage {
    fn is_disabled(&self, property: &[u8]) -> bool {
        self.disabled.contains(property)
    }

    fn clear(&mut self) {
        self.current.clear();
        self.finished.clear();
    }

    fn is_known(&self, index: usize) -> bool {
        self.current.iter().any(|(current, _)| *current == index) || self.finished.contains(&index)
    }
}

pub struct Player<A> {
    actor: A,
    event: Vec<u8>,
    repeat: i32,
    repeat_at: i32,
    is_playing: Cell<bool>,
    // Never borrowed while the actor works: it can call the player
    stage: RefCell<Stage>,
}

impl<A: Actor> Player<A> {
    pub fn new(storyboard: &Storyboard, actor: A) -> Self {
        let moves = storyboard.animations.iter();
        let moves = moves.filter(|animation| animation.enabled).map(Into::into);
        Player {
            actor,
            event: storyboard.event.clone(),
            repeat: storyboard.repeat,
            repeat_at: storyboard.repeat_at,
            is_playing: Cell::new(false),
            stage: RefCell::new(Stage {
                moves: moves.collect(),
                ..Stage::default()
            }),
        }
    }

    pub fn event(&self) -> &[u8] {
        &self.event
    }

    pub fn is_playing(&self) -> bool {
        self.is_playing.get()
    }

    pub fn pause(&self) {
        if self.is_playing.replace(false) {
            self.actor.keep_awake(false);
        }
    }

    /// Stops, and gives back to the component what it had.
    pub fn stop(&self) {
        self.pause();
        self.restore(|_, _| true);
        self.stage.borrow_mut().clear();
    }

    /// Nothing moves any more, and the component keeps what it has.
    pub fn leave(&self) {
        self.pause();
        self.stage.borrow_mut().clear();
    }

    /// What the component has now is what it keeps.
    pub fn forget_initial(&self) {
        self.stage.borrow_mut().initial.clear();
    }

    pub fn enable_property(&self, name: &[u8], is_enabled: bool) {
        let mut stage = self.stage.borrow_mut();
        if is_enabled {
            stage.disabled.remove(name);
        } else {
            stage.disabled.insert(name.to_vec());
        }
    }

    /// From the start.
    pub fn start(&self) {
        self.start_at(0, true);
    }

    fn start_at(&self, time: i32, restores: bool) {
        if !self.is_playing.replace(true) {
            self.actor.keep_awake(true);
        }
        {
            let mut stage = self.stage.borrow_mut();
            stage.time = time;
            stage.clear();
        }
        if time > 0 {
            self.skip_to(time);
            return;
        }

        self.actor.set_property(SOUND, &no_text());
        if restores && self.stage.borrow().is_started {
            // Not the ones that are written at once
            self.restore(|stage, name| {
                !stage
                    .moves
                    .iter()
                    .any(|m| m.begin == 0 && *m.property == *name)
            });
        }
        let stage = &mut *self.stage.borrow_mut();
        let first = stage.moves.iter().enumerate().filter(|(_, m)| m.begin == 0);
        stage
            .current
            .extend(first.map(|(index, _)| (index, Progress::default())));
    }

    /// The animations that end before `time` do not move anything.
    fn skip_to(&self, time: i32) {
        {
            let stage = &mut *self.stage.borrow_mut();
            let over = stage.moves.iter().enumerate();
            let over = over.filter(|(_, m)| m.begin.wrapping_add(m.rules.duration) <= time);
            stage.finished.extend(over.map(|(index, _)| index));
        }
        self.add_new_moves();
    }

    fn restore(&self, is_chosen: impl Fn(&Stage, &[u8]) -> bool) {
        let initial: Vec<_> = {
            let stage = self.stage.borrow();
            let initial = stage.initial.iter();
            let initial =
                initial.filter(|(name, _)| !stage.is_disabled(name) && is_chosen(&stage, name));
            initial
                .map(|(name, value)| (name.clone(), value.clone()))
                .collect()
        };
        for (name, value) in initial {
            if let Some(value) = value {
                self.actor.set_property(&name, &value);
            }
        }
    }

    /// The missing values of a move are the ones of the component when it starts.
    fn complete(&self, index: usize) {
        let missing = {
            let stage = self.stage.borrow();
            let m = &stage.moves[index];
            (m.from.is_none() || m.to.is_none()).then(|| m.property.clone())
        };
        if let Some(name) = missing {
            let value = self.actor.property(&name);
            let m = &mut self.stage.borrow_mut().moves[index];
            m.from = m.from.take().or_else(|| value.clone());
            m.to = m.to.take().or(value);
        }
    }

    fn add_new_moves(&self) {
        let count = self.stage.borrow().moves.len();
        for index in 0..count {
            let is_new = {
                let stage = self.stage.borrow();
                stage.time >= stage.moves[index].begin && !stage.is_known(index)
            };
            if is_new {
                self.complete(index);
                let mut stage = self.stage.borrow_mut();
                stage.current.push((index, Progress::default()));
            }
        }
    }

    /// The first time, keeps what the component had, and writes the first values.
    fn prepare(&self) {
        let is_first = !std::mem::replace(&mut self.stage.borrow_mut().is_started, true);
        if !is_first {
            return;
        }
        let moves: Vec<_> = {
            let stage = self.stage.borrow();
            let moves = stage.moves.iter();
            moves
                .map(|m| (m.property.clone(), m.begin, m.is_sound()))
                .collect()
        };
        for (name, _, is_sound) in &moves {
            if !is_sound {
                let value = self.actor.property(name);
                self.stage.borrow_mut().initial.insert(name.clone(), value);
            }
        }
        for (index, (name, begin, is_sound)) in moves.iter().enumerate() {
            if *begin == 0 {
                self.write_first_value(index, name, *is_sound);
            }
        }
    }

    fn write_first_value(&self, index: usize, name: &[u8], is_sound: bool) {
        let first = {
            let stage = self.stage.borrow();
            let from = &stage.moves[index].from;
            from.clone().filter(|_| !stage.is_disabled(name))
        };
        if is_sound {
            let m = &mut self.stage.borrow_mut().moves[index];
            m.from.get_or_insert_with(no_text);
            m.to.get_or_insert_with(no_text);
        } else {
            self.complete(index);
        }
        if let Some(first) = first {
            self.actor.set_property(name, &first);
        }
    }

    /// `elapsed`: the milliseconds since the last time. False once it is over.
    pub fn update(&self, elapsed: i32) -> bool {
        // After a long time without a frame, it goes on from where it was
        if !self.is_playing() || elapsed > 500 {
            return true;
        }
        self.prepare();
        {
            let mut stage = self.stage.borrow_mut();
            stage.time = stage.time.wrapping_add(elapsed);
        }
        self.add_new_moves();
        let count = self.stage.borrow().current.len();
        for place in (0..count).rev() {
            self.play(place, elapsed);
        }
        self.go_on()
    }

    /// Moves one property.
    fn play(&self, place: usize, elapsed: i32) {
        let (name, value, is_ended, is_sound) = {
            let stage = &mut *self.stage.borrow_mut();
            // The component may have stopped it
            let Some((index, progress)) = stage.current.get_mut(place) else {
                return;
            };
            let (index, m) = (*index, &stage.moves[*index]);
            let shown = progress.update(elapsed, &m.rules);
            if shown.is_ended {
                stage.current.remove(place);
                stage.finished.push(index);
            }
            let value = (!stage.disabled.contains(&*m.property)).then(|| m.at(shown.value));
            (m.property.clone(), value, shown.is_ended, m.is_sound())
        };
        if let Some(value) = value {
            self.actor.set_property(&name, &value);
        }
        if is_ended && is_sound {
            self.actor.set_property(SOUND, &no_text());
        }
    }

    fn go_on(&self) -> bool {
        let next = {
            let stage = &mut *self.stage.borrow_mut();
            let (finished, count) = (stage.finished.len(), stage.moves.len());
            after_animations(finished, count, self.repeat, &mut stage.played)
        };
        match next {
            Next::Wait => true,
            Next::End => {
                self.stage.borrow_mut().clear();
                self.pause();
                false
            }
            Next::Repeat => {
                self.start_at(self.repeat_at, self.repeat_at == 0);
                true
            }
        }
    }

    /// Whether it will end, and has not yet. What is without end does not keep anything waiting.
    pub fn is_ending(&self) -> bool {
        if !self.is_playing() || self.repeat <= 0 {
            return false;
        }
        let ends = |m: &Move| m.rules.repeat > 0 || m.rules.duration == 0;
        let stage = self.stage.borrow();
        let mut current = stage.current.iter();
        current.any(|(index, _)| ends(&stage.moves[*index]))
            || stage.moves.iter().any(|m| m.begin > stage.time && ends(m))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::theme::storyboard::Easing;

    /// What it receives. With a player, it lets it go at the first move.
    #[derive(Default)]
    struct Seen {
        written: RefCell<Vec<(Vec<u8>, Property)>>,
        awake: Cell<i32>,
        stops: RefCell<Option<std::rc::Weak<Player<Rc<Seen>>>>>,
    }

    impl Actor for Rc<Seen> {
        fn property(&self, _: &[u8]) -> Option<Property> {
            Some(Property::Number(0.5))
        }

        fn set_property(&self, name: &[u8], value: &Property) {
            if name == SOUND {
                return;
            }
            self.written
                .borrow_mut()
                .push((name.to_vec(), value.clone()));
            let player = self
                .stops
                .borrow()
                .as_ref()
                .and_then(std::rc::Weak::upgrade);
            if let Some(player) = player {
                player.leave();
            }
        }

        fn keep_awake(&self, is_playing: bool) {
            self.awake
                .set(self.awake.get() + if is_playing { 1 } else { -1 });
        }
    }

    fn animation(property: &[u8], begin: i32, to: f32) -> Animation {
        Animation {
            kind: Some(Kind::Float),
            property: property.to_vec(),
            from: None,
            to: Some(Value::Float(to)),
            begin,
            duration: 100,
            repeat: 1,
            auto_reverse: false,
            easing: Easing::Linear,
            enabled: true,
            enabled_if: Vec::new(),
        }
    }

    fn player(repeat: i32) -> (Rc<Seen>, Rc<Player<Rc<Seen>>>) {
        let seen = Rc::new(Seen::default());
        let storyboard = Storyboard {
            event: b"open".to_vec(),
            repeat,
            repeat_at: 0,
            animations: vec![animation(b"x", 0, 1.5), animation(b"y", 60, 2.5)],
        };
        (seen.clone(), Rc::new(Player::new(&storyboard, seen)))
    }

    fn numbers(seen: &Seen) -> Vec<(String, f64)> {
        let written = std::mem::take(&mut *seen.written.borrow_mut());
        let written = written.into_iter().map(|(name, value)| match value {
            Property::Number(number) => (String::from_utf8(name).unwrap(), number),
            _ => panic!("{value:?}"),
        });
        written.collect()
    }

    #[test]
    fn plays_once() {
        let (seen, player) = player(1);
        player.start();
        assert!(player.update(50) && player.is_ending());
        assert_eq!(numbers(&seen), [("x".into(), 1.0)]);
        // The second one starts with the time of the whole frame
        assert!(player.update(50));
        assert_eq!(numbers(&seen), [("y".into(), 1.5), ("x".into(), 1.5)]);
        assert_eq!(seen.awake.get(), 1);
        assert!(!player.update(60) && !player.is_playing());
        assert_eq!(numbers(&seen), [("y".into(), 2.5), ("x".into(), 1.5)]);
        assert_eq!(seen.awake.get(), 0);
        player.stop();
        numbers(&seen);
        player.start();
        assert_eq!(numbers(&seen), [("y".into(), 0.5)]);
    }

    #[test]
    fn the_component_lets_it_go() {
        let (seen, player) = player(0);
        player.start();
        *seen.stops.borrow_mut() = Some(Rc::downgrade(&player));
        assert!(player.update(70));
        assert_eq!(numbers(&seen).len(), 1);
        assert!(!player.is_playing());
        assert_eq!(seen.awake.get(), 0);
    }
}
