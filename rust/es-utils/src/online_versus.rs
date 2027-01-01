//! The pages of Versus, of an opponent who asks to play, of the ranking and of the challenges.

use crate::settings_page::{tr, Label};
use crate::ui_texts::{self, Plural, Texts, Value};
use std::cmp::Ordering;

/// The names of the actions of the page of the games.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum VersusActionKind {
    WhatIsMissing,
    QuickMatch,
    StopWaiting,
    WaitInBackground,
    PlayWithFriend,
    JoinWithCode,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct VersusActionInfo {
    pub kind: VersusActionKind,
    pub name: Label,
    pub details: Label,
}

fn action(kind: VersusActionKind, name: Label, details: Label) -> VersusActionInfo {
    VersusActionInfo {
        kind,
        name,
        details,
    }
}

/// The actions that the player can do with the chosen game, or only join a friend.
pub fn versus_actions(
    has_game: bool,
    files_right: bool,
    files_different: bool,
    is_waiting: bool,
) -> Vec<VersusActionInfo> {
    let mut list = Vec::new();
    if has_game {
        if files_right {
            list.push(action(
                VersusActionKind::QuickMatch,
                tr("QUICK MATCH"),
                tr("A player with a good connection to you"),
            ));
            if is_waiting {
                list.push(action(
                    VersusActionKind::StopWaiting,
                    tr("STOP WAITING"),
                    tr("ES looks for a player in the background."),
                ));
            } else {
                list.push(action(
                    VersusActionKind::WaitInBackground,
                    tr("WAIT IN THE BACKGROUND"),
                    tr("ES tells you when there is a player."),
                ));
            }
        } else {
            list.push(action(
                VersusActionKind::WhatIsMissing,
                tr("WHAT IS MISSING?"),
                tr("What to do to play this game"),
            ));
        }
        if files_right || files_different {
            list.push(action(
                VersusActionKind::PlayWithFriend,
                tr("PLAY WITH A FRIEND"),
                tr("Gives you a code to share"),
            ));
        }
    }
    list.push(action(
        VersusActionKind::JoinWithCode,
        tr("JOIN WITH A CODE"),
        tr("Your friend gave you one"),
    ));
    list
}

/// The order of the games, those that can be played first, keeping the order of the others.
pub fn versus_order(can_play: &[u8]) -> Vec<usize> {
    let ready = (0..can_play.len()).filter(|place| can_play[*place] != 0);
    let others = (0..can_play.len()).filter(|place| can_play[*place] == 0);
    ready.chain(others).collect()
}

/// The first game shown in the grid of the chosen game.
pub fn versus_first(game: usize) -> usize {
    let row = game / 3;
    if row >= 2 {
        (row - 1) * 3
    } else {
        0
    }
}

/// What is said of a game under its name: what it lacks, or how many players wait.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum VersusStateKind {
    Files,
    Waiting,
    Nobody,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct VersusState {
    pub kind: VersusStateKind,
    pub count: i32,
}

pub fn versus_state(files_right: bool, waiting_count: i32) -> VersusState {
    if !files_right {
        VersusState {
            kind: VersusStateKind::Files,
            count: 0,
        }
    } else if waiting_count > 0 {
        VersusState {
            kind: VersusStateKind::Waiting,
            count: waiting_count,
        }
    } else {
        VersusState {
            kind: VersusStateKind::Nobody,
            count: 0,
        }
    }
}

pub fn versus_nobody() -> Label {
    tr("Nobody is waiting")
}

/// The name of the archive a game needs, when the player does not have it.
pub fn versus_file_name(cartridge: &[u8], first_game: &[u8]) -> Vec<u8> {
    if cartridge.is_empty() {
        [first_game, b".zip"].concat()
    } else {
        cartridge.to_vec()
    }
}

/// Where the cursor of the page of the games is.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct VersusCursor {
    pub game: usize,
    pub action: usize,
    pub in_actions: bool,
}

const VERSUS_COLUMNS: i32 = 3;

pub fn versus_move(
    mut cursor: VersusCursor,
    x: i32,
    y: i32,
    game_count: usize,
    action_count: usize,
) -> VersusCursor {
    let last = game_count as i32 - 1;
    let place = cursor.game as i32;
    if cursor.in_actions {
        if action_count > 0 {
            cursor.action = (cursor.action as i32 + y).clamp(0, action_count as i32 - 1) as usize;
        }
        cursor.in_actions = x >= 0 || game_count == 0;
    } else if x > 0 && (place % VERSUS_COLUMNS == VERSUS_COLUMNS - 1 || place == last) {
        cursor.in_actions = true;
        cursor.action = 0;
    } else {
        let next = place + x + y * VERSUS_COLUMNS;
        let leaves = (x < 0 && place % VERSUS_COLUMNS == 0) || next < 0 || next > last;
        if !leaves {
            cursor.game = next as usize;
        }
    }
    cursor
}

