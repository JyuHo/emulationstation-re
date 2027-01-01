//! What the page of a challenge says: the time or score, the dates, the result of a run and its rank.

use crate::settings_page::{tr, Label};
use crate::ui_texts::{self, Texts, Value};

/// The state of a challenge, as `Challenge::State` in C++: running, coming or over.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum State {
    Running,
    Coming,
    Over,
}

/// As the game shows a score or a time.
pub fn show_score(timed: bool, score: i64) -> Vec<u8> {
    if !timed {
        score.to_string().into_bytes()
    } else {
        format!(
            "{}'{:02}\"{:02}",
            score / 6000,
            score / 100 % 60,
            score % 100
        )
        .into_bytes()
    }
}

/// What is said of the period of a challenge, with the number of days for the texts that take one.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum PeriodText {
    Coming,
    Over,
    NoEnd,
    LastDay,
    DaysLeft,
}

pub fn period_text(state: State, days: i64) -> PeriodText {
    match state {
        State::Coming => PeriodText::Coming,
        State::Over => PeriodText::Over,
        State::Running if days < 0 => PeriodText::NoEnd,
        State::Running if days == 0 => PeriodText::LastDay,
        State::Running => PeriodText::DaysLeft,
    }
}

/// What the page says of a run that has just ended.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SessionText {
    NotReadable,
    NotSaved,
    Score,
    DoesNotCount,
    NoTime,
    NoScore,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct SessionResult {
    pub kind: SessionText,
    pub timed: bool,
    pub score: i64,
}

pub fn session_text(
    readable: bool,
    saved: bool,
    valid: usize,
    runs: usize,
    timed: bool,
    best: i64,
) -> SessionResult {
    let kind = if !readable {
        SessionText::NotReadable
    } else if !saved {
        SessionText::NotSaved
    } else if valid > 0 {
        SessionText::Score
    } else if runs > 0 {
        SessionText::DoesNotCount
    } else if timed {
        SessionText::NoTime
    } else {
        SessionText::NoScore
    };
    SessionResult {
        kind,
        timed,
        score: best,
    }
}

/// The title of the page of a challenge: its name before the course or the stage after a comma.
pub fn title(name: &[u8]) -> &[u8] {
    match name.windows(2).position(|part| part == b", ") {
        Some(comma) => &name[..comma],
        None => name,
    }
}

/// The subtitle of the page: the texts that are not empty, one after the other.
pub fn subtitle<'a>(lines: impl IntoIterator<Item = &'a [u8]>) -> Vec<u8> {
    let mut out = Vec::new();
    for line in lines {
        if line.is_empty() {
            continue;
        }
        if !out.is_empty() {
            out.push(b'\n');
        }
        out.extend_from_slice(line);
    }
    out
}

pub fn play_description(timed: bool) -> Label {
    if timed {
        tr("Without save states, cheats or rewind.")
    } else {
        tr("One credit, without save states, cheats or rewind.")
    }
}

pub fn missing_game_description(system_name: &[u8], first_game: &[u8]) -> Vec<u8> {
    [system_name, b": ", first_game].concat()
}

/// The scores sent to the game: those of the ranking, or else the best run of the player.
pub fn launch_scores(ranking: &[i64], best: Option<i64>) -> Vec<i64> {
    if !ranking.is_empty() {
        ranking.to_vec()
    } else {
        best.into_iter().collect()
    }
}

pub mod run_suffix {
    pub const FINISHED: u8 = 1;
    pub const CONTINUED: u8 = 2;
    pub const WRONG_SETTINGS: u8 = 4;
    pub const SENT: u8 = 8;
}

/// The pieces of the description of a run, in their order.
pub fn run_suffixes(finished: bool, refused: &[u8], sent: bool) -> u8 {
    let mut flags = 0;
    if finished {
        flags |= run_suffix::FINISHED;
    }
    if refused == b"continue" {
        flags |= run_suffix::CONTINUED;
    } else if !refused.is_empty() {
        flags |= run_suffix::WRONG_SETTINGS;
    } else if sent {
        flags |= run_suffix::SENT;
    }
    flags
}

