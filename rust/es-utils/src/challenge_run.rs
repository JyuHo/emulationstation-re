//! The referee of a challenge: finds the runs in what the memory of the game says, and which ones count.
//!
//! A run is one credit, from the start of the game to its end. The best score reached is its score, or the last one for
//! the games that take points back. For a race it is the time, that only counts at the finish.

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Refusal {
    Continue,
    /// The number of the requirement that is not met
    Settings(usize),
}

/// Which score is the one of a run, and which run is the best
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Goal {
    Highest,
    /// The game takes points back, as those of a lost fight: the last score of the run, and the highest of the runs
    Last,
    /// The lowest time of the runs that are finished
    Fastest,
}

impl Goal {
    /// Grows with how good a score is
    pub fn worth(self, score: i64) -> i64 {
        if self == Goal::Fastest {
            -score
        } else {
            score
        }
    }
}

/// What the memory says at a given time
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Sample {
    pub playing: bool,
    /// Nothing when it could not be read
    pub score: Option<i64>,
    pub finished: bool,
    pub continued: bool,
    /// The first requirement that is not met
    pub missing: Option<usize>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Run {
    pub score: i64,
    pub seconds: f64,
    pub finished: bool,
    pub refused: Option<Refusal>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Event {
    Started,
    Score(i64),
    Refused(Refusal),
}

/// The game may still show the score of the last run when a new one starts
const SETTLING: f64 = 2.0;
/// How many times in a row a lower score must be read: one alone can be a score that is being written
const CONFIRMATIONS: u32 = 2;

struct Open {
    started: f64,
    best: i64,
    collapsed: u32,
    /// When `playing` became false
    left: Option<f64>,
    /// `playing` was false since the last points: a score that starts again is then a new game
    was_left: bool,
    checked: bool,
    finished: bool,
    refused: Option<Refusal>,
}

pub struct Referee {
    gap: f64,
    goal: Goal,
    open: Option<Open>,
    runs: Vec<Run>,
}

impl Referee {
    pub fn new(gap: f64, goal: Goal) -> Self {
        Referee {
            gap,
            goal,
            open: None,
            runs: Vec::new(),
        }
    }

    fn start(&mut self, now: f64, score: i64) -> Option<Event> {
        self.open = Some(Open {
            started: now,
            best: score,
            collapsed: 0,
            left: None,
            was_left: false,
            checked: false,
            finished: false,
            refused: None,
        });
        Some(Event::Started)
    }

    fn close(&mut self, now: f64) {
        // without any point, it was not a run
        if let Some(open) = self.open.take().filter(|open| open.best > 0) {
            self.runs.push(Run {
                score: open.best,
                seconds: open.left.unwrap_or(now) - open.started,
                finished: open.finished,
                refused: open.refused,
            });
        }
    }

    /// `now` is in seconds, and never goes back.
    pub fn sample(&mut self, now: f64, mut sample: Sample) -> Option<Event> {
        if self.goal == Goal::Fastest && !sample.finished {
            // the time of a race that is not finished is nothing
            sample.score = Some(0);
        }
        let Some(open) = &mut self.open else {
            return if sample.playing {
                self.start(now, sample.score.unwrap_or(0))
            } else {
                None
            };
        };

        if !sample.playing {
            // the last points can come just before the end, between two samples
            let is_over = open.left.is_none() && open.refused.is_none() && self.goal != Goal::Last;
            if is_over && now - open.started >= SETTLING {
                open.best = open.best.max(sample.score.unwrap_or(0));
            }
            open.was_left = true;
            let left = *open.left.get_or_insert(now);
            if now - left >= self.gap {
                self.close(now);
            }
            return None;
        }
        open.left = None;

        if now - open.started < SETTLING {
            open.best = sample.score.unwrap_or(open.best);
            return None;
        }
        match open.refused {
            Some(Refusal::Continue) => return None,
            // the player sees in the history what the run was worth
            Some(Refusal::Settings(_)) => {
                open.best = open.best.max(sample.score.unwrap_or(0));
                return None;
            }
            None => {}
        }

        let refusal = if sample.continued {
            Some(Refusal::Continue)
        } else if open.checked {
            None
        } else {
            sample.missing.map(Refusal::Settings)
        };
        open.checked = true;
        if refusal.is_some() {
            open.refused = refusal;
            return refusal.map(Event::Refused);
        }

        open.finished |= sample.finished;
        let score = sample.score?;
        let lowest = if self.goal == Goal::Last {
            open.best
        } else {
            open.best - open.best / 2
        };
        if score >= lowest {
            open.collapsed = 0;
            if score <= open.best {
                return None;
            }
            open.best = score;
            open.was_left = false;
            return Some(Event::Score(score));
        }

        open.collapsed += 1;
        if open.collapsed < CONFIRMATIONS {
            None
        } else if self.goal == Goal::Last {
            open.best = score;
            open.collapsed = 0;
            None
        } else if open.was_left {
            self.close(now);
            self.start(now, score)
        } else {
            open.refused = Some(Refusal::Continue);
            open.refused.map(Event::Refused)
        }
    }

    /// The runs, when the emulator is closed. The one that was being played counts.
    pub fn finish(mut self, now: f64) -> Vec<Run> {
        self.close(now);
        self.runs
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const fn on(score: i64) -> Sample {
        Sample {
            playing: true,
            score: Some(score),
            finished: false,
            continued: false,
            missing: None,
        }
    }
    const fn off(score: i64) -> Sample {
        Sample {
            playing: false,
            ..on(score)
        }
    }

    /// One sample per second
    fn play(samples: &[Sample]) -> (Vec<Event>, Vec<Run>) {
        referee(Referee::new(2.0, Goal::Highest), samples)
    }

    fn referee(mut referee: Referee, samples: &[Sample]) -> (Vec<Event>, Vec<Run>) {
        let mut now = 0.0;
        let mut events = Vec::new();
        for &sample in samples {
            events.extend(referee.sample(now, sample));
            now += 1.0;
        }
        (events, referee.finish(now))
    }

    fn scores(samples: &[Sample]) -> Vec<(i64, Option<Refusal>)> {
        play(samples)
            .1
            .iter()
            .map(|run| (run.score, run.refused))
            .collect()
    }

    #[test]
    fn a_run() {
        let (events, runs) = play(&[
            off(900),
            on(0),
            on(0),
            on(0),
            on(10),
            on(30),
            on(30),
            off(30),
            off(30),
            off(30),
        ]);
        assert_eq!(events, [Event::Started, Event::Score(10), Event::Score(30)]);
        assert_eq!(
            runs,
            [Run {
                score: 30,
                seconds: 6.0,
                finished: false,
                refused: None
            }]
        );
    }

    #[test]
    fn the_demo_and_an_empty_run_are_nothing() {
        assert_eq!(
            scores(&[
                off(0),
                off(500),
                off(900),
                on(0),
                on(0),
                on(0),
                on(0),
                off(0),
                off(0),
                off(0)
            ]),
            []
        );
    }

    #[test]
    fn the_score_of_the_last_run_stays_for_a_moment() {
        assert_eq!(
            scores(&[on(900), on(0), on(0), on(5), on(20)]),
            [(20, None)]
        );
    }

    #[test]
    fn a_continue() {
        let samples = [on(0), on(0), on(100), on(200), on(0), on(0), on(900)];
        let (events, runs) = play(&samples);
        assert_eq!(events.last(), Some(&Event::Refused(Refusal::Continue)));
        assert_eq!(
            (runs.len(), runs[0].score, runs[0].refused),
            (1, 200, Some(Refusal::Continue))
        );
        // the game says it by itself
        let samples = [
            on(0),
            on(0),
            on(100),
            Sample {
                continued: true,
                ..on(101)
            },
            on(900),
        ];
        assert_eq!(scores(&samples), [(100, Some(Refusal::Continue))]);
    }

    #[test]
    fn a_race() {
        let race = |samples: &[Sample]| referee(Referee::new(2.0, Goal::Fastest), samples);
        let end = |time| Sample {
            finished: true,
            ..on(time)
        };
        let samples = [on(0), on(100), on(200), on(300), end(399), end(400), off(0)];
        let (events, runs) = race(&samples);
        assert_eq!(events[..2], [Event::Started, Event::Score(399)]);
        assert_eq!((runs[0].score, runs[0].finished), (400, true));
        // it was left, or the car crashed
        let samples = [on(0), on(100), on(200), on(300), off(300)];
        assert!(race(&samples).1.is_empty());
        // on another track
        let wrong = |sample| Sample {
            missing: Some(0),
            ..sample
        };
        let samples = [on(0), on(100), on(200), end(400)].map(wrong);
        assert_eq!(race(&samples).1[0].refused, Some(Refusal::Settings(0)));
    }

    #[test]
    fn the_last_points() {
        let samples = [on(0), on(0), on(100), off(130), off(900)];
        assert_eq!(scores(&samples), [(130, None)]);
        // the game may clear the score at once
        let samples = [on(0), on(0), on(100), off(0), off(0)];
        assert_eq!(scores(&samples), [(100, None)]);
    }

    #[test]
    fn a_game_that_takes_points_back() {
        let falls = |samples: &[Sample]| referee(Referee::new(2.0, Goal::Last), samples);
        // a lost fight, then the end
        let samples = [on(0), on(0), on(100), on(900), on(300), on(300), off(0)];
        let (events, runs) = falls(&samples);
        assert_eq!(events.last(), Some(&Event::Score(900)));
        assert_eq!((runs[0].score, runs[0].refused), (300, None));
        // a score that is being written, and the 0 of the end of the game, are read once
        let samples = [on(0), on(0), on(900), on(0), on(950), on(0), off(0)];
        assert_eq!(falls(&samples).1[0].score, 950);
        // the first fight was lost
        assert!(falls(&[on(0), on(0), on(900), on(0), on(0)]).1.is_empty());
        // only the game can say that there was a continue
        let continued = Sample {
            continued: true,
            ..on(0)
        };
        let samples = [on(0), on(0), on(900), continued, on(0), on(0)];
        let (_, runs) = falls(&samples);
        assert_eq!(runs[0].refused, Some(Refusal::Continue));
    }

    #[test]
    fn a_wrong_reading_is_not_a_continue() {
        let unread = Sample {
            score: None,
            ..on(0)
        };
        assert_eq!(
            scores(&[
                on(0),
                on(0),
                on(100),
                on(0),
                unread,
                on(200),
                on(0),
                on(300)
            ]),
            [(300, None)]
        );
    }

    #[test]
    fn a_death_does_not_end_the_run() {
        assert_eq!(
            scores(&[on(0), on(0), on(100), off(100), on(100), on(250)]),
            [(250, None)]
        );
        // but points after it make the next fall of the score a continue
        let samples = [
            on(0),
            on(0),
            on(100),
            off(100),
            on(100),
            on(250),
            on(0),
            on(0),
        ];
        assert_eq!(scores(&samples), [(250, Some(Refusal::Continue))]);
    }

    #[test]
    fn a_new_game_started_at_once() {
        let samples = [
            on(0),
            on(0),
            on(100),
            off(100),
            on(0),
            on(0),
            on(5),
            on(40),
            on(60),
        ];
        assert_eq!(scores(&samples), [(100, None), (60, None)]);
    }

    #[test]
    fn wrong_settings() {
        let easy = |score| Sample {
            missing: Some(1),
            ..on(score)
        };
        let (events, runs) = play(&[easy(0), easy(0), easy(10), easy(20)]);
        assert_eq!(
            events,
            [Event::Started, Event::Refused(Refusal::Settings(1))]
        );
        assert_eq!(
            (runs[0].score, runs[0].refused),
            (20, Some(Refusal::Settings(1)))
        );
        // they are only read at the start: many games use this memory again later
        assert_eq!(scores(&[on(0), on(0), on(10), easy(20)]), [(20, None)]);
    }

    #[test]
    fn a_finished_game() {
        let (_, runs) = play(&[
            on(0),
            on(0),
            on(10),
            Sample {
                finished: true,
                ..on(20)
            },
            on(20),
        ]);
        assert!(runs[0].finished);
    }
}