/// What accepting did: enter the actions, or run one.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct VersusChoose {
    pub action: usize,
    pub in_actions: bool,
    pub run: bool,
}

pub fn versus_choose(cursor: VersusCursor, action_count: usize) -> VersusChoose {
    if !cursor.in_actions {
        return VersusChoose {
            action: 0,
            in_actions: true,
            run: false,
        };
    }
    let last = action_count.saturating_sub(1);
    VersusChoose {
        action: cursor.action.min(last),
        in_actions: true,
        run: true,
    }
}

/// True when going back closes the page, instead of leaving the actions.
pub fn versus_back_closes(in_actions: bool, game_count: usize) -> bool {
    !(in_actions && game_count > 0)
}

/// The length in pixels of the bar of the time left to answer.
pub fn opponent_bar_width(left: i32, patience: i32) -> f32 {
    480.0 * left as f32 / patience as f32
}

/// An opponent asks to play: the time, the connection and the choice.
pub const OPPONENT_PATIENCE: i32 = 25000;

pub fn opponent_time(time: i32, delta: i32) -> i32 {
    time.saturating_add(delta).min(OPPONENT_PATIENCE)
}

pub fn opponent_left(time: i32) -> i32 {
    OPPONENT_PATIENCE - time
}

pub fn opponent_seconds(left: i32) -> i32 {
    (left + 999) / 1000
}

pub fn opponent_will_play(will_play: bool, x: i32) -> bool {
    if x != 0 {
        x < 0
    } else {
        will_play
    }
}

/// True when the player accepts, false when they refuse.
pub fn opponent_accepts(will_play: bool) -> bool {
    will_play
}

pub fn opponent_connection(ping: i32) -> Label {
    if ping <= 40 {
        tr("very good connection")
    } else if ping <= 80 {
        tr("good connection")
    } else {
        tr("average connection")
    }
}

pub fn opponent_title(is_coop: bool) -> Label {
    if is_coop {
        tr("NEW TEAMMATE")
    } else {
        tr("NEW CHALLENGER")
    }
}

/// The state of the ranking page, as the C++ enum `VersusRanking::State`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RankingState {
    Asking,
    Ready,
    Failed,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct RankingMove {
    pub game: usize,
    pub first: usize,
    pub changed_game: bool,
}

pub fn ranking_move(
    game: usize,
    mut first: usize,
    x: i32,
    y: i32,
    game_count: usize,
    player_count: usize,
) -> RankingMove {
    let mut game = game;
    let mut changed_game = false;
    if x != 0 && game_count > 1 {
        let step = if x > 0 { 1 } else { game_count - 1 };
        game = (game + step) % game_count;
        first = 0;
        changed_game = true;
    } else if y > 0 && first + 1 < player_count {
        first += 1;
    } else if y < 0 && first > 0 {
        first -= 1;
    }
    RankingMove {
        game,
        first,
        changed_game,
    }
}

/// The first line of the ranking shown, so the last one is the chosen game.
pub fn ranking_first(player_count: usize, requested: usize) -> usize {
    requested.min(player_count.saturating_sub(8))
}

