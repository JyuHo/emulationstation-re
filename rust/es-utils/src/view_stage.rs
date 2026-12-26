//! The stage of the views: the camera that goes from one view to another, the fade between them, and the zoom on a game
//! when it starts.

use crate::game_views::Transition;
use crate::geometry::{Transform, Vector};

/// How the view leaves when a game starts.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Style {
    Fade,
    FastFade,
    /// The camera goes to the picture of the game, until it fills the screen.
    Slide,
    FastSlide,
    Instant,
}

impl Style {
    /// The one that the user chose for the games, else the one for the lists.
    pub fn new(of_games: &[u8], of_lists: &[u8], is_instant: bool) -> Self {
        let name = match of_games {
            b"" | b"auto" => of_lists,
            _ => of_games,
        };
        match name {
            _ if is_instant => Self::Instant,
            b"fade" => Self::Fade,
            b"fast fade" => Self::FastFade,
            b"slide" | b"fade & slide" => Self::Slide,
            b"fast slide" | b"auto" => Self::FastSlide,
            _ => Self::Instant,
        }
    }

    fn duration(self) -> i32 {
        match self {
            Self::Fade => 800,
            Self::FastFade => 400,
            Self::Slide => 1500,
            Self::FastSlide => 750,
            Self::Instant => 10,
        }
    }

    fn duration_back(self) -> i32 {
        match self {
            Self::Fade | Self::FastFade => 800,
            Self::Slide | Self::FastSlide => 600,
            Self::Instant => 10,
        }
    }

    fn is_slide(self) -> bool {
        matches!(self, Self::Slide | Self::FastSlide)
    }
}

/// The game that starts.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Launch {
    /// The place of its view
    pub view: Vector,
    /// The middle of its picture in the view, and its size. No size if it is not known.
    pub center: Vector,
    pub size: [f32; 2],
    pub screen: [f32; 2],
    pub style: Style,
}

impl Launch {
    /// How large the picture is when it fills the screen.
    fn zoom(&self) -> f32 {
        let [width, height] = self.size;
        if width > 0.0 && height > 0.0 {
            (self.screen[0] / width)
                .min(self.screen[1] / height)
                .max(1.0)
        } else {
            1.0
        }
    }
}

/// What the program has to do after a frame.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Event {
    Nothing,
    /// The new view is there: the help is its own.
    Arrived,
    /// The view has left: the game can start.
    Ready,
    /// The view is back after the game, and the help is its own.
    Back,
}

/// What is seen of the stage.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Seen {
    pub camera: Transform,
    /// From 0 to 1, when nothing can be seen anymore
    pub fade: f32,
    /// The camera goes to a view, or to a game that starts.
    pub is_moving: bool,
    /// From the start of a game until the view is back.
    pub is_locked: bool,
}

/// The camera goes to the picture of a game.
#[derive(Clone, Copy)]
struct Zoom {
    from: [f32; 2],
    to: [f32; 2],
    largest: f32,
}

#[derive(Clone, Copy)]
enum Kind {
    Fade,
    Slide { from: Vector, to: Vector },
    Jump { to: Vector },
    Zoom(Zoom),
}

#[derive(Clone, Copy)]
enum Then {
    /// Shows this place, and the fade goes away.
    Show(Vector),
    Tell(Event),
}

#[derive(Clone, Copy)]
struct Motion {
    kind: Kind,
    /// In milliseconds. Below 0 while it waits.
    time: i32,
    duration: i32,
    is_reversed: bool,
    then: Then,
}

impl Motion {
    fn new(kind: Kind, duration: i32, then: Then) -> Self {
        Self {
            kind,
            time: 0,
            duration,
            is_reversed: false,
            then,
        }
    }

    fn back(self, wait: i32) -> Self {
        Self {
            time: -wait,
            is_reversed: true,
            ..self
        }
    }
}

const FADE: i32 = 240;
/// The new view gets its pictures.
const FADE_WAIT: i32 = 320;
/// The textures come back after a game: the view stays zoomed until then.
const BACK_WAIT: i32 = 250;