/// The rank of a score: the ties share the place of the first one, unless the server is the official one.
pub fn rank(
    previous_rank: i64,
    index: usize,
    score: i64,
    previous_score: Option<i64>,
    is_official: bool,
) -> i64 {
    if is_official || previous_score.is_none_or(|previous| previous != score) {
        index as i64 + 1
    } else {
        previous_rank
    }
}

pub fn shown_runs(count: usize) -> usize {
    count.min(10)
}

pub fn shown_scores(count: usize) -> usize {
    count.min(100)
}

/// The text of [`period_text`], with its days. A plural is chosen by the host with the number of days.
pub fn period_message(state: State, days: i64, texts: &mut impl Texts) -> Vec<u8> {
    let count = days as i32;
    match period_text(state, days) {
        PeriodText::Coming => {
            let template = texts.plural(ui_texts::Plural::StartsInDays, count);
            ui_texts::format_template(&template, &[Value::Int(count)])
        }
        PeriodText::Over => texts.label(tr("Over")),
        PeriodText::NoEnd => texts.label(tr("No end date")),
        PeriodText::LastDay => texts.label(tr("Last day")),
        PeriodText::DaysLeft => {
            let template = texts.plural(ui_texts::Plural::DaysLeft, count);
            ui_texts::format_template(&template, &[Value::Int(count)])
        }
    }
}

/// The text of [`session_text`]: what the game says once it has ended.
pub fn session_message(
    readable: bool,
    saved: bool,
    valid: usize,
    runs: usize,
    timed: bool,
    best: i64,
    texts: &mut impl Texts,
) -> Vec<u8> {
    let result = session_text(readable, saved, valid, runs, timed, best);
    match result.kind {
        SessionText::NotReadable => texts.label(tr(
            "The score could not be read: the core does not give the memory of this game.",
        )),
        SessionText::NotSaved => {
            texts.label(tr("Your score could not be saved: check the free space."))
        }
        SessionText::Score => {
            let template = texts.label(if result.timed {
                tr("Your time: %s")
            } else {
                tr("Your score: %s")
            });
            let score = show_score(result.timed, result.score);
            ui_texts::format_template(&template, &[Value::Text(&score)])
        }
        SessionText::DoesNotCount => texts.label(tr(
            "This game does not count: it was continued, or its settings were not the right ones.",
        )),
        SessionText::NoTime => texts.label(tr("No time: only a finished race counts.")),
        SessionText::NoScore => texts.label(tr("No score this time.")),
    }
}

/// The description of a run: when and how long, then why it does or does not count.
pub fn run_message(
    time: &[u8],
    seconds: &[u8],
    finished: bool,
    refused: &[u8],
    sent: bool,
    texts: &mut impl Texts,
) -> Vec<u8> {
    let suffixes = run_suffixes(finished, refused, sent);
    let mut details = Vec::with_capacity(time.len() + seconds.len() + 32);
    details.extend_from_slice(time);
    details.extend_from_slice(b" - ");
    details.extend_from_slice(seconds);
    if suffixes & run_suffix::FINISHED != 0 {
        details.extend_from_slice(b" - ");
        details.extend(texts.label(tr("Game finished")));
    }
    if suffixes & run_suffix::CONTINUED != 0 {
        details.extend_from_slice(b" - ");
        details.extend(texts.label(tr("Does not count: continued")));
    } else if suffixes & run_suffix::WRONG_SETTINGS != 0 {
        details.extend_from_slice(b" - ");
        details.extend(texts.label(tr("Does not count: wrong settings")));
    } else if suffixes & run_suffix::SENT != 0 {
        details.extend_from_slice(b" - ");
        details.extend(texts.label(tr("Sent")));
    }
    details
}