pub fn ranking_empty(state: RankingState) -> Label {
    match state {
        RankingState::Ready => tr("Nobody has a place yet: ten matches are needed."),
        RankingState::Asking => tr("PLEASE WAIT"),
        RankingState::Failed => tr("The server does not answer"),
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RankingOwn {
    Known,
    Unplayed,
    Nothing,
}

pub fn ranking_own(known: bool, state: RankingState) -> RankingOwn {
    if known {
        RankingOwn::Known
    } else if state == RankingState::Ready {
        RankingOwn::Unplayed
    } else {
        RankingOwn::Nothing
    }
}

pub fn ranking_unplayed() -> Label {
    tr("You did not play this game for the ranking yet.")
}

pub fn ranking_rules() -> Label {
    tr("Only quick matches count, between two players who have a profile and do not share the same connection. Leaving after a round loses the match.")
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RankingFormat {
    Place,
    MatchBeforeOne,
    MatchBeforeMany,
    Points,
    Results,
}

pub fn ranking_format(format: RankingFormat) -> Label {
    match format {
        RankingFormat::Place => tr("PLACE %i"),
        RankingFormat::MatchBeforeOne => tr("%i match before a place"),
        RankingFormat::MatchBeforeMany => tr("%i matches before a place"),
        RankingFormat::Points => tr("%i points"),
        RankingFormat::Results => tr("%i won, %i lost"),
    }
}

pub fn ranking_color(color: usize, color_count: usize) -> usize {
    color.min(color_count.saturating_sub(1))
}

/// The kinds of rows of a challenge: the runs of the player, or the ranking of a server.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ChallengeTable {
    Runs,
    Official,
    Server,
}

pub fn challenge_table(
    is_ranked: bool,
    is_official: bool,
    error_empty: bool,
    has_scores: bool,
    runs_empty: bool,
) -> ChallengeTable {
    let is_ranking = is_ranked && (error_empty || has_scores || runs_empty);
    if !is_ranking {
        ChallengeTable::Runs
    } else if is_official {
        ChallengeTable::Official
    } else {
        ChallengeTable::Server
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ChallengeRow {
    pub rank: Vec<u8>,
    pub name: Vec<u8>,
    pub score: Vec<u8>,
    pub is_player: bool,
}

/// The lines of the runs of the player that count.
pub fn challenge_runs<'a>(
    runs: impl IntoIterator<Item = (&'a [u8], &'a [u8], bool)>,
) -> Vec<ChallengeRow> {
    let mut rows = Vec::new();
    for (time, score, counts) in runs {
        if !counts {
            continue;
        }
        rows.push(ChallengeRow {
            rank: (rows.len() + 1).to_string().into_bytes(),
            name: time.to_vec(),
            score: score.to_vec(),
            is_player: false,
        });
    }
    rows
}

/// The lines of the ranking of the server of the player, where the same score has the same rank.
/// Gives the rows and the rank of the player, or nothing when they are not in the ranking.
pub fn challenge_server_ranking<'a>(
    scores: impl IntoIterator<Item = (&'a [u8], i64, &'a [u8])>,
    player: &[u8],
) -> (Vec<ChallengeRow>, Vec<u8>) {
    let scores: Vec<_> = scores.into_iter().collect();
    let mut rows = Vec::new();
    let mut own_rank = Vec::new();
    let mut rank = 0usize;
    for (index, (name, score, shown)) in scores.iter().enumerate() {
        if index == 0 || *score != scores[index - 1].1 {
            rank = index + 1;
        }
        let is_player = !player.is_empty() && *name == player;
        if is_player && own_rank.is_empty() {
            own_rank = rank.to_string().into_bytes();
        }
        rows.push(ChallengeRow {
            rank: rank.to_string().into_bytes(),
            name: name.to_vec(),
            score: shown.to_vec(),
            is_player,
        });
    }
    (rows, own_rank)
}

/// The lines of the ranking of ES-ONLINE. The place of the player is always there, even after
/// the lines of the server.
pub fn challenge_official_ranking<'a>(
    scores: impl IntoIterator<Item = (&'a [u8], &'a [u8])>,
    own_place: u32,
    own_shown: &[u8],
    profile: Option<&[u8]>,
) -> (Vec<ChallengeRow>, Vec<u8>) {
    let scores: Vec<_> = scores.into_iter().collect();
    let rank = if own_place > 0 {
        own_place.to_string().into_bytes()
    } else {
        Vec::new()
    };
    let mut rows: Vec<ChallengeRow> = scores
        .iter()
        .enumerate()
        .map(|(index, (name, shown))| {
            let place = index + 1;
            ChallengeRow {
                rank: place.to_string().into_bytes(),
                name: name.to_vec(),
                score: shown.to_vec(),
                is_player: place as u32 == own_place,
            }
        })
        .collect();
    if own_place as usize > rows.len() {
        if let Some(name) = profile {
            rows.push(ChallengeRow {
                rank: rank.clone(),
                name: name.to_vec(),
                score: own_shown.to_vec(),
                is_player: true,
            });
        }
    }
    (rows, rank)
}

/// The lines shown in the list: the first six, with the line of the player last when they are further.
pub fn challenge_visible(is_player: &[bool]) -> Vec<usize> {
    const MOST: usize = 6;
    let place = is_player.iter().position(|is_player| *is_player);
    let first = place.unwrap_or(is_player.len());
    (0..MOST.min(is_player.len()))
        .map(|index| {
            if index == MOST - 1 && first < is_player.len() && first > index {
                first
            } else {
                index
            }
        })
        .collect()
}

/// The next challenge of the filter, or nothing when there is only one.
pub fn challenge_move(cursor: usize, x: i32, y: i32, shown: &[usize]) -> Option<usize> {
    let count = shown.len();
    if count <= 1 {
        return None;
    }
    let place = shown
        .iter()
        .position(|challenge| *challenge == cursor)
        .unwrap_or(count);
    let next = (place as i64 + i64::from(x) + i64::from(y) + count as i64).rem_euclid(count as i64)
        as usize;
    Some(shown[next])
}

pub fn challenge_has_score(runs_count: usize, first_counts: bool) -> bool {
    runs_count > 0 && first_counts
}

pub fn challenge_should_sync(is_ranked: bool, already_ranked: bool) -> bool {
    is_ranked && !already_ranked
}

/// What a match says when it ends.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ScoreOutcome {
    None,
    Win,
    Lose,
    Draw,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ScoreInfo {
    pub outcome: ScoreOutcome,
    pub played: bool,
    pub show_draws: bool,
}

pub fn versus_score(won: u32, lost: u32, drawn: u32) -> ScoreInfo {
    let total = u64::from(won) + u64::from(lost) + u64::from(drawn);
    if total == 0 {
        return ScoreInfo {
            outcome: ScoreOutcome::None,
            played: false,
            show_draws: false,
        };
    }
    let outcome = match won.cmp(&lost) {
        Ordering::Greater => ScoreOutcome::Win,
        Ordering::Less => ScoreOutcome::Lose,
        Ordering::Equal => ScoreOutcome::Draw,
    };
    ScoreInfo {
        outcome,
        played: true,
        show_draws: drawn > 0,
    }
}

pub fn versus_score_text(outcome: ScoreOutcome) -> Label {
    match outcome {
        ScoreOutcome::None => tr("No match was played until its end."),
        ScoreOutcome::Win => tr("YOU WIN!"),
        ScoreOutcome::Lose => tr("YOU LOSE"),
        ScoreOutcome::Draw => tr("DRAW"),
    }
}

/// How many players wait, with the plural chosen by gettext; nothing when nobody waits.
pub fn waiting_message(count: i32, texts: &mut impl Texts) -> Vec<u8> {
    if count <= 0 {
        return Vec::new();
    }
    let template = texts.plural(Plural::PlayersWaiting, count);
    ui_texts::format_template(&template, &[Value::Int(count)])
}

/// The ping of an opponent and how good its connection is.
pub fn opponent_ping_message(ping: i32, connection: &[u8]) -> Vec<u8> {
    let mut text = ping.to_string().into_bytes();
    text.extend_from_slice(b" ms, ");
    text.extend_from_slice(connection);
    text
}

/// How many seconds an opponent has left to answer.
pub fn opponent_seconds_message(seconds: i32, texts: &mut impl Texts) -> Vec<u8> {
    let template = texts.plural(Plural::SecondsToAnswer, seconds);
    ui_texts::format_template(&template, &[Value::Int(seconds)])
}

/// A line of the results of a challenge. The label and the value are shown side by side.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ChallengeResultRow {
    pub label: Vec<u8>,
    pub value: Vec<u8>,
}