pub struct Stage {
    pub seen: Seen,
    /// To a view or to a game
    motion: Option<Motion>,
    /// From a game
    back: Option<Motion>,
    launch: Option<Launch>,
    screen: [f32; 2],
}

impl Default for Stage {
    fn default() -> Self {
        Self {
            seen: Seen {
                camera: Transform::IDENTITY,
                fade: 0.0,
                is_moving: false,
                is_locked: false,
            },
            motion: None,
            back: None,
            launch: None,
            screen: [0.0; 2],
        }
    }
}

fn between(from: f32, to: f32, part: f32) -> f32 {
    from + (to - from) * part.clamp(0.0, 1.0)
}

/// Slow at both ends.
fn smooth(time: f32) -> f32 {
    let time = time.clamp(0.0, 1.0);
    time * time * time * (time * (time * 6.0 - 15.0) + 10.0)
}

impl Stage {
    fn place(&self) -> Vector {
        let camera = &self.seen.camera.0;
        [-camera[12], -camera[13], -camera[14]]
    }

    fn show(&mut self, place: Vector) {
        let camera = &mut self.seen.camera.0[12..15];
        camera.copy_from_slice(&place.map(|value| -value));
    }

    /// In front of this column of the row of views, at once.
    pub fn put(&mut self, x: f32) {
        self.seen.camera.0[12] = -x;
    }

    /// The views moved together: what is seen stays the same.
    pub fn follow(&mut self, by: f32) {
        self.seen.camera.0[12] -= by;
    }

    pub fn stop(&mut self) {
        self.start(None);
    }

    fn start(&mut self, motion: Option<Motion>) {
        self.motion = motion;
        self.seen.is_moving = motion.is_some();
    }

    /// Goes to the view at this place. Tells whether the help has to change now.
    pub fn go(&mut self, to: Vector, transition: Transition) -> bool {
        let from = self.place();
        if to == from && !self.seen.is_moving {
            return false;
        }
        match transition {
            Transition::Fade => return self.go_with_fade(to),
            Transition::Slide => {
                let slide = Motion::new(Kind::Slide { from, to }, 400, Then::Tell(Event::Nothing));
                self.start(Some(slide));
            }
            Transition::Instant => {
                let jump = Motion::new(Kind::Jump { to }, 1, Then::Tell(Event::Nothing));
                self.start(Some(jump));
            }
        }
        // that of the motion before this one, if there was one
        self.seen.fade = 0.0;
        true
    }

    /// A fade that is already there goes on from where it is.
    fn go_with_fade(&mut self, to: Vector) -> bool {
        self.start(Some(Motion::new(Kind::Fade, FADE, Then::Show(to))));
        if to != self.place() {
            return self.advance((self.seen.fade * FADE as f32) as i32) == Event::Arrived;
        }
        // the same place: only the second half
        self.advance(FADE);
        self.advance(FADE_WAIT);
        self.advance(FADE - (self.seen.fade * FADE as f32) as i32);
        true
    }

    /// Leaves the view for a game. Tells whether its picture is shown until the game is there: a slide already ends on it.
    pub fn launch(&mut self, launch: Launch) -> bool {
        let from = self.place();
        if let Some(Then::Show(place)) = self.motion.map(|motion| motion.then) {
            self.show(place);
        }
        let zoom = launch.zoom();
        let kind = Self::kind_of(&launch, [from[0], from[1]]);
        let then = Then::Tell(Event::Ready);
        self.start(Some(Motion::new(kind, launch.style.duration(), then)));
        self.launch = Some(launch);
        self.back = None;
        self.screen = launch.screen;
        self.seen.is_locked = true;
        !launch.style.is_slide() || zoom <= 1.0
    }

    fn kind_of(launch: &Launch, from: [f32; 2]) -> Kind {
        if matches!(launch.style, Style::Fade | Style::FastFade) {
            return Kind::Fade;
        }
        let to = std::array::from_fn(|axis| launch.center[axis] + launch.view[axis]);
        let largest = launch.zoom();
        Kind::Zoom(Zoom { from, to, largest })
    }