/// The label of a score in the ranking: its place and the name of the player.
pub fn rank_label(rank: i64, player: &[u8]) -> Vec<u8> {
    let mut label = rank.to_string().into_bytes();
    label.extend_from_slice(b". ");
    label.extend_from_slice(player);
    label
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ui_texts::Plural;

    struct Fake {
        plural: Vec<(Plural, i32)>,
    }

    impl Fake {
        fn new() -> Self {
            Self { plural: Vec::new() }
        }
    }

    impl Texts for Fake {
        fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
            if is_translated {
                [b"<", text, b">"].concat()
            } else {
                text.to_vec()
            }
        }

        fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8> {
            self.plural.push((plural, count));
            match plural {
                Plural::StartsInDays => format!("dans %i jours ({count})").into_bytes(),
                Plural::DaysLeft => format!("%i jours restants ({count})").into_bytes(),
                _ => b"other %i".to_vec(),
            }
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            text.to_vec()
        }
    }

    #[test]
    fn the_messages_of_a_challenge() {
        let mut fake = Fake::new();
        assert_eq!(
            period_message(State::Coming, 3, &mut fake),
            b"dans 3 jours (3)"
        );
        assert_eq!(period_message(State::Over, 0, &mut fake), b"<Over>");
        assert_eq!(
            period_message(State::Running, -1, &mut fake),
            b"<No end date>"
        );
        assert_eq!(period_message(State::Running, 0, &mut fake), b"<Last day>");
        assert_eq!(
            period_message(State::Running, 4, &mut fake),
            "4 jours restants (4)".as_bytes()
        );
        assert_eq!(
            fake.plural,
            [(Plural::StartsInDays, 3), (Plural::DaysLeft, 4)]
        );

        let mut fake = Fake::new();
        assert_eq!(
            session_message(false, true, 0, 0, true, 0, &mut fake),
            b"<The score could not be read: the core does not give the memory of this game.>"
        );
        assert_eq!(
            session_message(true, false, 0, 0, true, 0, &mut fake),
            b"<Your score could not be saved: check the free space.>"
        );
        assert_eq!(
            session_message(true, true, 1, 1, true, 12345, &mut fake),
            b"<Your time: 2'03\"45>"
        );
        assert_eq!(
            session_message(true, true, 1, 1, false, 42, &mut fake),
            b"<Your score: 42>"
        );
        assert_eq!(
            session_message(true, true, 0, 1, true, 0, &mut fake),
            b"<This game does not count: it was continued, or its settings were not the right ones.>"
        );
        assert_eq!(
            session_message(true, true, 0, 0, true, 0, &mut fake),
            b"<No time: only a finished race counts.>"
        );
        assert_eq!(
            session_message(true, true, 0, 0, false, 0, &mut fake),
            b"<No score this time.>"
        );

        let run = |finished, refused: &[u8], sent| {
            run_message(
                b"01/02 10:00",
                b"2 mn",
                finished,
                refused,
                sent,
                &mut Fake::new(),
            )
        };
        assert_eq!(run(false, b"", false), b"01/02 10:00 - 2 mn");
        assert_eq!(
            run(true, b"", false),
            b"01/02 10:00 - 2 mn - <Game finished>"
        );
        assert_eq!(
            run(true, b"continue", true),
            b"01/02 10:00 - 2 mn - <Game finished> - <Does not count: continued>"
        );
        assert_eq!(
            run(false, b"settings", false),
            b"01/02 10:00 - 2 mn - <Does not count: wrong settings>"
        );
        assert_eq!(run(false, b"", true), b"01/02 10:00 - 2 mn - <Sent>");
        assert_eq!(rank_label(3, b"ann"), b"3. ann");
        assert_eq!(rank_label(-1, b"\xff"), b"-1. \xff");
    }

    #[test]
    fn scores_and_times_as_the_game_shows_them() {
        assert_eq!(show_score(false, 12345), b"12345");
        assert_eq!(show_score(false, -3), b"-3");
        assert_eq!(show_score(true, 0), b"0'00\"00");
        assert_eq!(show_score(true, 12345), b"2'03\"45");
        assert_eq!(show_score(true, 6000), b"1'00\"00");
        assert_eq!(show_score(true, 5999), b"0'59\"99");
    }

    #[test]
    fn the_period_of_a_challenge() {
        assert_eq!(period_text(State::Coming, 3), PeriodText::Coming);
        assert_eq!(period_text(State::Over, -1), PeriodText::Over);
        assert_eq!(period_text(State::Running, -1), PeriodText::NoEnd);
        assert_eq!(period_text(State::Running, 0), PeriodText::LastDay);
        assert_eq!(period_text(State::Running, 4), PeriodText::DaysLeft);
    }

    #[test]
    fn what_a_run_says() {
        let result = session_text(false, true, 1, 1, true, 10);
        assert_eq!(result.kind, SessionText::NotReadable);
        assert_eq!(
            session_text(true, false, 1, 1, true, 10).kind,
            SessionText::NotSaved
        );
        let score = session_text(true, true, 1, 2, true, 123);
        assert_eq!(
            score,
            SessionResult {
                kind: SessionText::Score,
                timed: true,
                score: 123
            }
        );
        assert_eq!(
            session_text(true, true, 0, 2, true, 0).kind,
            SessionText::DoesNotCount
        );
        assert_eq!(
            session_text(true, true, 0, 0, true, 0).kind,
            SessionText::NoTime
        );
        assert_eq!(
            session_text(true, true, 0, 0, false, 0).kind,
            SessionText::NoScore
        );
    }

    #[test]
    fn the_texts_of_the_page() {
        assert_eq!(title(b"F-Zero, Big Blue"), b"F-Zero");
        assert_eq!(title(b"Tap, with a comma, twice"), b"Tap");
        assert_eq!(title(b"No course"), b"No course");
        assert_eq!(title(b""), b"");
        assert_eq!(
            subtitle([b"news".as_slice(), b"", b"rules", b"notes"]),
            b"news\nrules\nnotes"
        );
        assert_eq!(subtitle([b"".as_slice(), b""]), b"");
        assert_eq!(
            play_description(true),
            tr("Without save states, cheats or rewind.")
        );
        assert_eq!(
            play_description(false),
            tr("One credit, without save states, cheats or rewind.")
        );
        assert_eq!(
            missing_game_description(b"Arcade", b"kof98"),
            b"Arcade: kof98"
        );
        assert_eq!(launch_scores(&[3, 1], Some(9)), [3, 1]);
        assert_eq!(launch_scores(&[], Some(9)), [9]);
        assert!(launch_scores(&[], None).is_empty());
    }

    #[test]
    fn the_pieces_of_a_run_and_its_rank() {
        assert_eq!(run_suffixes(false, b"", false), 0);
        assert_eq!(run_suffixes(true, b"", false), run_suffix::FINISHED);
        assert_eq!(
            run_suffixes(true, b"continue", true),
            run_suffix::FINISHED | run_suffix::CONTINUED
        );
        assert_eq!(
            run_suffixes(false, b"settings", true),
            run_suffix::WRONG_SETTINGS
        );
        assert_eq!(run_suffixes(false, b"", true), run_suffix::SENT);
        assert_eq!(
            run_suffixes(true, b"settings", false),
            run_suffix::FINISHED | run_suffix::WRONG_SETTINGS
        );
        assert_eq!(rank(0, 0, 5, None, false), 1);
        assert_eq!(rank(1, 1, 5, Some(5), false), 1);
        assert_eq!(rank(1, 2, 4, Some(5), false), 3);
        assert_eq!(rank(1, 1, 5, Some(5), true), 2);
        assert_eq!((shown_runs(3), shown_runs(40)), (3, 10));
        assert_eq!((shown_scores(3), shown_scores(400)), (3, 100));
    }
}