/// The results of a challenge: the best score or time, the rank and the number of games.
pub fn challenge_result_rows(
    timed: bool,
    runs_count: usize,
    first_counts: bool,
    first_score: i64,
    rank: &[u8],
    texts: &mut impl Texts,
) -> Vec<ChallengeResultRow> {
    let has_score = challenge_has_score(runs_count, first_counts);
    let best = if has_score {
        crate::challenge_page::show_score(timed, first_score)
    } else {
        b"-".to_vec()
    };
    let rank = if rank.is_empty() {
        b"-".to_vec()
    } else {
        rank.to_vec()
    };
    vec![
        ChallengeResultRow {
            label: texts.label(if timed {
                tr("My best time")
            } else {
                tr("My best score")
            }),
            value: best,
        },
        ChallengeResultRow {
            label: texts.label(tr("My rank")),
            value: rank,
        },
        ChallengeResultRow {
            label: texts.label(tr("My games")),
            value: runs_count.to_string().into_bytes(),
        },
    ]
}

/// What the box of the end of a match says after its outcome.
pub fn versus_score_message(
    outcome: &[u8],
    won: u32,
    lost: u32,
    drawn: u32,
    texts: &mut impl Texts,
) -> Vec<u8> {
    let info = versus_score(won, lost, drawn);
    let mut text = outcome.to_vec();
    if info.played {
        text.extend_from_slice(b"\n\n");
        let template = texts.label(tr("Matches won: %i"));
        text.extend(ui_texts::format_template(
            &template,
            &[Value::Int(won as i32)],
        ));
        text.push(b'\n');
        let template = texts.label(tr("Matches lost: %i"));
        text.extend(ui_texts::format_template(
            &template,
            &[Value::Int(lost as i32)],
        ));
        if info.show_draws {
            text.push(b'\n');
            let template = texts.label(tr("Draws: %i"));
            text.extend(ui_texts::format_template(
                &template,
                &[Value::Int(drawn as i32)],
            ));
        }
    }
    text
}

/// The results of a player in the ranking, filled into its translated pattern.
pub fn ranking_results_message(won: u32, lost: u32, texts: &mut impl Texts) -> Vec<u8> {
    let template = texts.label(ranking_format(RankingFormat::Results));
    ui_texts::format_template(
        &template,
        &[Value::Int(won as i32), Value::Int(lost as i32)],
    )
}

/// The place of the player in the ranking, or how many matches are missing for one.
pub fn ranking_place_message(place: u32, missing: u32, texts: &mut impl Texts) -> Vec<u8> {
    if place > 0 {
        let template = texts.label(ranking_format(RankingFormat::Place));
        ui_texts::format_template(&template, &[Value::Int(place as i32)])
    } else {
        let format = crate::online_pages::ranking_place_format(i64::from(missing));
        let template = texts.label(ranking_format(format));
        ui_texts::format_template(&template, &[Value::Int(missing as i32)])
    }
}

/// The points of the player in the ranking, filled into its translated pattern.
pub fn ranking_points_message(rating: i32, texts: &mut impl Texts) -> Vec<u8> {
    let template = texts.label(ranking_format(RankingFormat::Points));
    ui_texts::format_template(&template, &[Value::Int(rating)])
}