    /// Comes back to the view, after the game or without it.
    pub fn come_back(&mut self, is_after_game: bool) {
        let Some(launch) = self.launch.take() else {
            return;
        };
        let wait = if is_after_game && launch.style.is_slide() {
            BACK_WAIT
        } else {
            0
        };
        let kind = Self::kind_of(&launch, [launch.view[0], launch.view[1]]);
        let then = Then::Tell(Event::Back);
        let motion = Motion::new(kind, launch.style.duration_back(), then);
        self.back = Some(motion.back(wait));
    }

    pub fn update(&mut self, time: i32, screen: [f32; 2]) -> Event {
        self.screen = screen;
        let event = self.advance(time);
        let Some(mut back) = self.back.take() else {
            return event;
        };
        if self.step(&mut back, time) {
            self.seen.is_locked = false;
            return Event::Back;
        }
        self.back = Some(back);
        event
    }

    /// Moves to a view or to a game.
    fn advance(&mut self, time: i32) -> Event {
        let Some(mut motion) = self.motion else {
            return Event::Nothing;
        };
        let is_over = self.step(&mut motion, time);
        if !is_over {
            self.motion = Some(motion);
            return Event::Nothing;
        }
        self.start(None);
        match motion.then {
            Then::Tell(event) => event,
            Then::Show(place) => {
                self.show(place);
                let fade = Motion::new(Kind::Fade, FADE, Then::Tell(Event::Nothing));
                self.start(Some(fade.back(FADE_WAIT)));
                Event::Arrived
            }
        }
    }

    /// Tells whether the motion is over.
    fn step(&mut self, motion: &mut Motion, time: i32) -> bool {
        motion.time += time;
        if motion.time < 0 {
            return false;
        }
        let part = (motion.time as f32 / motion.duration as f32).min(1.0);
        let time = if motion.is_reversed { 1.0 - part } else { part };
        match motion.kind {
            Kind::Fade => self.seen.fade = between(0.0, 1.0, time),
            Kind::Jump { to } => self.show(to),
            Kind::Slide { from, to } => {
                let left = time - 1.0;
                let part = left * left * left + 1.0;
                self.show(std::array::from_fn(|axis| {
                    between(from[axis], to[axis], part)
                }));
            }
            Kind::Zoom(zoom) => self.zoom(&zoom, time),
        }
        part == 1.0
    }

    fn zoom(&mut self, zoom: &Zoom, time: f32) {
        let part = time * time;
        let scale = between(1.0, zoom.largest, part);
        let mut camera = Transform::IDENTITY;
        camera.scale([scale; 3]);
        let move_of = |axis: usize| {
            let from = zoom.from[axis] + self.screen[axis] / 2.0;
            let center = between(from, zoom.to[axis], smooth(time));
            self.screen[axis] / scale / 2.0 - center
        };
        camera.translate([move_of(0), move_of(1), 0.0]);
        self.seen.camera = camera;
        self.seen.fade = between(0.0, 1.0, part);
    }

    /// The help is outside of the camera: it goes with the fade when a game starts.
    pub fn help_opacity(&self) -> u8 {
        if self.seen.is_locked {
            ((1.0 - self.seen.fade.sqrt()) * 255.0) as u8
        } else {
            255
        }
    }
}

/// Whether a view of this size at this place is in front of the camera, whose change is `camera`.
pub fn shows(camera: &Transform, place: [f32; 2], size: [f32; 2], screen: [f32; 2]) -> bool {
    let from_screen = camera.inverse();
    let start = from_screen.column(3);
    let end = from_screen.apply([screen[0], screen[1], 0.0]);
    (0..2).all(|axis| place[axis] + size[axis] > start[axis] && place[axis] < end[axis])
}

#[cfg(test)]
mod tests {
    use super::*;

    const SCREEN: [f32; 2] = [1920.0, 1080.0];
    const VIEW: Vector = [3840.0, 2160.0, 0.0];

    fn x_and_fade(stage: &Stage) -> (f32, f32) {
        (stage.seen.camera.0[12], stage.seen.fade)
    }

    #[test]
    fn styles() {
        let new = |games: &str, lists: &str| Style::new(games.as_bytes(), lists.as_bytes(), false);
        assert_eq!(new("auto", "auto"), Style::FastSlide);
        assert_eq!(new("", "fade & slide"), Style::Slide);
        assert_eq!(new("fast fade", "slide"), Style::FastFade);
        assert_eq!(new("other", "slide"), Style::Instant);
        assert_eq!(Style::new(b"fade", b"fade", true), Style::Instant);
    }

    #[test]
    fn slide_to_a_view() {
        let mut stage = Stage::default();
        assert!(!stage.go([0.0; 3], Transition::Slide));
        assert!(stage.go(VIEW, Transition::Slide));
        assert_eq!(stage.update(200, SCREEN), Event::Nothing);
        assert_eq!(x_and_fade(&stage), (-3360.0, 0.0));
        assert!(stage.seen.is_moving);
        stage.update(200, SCREEN);
        assert_eq!(x_and_fade(&stage), (-3840.0, 0.0));
        assert!(!stage.seen.is_moving);
    }

    #[test]
    fn fade_to_a_view() {
        let mut stage = Stage::default();
        assert!(!stage.go(VIEW, Transition::Fade));
        stage.update(120, SCREEN);
        assert_eq!(x_and_fade(&stage), (0.0, 0.5));
        assert_eq!(stage.update(120, SCREEN), Event::Arrived);
        assert_eq!(x_and_fade(&stage), (-3840.0, 1.0));
        stage.update(FADE_WAIT + 60, SCREEN);
        assert_eq!(x_and_fade(&stage), (-3840.0, 0.75));
        // to another one from there: the fade goes on
        assert!(!stage.go([0.0; 3], Transition::Fade));
        assert_eq!(x_and_fade(&stage), (-3840.0, 0.75));
        // a slide does not keep it
        assert!(stage.go([0.0; 3], Transition::Slide));
        assert_eq!(stage.seen.fade, 0.0);
    }

    fn launch(style: Style, size: [f32; 2]) -> Launch {
        Launch {
            view: VIEW,
            center: [480.0, 540.0, 0.0],
            size,
            screen: SCREEN,
            style,
        }
    }

    #[test]
    fn start_of_a_game() {
        let mut stage = Stage::default();
        stage.go(VIEW, Transition::Instant);
        stage.update(1, SCREEN);
        let before = stage.seen.camera;
        assert!(!stage.launch(launch(Style::FastSlide, [480.0, 540.0])));
        assert!(stage.seen.is_locked);
        assert_eq!(stage.update(750, SCREEN), Event::Ready);
        // the picture of the game is in the middle, twice as large
        let center = stage
            .seen
            .camera
            .apply([VIEW[0] + 480.0, VIEW[1] + 540.0, 0.0]);
        assert_eq!((center, stage.seen.camera.0[0]), ([960.0, 540.0, 0.0], 2.0));
        assert_eq!(stage.help_opacity(), 0);

        stage.come_back(true);
        assert_eq!(stage.update(BACK_WAIT, SCREEN), Event::Nothing);
        assert_eq!(stage.seen.fade, 1.0);
        assert_eq!(stage.update(600, SCREEN), Event::Back);
        assert_eq!((stage.seen.camera, stage.seen.fade), (before, 0.0));
        assert_eq!((stage.seen.is_locked, stage.help_opacity()), (false, 255));
    }

    #[test]
    fn picture_during_the_start() {
        let mut stage = Stage::default();
        assert!(stage.launch(launch(Style::Fade, [480.0, 540.0])));
        assert!(stage.launch(launch(Style::Slide, [0.0; 2])));
        assert!(stage.launch(launch(Style::Slide, [4000.0, 10.0])));
        assert!(!stage.launch(launch(Style::Slide, [10.0, 10.0])));
    }

    #[test]
    fn views_in_front_of_the_camera() {
        let mut stage = Stage::default();
        stage.put(1920.0);
        let shows = |x| shows(&stage.seen.camera, [x, 0.0], SCREEN, SCREEN);
        assert_eq!(
            [0.0, 1.0, 3839.0, 3840.0].map(shows),
            [false, true, true, false]
        );
    }
}