/// After a filter of genres, the same game stays chosen when it is shown, else the first one.
pub fn versus_filtered_position(shown: &[usize], before: Option<usize>) -> usize {
    before
        .and_then(|before| shown.iter().position(|place| *place == before))
        .unwrap_or(0)
}

/// The ranking is only for a duel with at least one game.
pub fn versus_ranking_available(is_coop: bool, game_count: usize) -> bool {
    !is_coop && game_count > 0
}

/// The page of a host only asks where the friend is for a core of RetroArch: Flycast goes through the server.
pub fn host_needs_network_choice(is_flycast: bool) -> bool {
    !is_flycast
}

/// Whether the host waits for the friend on the server, or starts the game at once on the same network.
pub fn host_waits(is_flycast: bool, on_internet: bool) -> bool {
    is_flycast || on_internet
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SearchOutcome {
    None,
    Play,
    Error,
    Refused,
}

pub fn search_outcome(has_match: bool, has_error: bool, is_refused: bool) -> SearchOutcome {
    if has_match {
        SearchOutcome::Play
    } else if has_error {
        SearchOutcome::Error
    } else if is_refused {
        SearchOutcome::Refused
    } else {
        SearchOutcome::None
    }
}

/// Back cancels the search while it is held down.
pub fn search_cancels(is_back: bool, is_down: bool) -> bool {
    is_back && is_down
}

/// The remote search tells that there is no match when the server gives neither a match nor an error.
pub fn join_needs_no_match_error(has_match: bool, has_error: bool) -> bool {
    !has_match && !has_error
}

pub fn join_asks_question(question: &[u8]) -> bool {
    !question.is_empty()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_actions_of_a_game() {
        let kinds = |actions: Vec<VersusActionInfo>| {
            actions
                .into_iter()
                .map(|action| action.kind)
                .collect::<Vec<_>>()
        };
        assert_eq!(
            kinds(versus_actions(false, false, false, false)),
            [VersusActionKind::JoinWithCode]
        );
        assert_eq!(
            kinds(versus_actions(true, true, false, false)),
            [
                VersusActionKind::QuickMatch,
                VersusActionKind::WaitInBackground,
                VersusActionKind::PlayWithFriend,
                VersusActionKind::JoinWithCode
            ]
        );
        assert_eq!(
            kinds(versus_actions(true, true, true, true)),
            [
                VersusActionKind::QuickMatch,
                VersusActionKind::StopWaiting,
                VersusActionKind::PlayWithFriend,
                VersusActionKind::JoinWithCode
            ]
        );
        assert_eq!(
            kinds(versus_actions(true, false, true, false)),
            [
                VersusActionKind::WhatIsMissing,
                VersusActionKind::PlayWithFriend,
                VersusActionKind::JoinWithCode
            ]
        );
        assert_eq!(
            kinds(versus_actions(true, false, false, true)),
            [
                VersusActionKind::WhatIsMissing,
                VersusActionKind::JoinWithCode
            ]
        );
    }

    #[test]
    fn the_cursor_of_the_games() {
        assert_eq!(versus_order(&[0, 1, 0, 1]), [1, 3, 0, 2]);
        assert_eq!(versus_first(0), 0);
        assert_eq!(versus_first(5), 0);
        assert_eq!(versus_first(6), 3);
        assert_eq!(versus_first(9), 6);
        assert_eq!(versus_file_name(b"", b"game"), b"game.zip");
        assert_eq!(versus_file_name(b"cart", b"game"), b"cart");
        assert_eq!(versus_nobody(), tr("Nobody is waiting"));

        let start = VersusCursor::default();
        let moved = versus_move(start, 1, 0, 5, 4);
        assert_eq!(moved.game, 1);
        let moved = versus_move(moved, 0, 1, 5, 4);
        assert_eq!(moved.game, 4);
        let moved = versus_move(moved, 1, 0, 5, 4);
        assert!(moved.in_actions && moved.action == 0);
        assert!(!versus_choose(VersusCursor::default(), 4).run);
        let moved = versus_move(moved, 0, 1, 5, 4);
        assert_eq!(moved.action, 1);
        let moved = versus_move(moved, -1, 0, 5, 4);
        assert!(!moved.in_actions);
        let moved = versus_move(moved, 1, 0, 5, 4);
        assert!(moved.in_actions); // game 4 is the last: right enters actions
        assert!(versus_choose(start, 4).in_actions);
        assert!(!versus_choose(start, 4).run);
        let choose = versus_choose(moved, 4);
        assert!(choose.run && choose.action == 0);
        assert!(!versus_back_closes(true, 2));
        assert!(versus_back_closes(true, 0));
        assert!(versus_back_closes(false, 2));
    }

    #[test]
    fn the_question_of_an_opponent() {
        assert_eq!(opponent_time(0, 1000), 1000);
        assert_eq!(opponent_time(24000, 5000), OPPONENT_PATIENCE);
        assert_eq!(opponent_left(24000), 1000);
        assert_eq!(opponent_seconds(1000), 1);
        assert_eq!(opponent_seconds(1), 1);
        assert_eq!(opponent_seconds(0), 0);
        assert_eq!(opponent_seconds(2000), 2);
        assert!(opponent_will_play(true, 0));
        assert!(!opponent_will_play(true, 1));
        assert!(opponent_will_play(false, -1));
        assert!(opponent_accepts(true) && !opponent_accepts(false));
        assert_eq!(opponent_connection(40), tr("very good connection"));
        assert_eq!(opponent_connection(80), tr("good connection"));
        assert_eq!(opponent_connection(81), tr("average connection"));
        assert_eq!(opponent_title(true), tr("NEW TEAMMATE"));
        assert_eq!(opponent_title(false), tr("NEW CHALLENGER"));
    }

    #[test]
    fn the_ranking_moves() {
        assert_eq!(
            ranking_move(0, 3, -1, 0, 5, 20),
            RankingMove {
                game: 4,
                first: 0,
                changed_game: true
            }
        );
        assert_eq!(
            ranking_move(2, 0, 1, 0, 1, 20),
            RankingMove {
                game: 2,
                first: 0,
                changed_game: false
            }
        );
        assert_eq!(ranking_move(2, 0, 0, 1, 5, 20).first, 1);
        assert_eq!(ranking_move(2, 0, 0, -1, 5, 20).first, 0);
        assert_eq!(ranking_move(2, 0, 0, 1, 5, 0).first, 0);
        assert_eq!(ranking_first(20, 0), 0);
        assert_eq!(ranking_first(20, 12), 12);
        assert_eq!(ranking_first(8, 12), 0);
        assert_eq!(ranking_first(5, 12), 0);
        assert_eq!(
            ranking_empty(RankingState::Ready),
            tr("Nobody has a place yet: ten matches are needed.")
        );
        assert_eq!(ranking_empty(RankingState::Asking), tr("PLEASE WAIT"));
        assert_eq!(
            ranking_empty(RankingState::Failed),
            tr("The server does not answer")
        );
        assert_eq!(ranking_own(true, RankingState::Asking), RankingOwn::Known);
        assert_eq!(
            ranking_own(false, RankingState::Ready),
            RankingOwn::Unplayed
        );
        assert_eq!(
            ranking_own(false, RankingState::Failed),
            RankingOwn::Nothing
        );
        assert_eq!(ranking_color(9, 6), 5);
        assert_eq!(ranking_color(2, 6), 2);
        assert_eq!(ranking_format(RankingFormat::Place), tr("PLACE %i"));
        assert_eq!(
            ranking_format(RankingFormat::Results),
            tr("%i won, %i lost")
        );
    }

    #[test]
    fn the_rows_of_a_challenge() {
        assert_eq!(
            challenge_table(false, true, true, true, true),
            ChallengeTable::Runs
        );
        assert_eq!(
            challenge_table(true, true, false, false, false),
            ChallengeTable::Runs
        );
        assert_eq!(
            challenge_table(true, true, true, false, false),
            ChallengeTable::Official
        );
        assert_eq!(
            challenge_table(true, false, false, true, false),
            ChallengeTable::Server
        );
        assert_eq!(
            challenge_table(true, false, true, false, false),
            ChallengeTable::Server
        );

        let runs = challenge_runs([
            (b"1:00".as_slice(), b"10".as_slice(), true),
            (b"2:00".as_slice(), b"5".as_slice(), false),
            (b"0:30".as_slice(), b"20".as_slice(), true),
        ]);
        assert_eq!(
            runs.iter()
                .map(|row| (
                    row.rank.as_slice(),
                    row.name.as_slice(),
                    row.score.as_slice(),
                    row.is_player
                ))
                .collect::<Vec<_>>(),
            [
                (&b"1"[..], &b"1:00"[..], &b"10"[..], false),
                (&b"2"[..], &b"0:30"[..], &b"20"[..], false)
            ]
        );

        let (rows, rank) = challenge_server_ranking(
            [
                (b"ann".as_slice(), 100, b"100".as_slice()),
                (b"bob".as_slice(), 100, b"100b".as_slice()),
                (b"me".as_slice(), 50, b"50".as_slice()),
            ],
            b"me",
        );
        assert_eq!(rank, b"3");
        assert_eq!(
            rows.iter()
                .map(|row| (row.rank.as_slice(), row.name.as_slice(), row.is_player))
                .collect::<Vec<_>>(),
            [
                (&b"1"[..], &b"ann"[..], false),
                (&b"1"[..], &b"bob"[..], false),
                (&b"3"[..], &b"me"[..], true)
            ]
        );
        let (_, empty) =
            challenge_server_ranking([(b"ann".as_slice(), 100, b"100".as_slice())], b"");
        assert!(empty.is_empty());

        let (rows, rank) = challenge_official_ranking(
            [
                (b"ann".as_slice(), b"100".as_slice()),
                (b"bob".as_slice(), b"90".as_slice()),
            ],
            3,
            b"50",
            Some(b"me"),
        );
        assert_eq!(rank, b"3");
        assert_eq!(rows.len(), 3);
        assert_eq!(rows[2].rank, b"3");
        assert_eq!(rows[2].name, b"me");
        assert!(rows[2].is_player);
        let (rows, rank) = challenge_official_ranking(
            [(b"ann".as_slice(), b"100".as_slice())],
            1,
            b"80",
            Some(b"me"),
        );
        assert_eq!(rank, b"1");
        assert_eq!(rows.len(), 1);
        assert!(rows[0].is_player);
        let (rows, _) =
            challenge_official_ranking([(b"ann".as_slice(), b"100".as_slice())], 2, b"80", None);
        assert_eq!(rows.len(), 1);
        assert!(!rows[0].is_player);

        assert_eq!(challenge_visible(&[false, false, true]), [0, 1, 2]);
        assert_eq!(
            challenge_visible(&[false, false, false, false, false, false, true, false]),
            [0, 1, 2, 3, 4, 6]
        );
        assert_eq!(challenge_move(5, 1, 0, &[2, 5, 7]), Some(7));
        assert_eq!(challenge_move(5, -1, 0, &[2, 5, 7]), Some(2));
        assert_eq!(challenge_move(5, 1, 0, &[5]), None);
        assert!(challenge_has_score(2, true));
        assert!(!challenge_has_score(0, true));
        assert!(!challenge_has_score(2, false));
        assert!(challenge_should_sync(true, false));
        assert!(!challenge_should_sync(true, true));
        assert!(!challenge_should_sync(false, false));
    }

    #[test]
    fn the_score_of_a_match() {
        assert_eq!(
            versus_score(0, 0, 0),
            ScoreInfo {
                outcome: ScoreOutcome::None,
                played: false,
                show_draws: false
            }
        );
        assert_eq!(versus_score(1, 0, 0).outcome, ScoreOutcome::Win);
        assert_eq!(versus_score(0, 1, 0).outcome, ScoreOutcome::Lose);
        assert_eq!(versus_score(1, 1, 0).outcome, ScoreOutcome::Draw);
        assert!(versus_score(1, 0, 1).show_draws);
        assert!(!versus_score(1, 0, 0).show_draws);
        assert_eq!(versus_score_text(ScoreOutcome::Win), tr("YOU WIN!"));
        assert_eq!(
            versus_score_text(ScoreOutcome::None),
            tr("No match was played until its end.")
        );
    }
}

#[cfg(test)]
mod page_tests {
    use super::*;

    #[test]
    fn the_filter_keeps_the_game_or_takes_the_first() {
        assert_eq!(versus_filtered_position(&[2, 5, 1], Some(5)), 1);
        assert_eq!(versus_filtered_position(&[2, 5, 1], Some(9)), 0);
        assert_eq!(versus_filtered_position(&[], Some(5)), 0);
        assert_eq!(versus_filtered_position(&[4], None), 0);
        assert!(versus_ranking_available(false, 2));
        assert!(!versus_ranking_available(true, 2));
        assert!(!versus_ranking_available(false, 0));
    }

    #[test]
    fn the_host_chooses_between_the_server_and_the_network() {
        assert!(host_needs_network_choice(false) && !host_needs_network_choice(true));
        assert!(host_waits(true, false));
        assert!(host_waits(false, true));
        assert!(!host_waits(false, false));
    }

    #[test]
    fn a_search_ends_with_a_match_an_error_or_a_refusal() {
        assert_eq!(search_outcome(true, true, true), SearchOutcome::Play);
        assert_eq!(search_outcome(false, true, true), SearchOutcome::Error);
        assert_eq!(search_outcome(false, false, true), SearchOutcome::Refused);
        assert_eq!(search_outcome(false, false, false), SearchOutcome::None);
        assert!(search_cancels(true, true));
        assert!(!search_cancels(true, false));
        assert!(!search_cancels(false, true));
        assert!(join_needs_no_match_error(false, false));
        assert!(!join_needs_no_match_error(true, false));
        assert!(!join_needs_no_match_error(false, true));
        assert!(join_asks_question(b"Different files"));
        assert!(!join_asks_question(b""));
    }
}

#[cfg(test)]
mod timer_tests {
    use super::*;

    #[test]
    fn the_time_left_fills_the_bar() {
        assert_eq!(opponent_bar_width(25000, 25000), 480.0);
        assert_eq!(opponent_bar_width(0, 25000), 0.0);
        assert_eq!(opponent_bar_width(12500, 25000), 240.0);
        assert_eq!(opponent_bar_width(1000, 5000), 96.0);
    }
}

#[cfg(test)]
mod text_tests {
    use super::*;

    struct Fake {
        plurals: Vec<(Plural, i32)>,
    }

    impl Fake {
        fn new() -> Self {
            Self {
                plurals: Vec::new(),
            }
        }
    }

    impl Texts for Fake {
        fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
            if is_translated {
                let translated = match text {
                    b"Matches won: %i" => b"Victoires : %i (%%)".as_slice(),
                    b"Matches lost: %i" => b"Defaites : %i".as_slice(),
                    b"Draws: %i" => b"Nuls : %i".as_slice(),
                    b"%i won, %i lost" => b"%i gagnes, %i perdus".as_slice(),
                    b"%i points" => b"%i points (%%!)".as_slice(),
                    _ => text,
                };
                translated.to_vec()
            } else {
                text.to_vec()
            }
        }

        fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8> {
            self.plurals.push((plural, count));
            match plural {
                Plural::PlayersWaiting => b"%i joueur(s) en attente".to_vec(),
                Plural::SecondsToAnswer => b"%i seconde(s) pour repondre".to_vec(),
                _ => b"%i".to_vec(),
            }
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            text.to_vec()
        }
    }

    #[test]
    fn waiting_and_opponent_texts() {
        let mut fake = Fake::new();
        assert_eq!(waiting_message(0, &mut fake), b"");
        assert_eq!(waiting_message(-2, &mut fake), b"");
        assert!(fake.plurals.is_empty());
        assert_eq!(waiting_message(3, &mut fake), b"3 joueur(s) en attente");
        assert_eq!(fake.plurals, [(Plural::PlayersWaiting, 3)]);
        assert_eq!(opponent_ping_message(42, b"tres bon"), b"42 ms, tres bon");
        assert_eq!(opponent_ping_message(0, b""), b"0 ms, ");
        assert_eq!(
            opponent_seconds_message(2, &mut fake),
            b"2 seconde(s) pour repondre"
        );
        assert_eq!(fake.plurals.last(), Some(&(Plural::SecondsToAnswer, 2)));
    }

    #[test]
    fn the_results_of_a_challenge() {
        let mut fake = Fake::new();
        let labels = |rows: Vec<ChallengeResultRow>| {
            rows.into_iter()
                .map(|row| {
                    (
                        String::from_utf8(row.label).unwrap(),
                        String::from_utf8(row.value).unwrap(),
                    )
                })
                .collect::<Vec<_>>()
        };
        let rows = challenge_result_rows(true, 2, true, 12345, b"", &mut fake);
        assert_eq!(
            labels(rows),
            [
                ("My best time".to_string(), "2'03\"45".to_string()),
                ("My rank".to_string(), "-".to_string()),
                ("My games".to_string(), "2".to_string()),
            ]
        );
        let rows = challenge_result_rows(false, 0, true, 9, b"3", &mut fake);
        assert_eq!(
            labels(rows),
            [
                ("My best score".to_string(), "-".to_string()),
                ("My rank".to_string(), "3".to_string()),
                ("My games".to_string(), "0".to_string()),
            ]
        );
        let rows = challenge_result_rows(false, 1, false, 9, b"4", &mut fake);
        assert_eq!(
            labels(rows)[0],
            ("My best score".to_string(), "-".to_string())
        );
        let rows = challenge_result_rows(false, 1, true, 9, b"4", &mut fake);
        assert_eq!(
            labels(rows)[0],
            ("My best score".to_string(), "9".to_string())
        );
    }

    #[test]
    fn the_score_of_a_match_has_its_lines() {
        let mut fake = Fake::new();
        assert_eq!(versus_score_message(b"WIN", 0, 0, 0, &mut fake), b"WIN");
        assert_eq!(
            versus_score_message(b"WIN", 2, 1, 0, &mut fake),
            "WIN\n\nVictoires : 2 (%)\nDefaites : 1".as_bytes()
        );
        assert_eq!(
            versus_score_message(b"DRAW", 1, 1, 2, &mut fake),
            "DRAW\n\nVictoires : 1 (%)\nDefaites : 1\nNuls : 2".as_bytes()
        );
        assert_eq!(
            versus_score_message(b"WIN", u32::MAX, 0, 0, &mut fake),
            "WIN\n\nVictoires : -1 (%)\nDefaites : 0".as_bytes()
        );
    }

    #[test]
    fn the_patterns_of_the_ranking() {
        let mut fake = Fake::new();
        assert_eq!(
            ranking_results_message(3, 2, &mut fake),
            "3 gagnes, 2 perdus".as_bytes()
        );
        assert_eq!(ranking_place_message(5, 0, &mut fake), b"PLACE 5");
        assert_eq!(
            ranking_place_message(0, 1, &mut fake),
            b"1 match before a place"
        );
        assert_eq!(
            ranking_place_message(0, 4, &mut fake),
            b"4 matches before a place"
        );
        assert_eq!(ranking_points_message(-12, &mut fake), b"-12 points (%!)");
        assert_eq!(
            ranking_results_message(u32::MAX, 0, &mut fake),
            "-1 gagnes, 0 perdus".as_bytes()
        );
    }
}
