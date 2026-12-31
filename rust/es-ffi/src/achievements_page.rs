//! What the pages of RetroAchievements say.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text, Texts};
use es_utils::achievements_page::{
    self as page, AccountSave, Award, EntryLook, EntryPoints, Game, Overview, Recent, Summary,
};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

type Say = unsafe extern "C" fn(context: *mut c_void, piece: Label);

/// Gives the pieces of a text to `say`.
///
/// # Safety
/// `say` accepts `context`, and only uses what it gets before it returns.
unsafe fn pieces(context: *mut c_void, say: Say) -> impl FnMut(Shown) {
    // SAFETY: guaranteed by the caller
    move |piece: Shown| unsafe { say(context, piece.into()) }
}

#[repr(C)]
pub struct RecentView {
    game_id: Text,
    console_name: Text,
    title: Text,
    image_icon: Text,
    last_played: Text,
}

#[repr(C)]
pub struct AwardView {
    game_id: Text,
    possible_achievements: i32,
    possible_score: i32,
    achieved: i32,
    achieved_hardcore: i32,
    score_achieved: i32,
    score_achieved_hardcore: i32,
}

#[repr(C)]
pub struct SummaryView {
    username: Text,
    status: Text,
    user_pic: Text,
    rank: Text,
    total_ranked: Text,
    total_points: Text,
    total_true_points: Text,
    total_softcore_points: Text,
    member_since: Text,
    recently_played: *const RecentView,
    recently_played_count: usize,
    awarded: *const AwardView,
    awarded_count: usize,
}

#[repr(C)]
pub struct GameView {
    id: Text,
    name: Text,
    console_name: Text,
    achievements: Text,
    last_played: Text,
    badge: Text,
    score_softcore: i32,
    score_hardcore: i32,
    possible_score: i32,
    won_achievements_softcore: i32,
    won_achievements_hardcore: i32,
    total_achievements: i32,
}

#[repr(C)]
pub struct OverviewView {
    username: Text,
    points: Text,
    total_points: Text,
    soft_points: Text,
    rank: Text,
    user_pic: Text,
    registered: Text,
    error: Text,
    games: *const GameView,
    game_count: usize,
}

type SetOverview = unsafe extern "C" fn(out: *mut c_void, overview: *const OverviewView);

/// Gives the summary of a player, as the overview screen shows it.
///
/// # Safety
/// The fields of `summary` are valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_overview(summary: &SummaryView, out: *mut c_void, set: SetOverview) {
    // SAFETY: guaranteed by the caller
    let (recent_views, award_views) = unsafe {
        let recent = if summary.recently_played_count == 0 {
            &[]
        } else {
            std::slice::from_raw_parts(summary.recently_played, summary.recently_played_count)
        };
        let awards = if summary.awarded_count == 0 {
            &[]
        } else {
            std::slice::from_raw_parts(summary.awarded, summary.awarded_count)
        };
        (recent, awards)
    };
    // SAFETY: guaranteed by the caller
    let recents: Vec<Recent> = unsafe {
        recent_views
            .iter()
            .map(|recent| Recent {
                game_id: recent.game_id.get(),
                console_name: recent.console_name.get(),
                title: recent.title.get(),
                image_icon: recent.image_icon.get(),
                last_played: recent.last_played.get(),
            })
            .collect()
    };
    // SAFETY: guaranteed by the caller
    let awards: Vec<Award> = unsafe {
        award_views
            .iter()
            .map(|award| Award {
                game_id: award.game_id.get(),
                possible_achievements: award.possible_achievements,
                possible_score: award.possible_score,
                achieved: award.achieved,
                achieved_hardcore: award.achieved_hardcore,
                score_achieved: award.score_achieved,
                score_achieved_hardcore: award.score_achieved_hardcore,
            })
            .collect()
    };
    // SAFETY: guaranteed by the caller
    let summary = unsafe {
        Summary {
            username: summary.username.get(),
            status: summary.status.get(),
            user_pic: summary.user_pic.get(),
            rank: summary.rank.get(),
            total_ranked: summary.total_ranked.get(),
            total_points: summary.total_points.get(),
            total_true_points: summary.total_true_points.get(),
            total_softcore_points: summary.total_softcore_points.get(),
            member_since: summary.member_since.get(),
            recently_played: &recents,
            awarded: &awards,
        }
    };

    let info: Overview = page::overview(&summary);
    let games: Vec<GameView> = info
        .games
        .iter()
        .map(|game: &Game| GameView {
            id: game.id.as_slice().into(),
            name: game.name.as_slice().into(),
            console_name: game.console_name.as_slice().into(),
            achievements: game.achievements.as_slice().into(),
            last_played: game.last_played.as_slice().into(),
            badge: game.badge.as_slice().into(),
            score_softcore: game.score_softcore,
            score_hardcore: game.score_hardcore,
            possible_score: game.possible_score,
            won_achievements_softcore: game.won_achievements_softcore,
            won_achievements_hardcore: game.won_achievements_hardcore,
            total_achievements: game.total_achievements,
        })
        .collect();
    let overview = OverviewView {
        username: info.username.as_slice().into(),
        points: info.points.as_slice().into(),
        total_points: info.total_points.as_slice().into(),
        soft_points: info.soft_points.as_slice().into(),
        rank: info.rank.as_slice().into(),
        user_pic: info.user_pic.as_slice().into(),
        registered: info.registered.as_slice().into(),
        error: info.error.as_slice().into(),
        games: games.as_ptr(),
        game_count: games.len(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &overview) }
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_title(username: Text, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (username, mut out) = unsafe { (username.get(), pieces(out, say)) };
    page::summary_title(username, &mut out);
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_subtitle(
    soft_points: Text,
    points: Text,
    rank: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (soft_points, points, rank, mut out) = unsafe {
        (
            soft_points.get(),
            points.get(),
            rank.get(),
            pieces(out, say),
        )
    };
    page::summary_subtitle(soft_points, points, rank, &mut out);
}

/// # Safety
/// The fields of the result point to constants.
#[no_mangle]
pub extern "C" fn es_ra_entry_points(softcore: i32, hardcore: i32, possible: i32) -> EntryPoints {
    page::entry_points(softcore, hardcore, possible)
}

#[repr(C)]
pub struct EntryLookView {
    badge: Text,
    active_opacity: Text,
    extra_opacity: Text,
    is_dimmed: bool,
}

/// # Safety
/// `badge` is valid during the call. The badge of the result is `badge` or a constant.
#[no_mangle]
pub unsafe extern "C" fn es_ra_entry_look(has_file: bool, badge: Text) -> EntryLookView {
    // SAFETY: guaranteed by the caller
    let badge_slice = unsafe { badge.get() };
    let look: EntryLook = page::entry_look(has_file, badge_slice);
    let badge = if badge_slice.is_empty() {
        Text::from(b":/cartridge.svg".as_slice())
    } else {
        badge
    };
    EntryLookView {
        badge,
        active_opacity: Text::from(look.active_opacity.as_bytes()),
        extra_opacity: Text::from(look.extra_opacity.as_bytes()),
        is_dimmed: look.is_dimmed,
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_image_url(
    image: Text,
    icon: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (image, icon) = unsafe { (image.get(), icon.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&page::image_url(image, icon)) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_is_unlocked(earned: Text, earned_hardcore: Text) -> bool {
    // SAFETY: guaranteed by the caller
    page::is_unlocked(unsafe { earned.get() }, unsafe { earned_hardcore.get() })
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_badge_url(
    name: Text,
    is_earned: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&page::badge_url(name, is_earned)) }
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_achievement_text(
    description: Text,
    points: Text,
    earned: Text,
    earned_hardcore: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (description, points, earned, earned_hardcore, mut out) = unsafe {
        (
            description.get(),
            points.get(),
            earned.get(),
            earned_hardcore.get(),
            pieces(out, say),
        )
    };
    page::achievement_text(description, points, earned, earned_hardcore, &mut out);
}

/// # Safety
/// `say` accepts `out`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_labels(out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(out, say) };
    page::game_labels(&mut out);
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_values(
    won_softcore: i32,
    won_hardcore: i32,
    total: i32,
    user_points: i32,
    total_points: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let values = page::game_values(won_softcore, won_hardcore, total, user_points, total_points);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&values) }
}

#[repr(C)]
pub struct GamePoints {
    points: Text,
    is_earned: bool,
}

#[repr(C)]
pub struct PointsSum {
    user: i32,
    total: i32,
}

/// # Safety
/// `games` points to `count` games whose points are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_points_sum(games: *const GamePoints, count: usize) -> PointsSum {
    let games = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(games, count) }
    };
    let points = games.iter().map(|game| {
        // SAFETY: guaranteed by the caller
        let points = unsafe { game.points.get() };
        (points, game.is_earned)
    });
    let (user, total) = page::points_sum(points);
    PointsSum { user, total }
}

#[repr(u8)]
pub enum AccountSaveKind {
    Nothing,
    ClearToken,
    TestAccount,
}

impl From<AccountSave> for AccountSaveKind {
    fn from(save: AccountSave) -> Self {
        match save {
            AccountSave::Nothing => Self::Nothing,
            AccountSave::ClearToken => Self::ClearToken,
            AccountSave::TestAccount => Self::TestAccount,
        }
    }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_account_save(
    was_enabled: bool,
    enabled: bool,
    username: Text,
    password: Text,
    new_username: Text,
    new_password: Text,
    token: Text,
) -> AccountSaveKind {
    // SAFETY: guaranteed by the caller
    let (username, password, new_username, new_password, token) = unsafe {
        (
            username.get(),
            password.get(),
            new_username.get(),
            new_password.get(),
            token.get(),
        )
    };
    page::account_save(
        was_enabled,
        enabled,
        username,
        password,
        new_username,
        new_password,
        token,
    )
    .into()
}

#[repr(C)]
pub struct SoundView {
    label: Label,
    value: Text,
    selected: bool,
}

type AddSound = unsafe extern "C" fn(out: *mut c_void, sound: *const SoundView);

/// Gives the choices of the unlock sound. False when no sound is installed.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_sounds(
    installed: Texts,
    current: Text,
    out: *mut c_void,
    add: AddSound,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (installed, current) = unsafe { (installed.get(), current.get()) };
    let Some(choices) = page::sounds(&installed, current) else {
        return false;
    };
    for choice in &choices {
        let sound = SoundView {
            label: Shown {
                text: choice.label.as_slice(),
                is_translated: choice.is_translated,
            }
            .into(),
            value: choice.value.as_slice().into(),
            selected: choice.selected,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &sound) }
    }
    true
}

/// The points written under the name of a game of the overview.
///
/// # Safety
/// The templates are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_entry_points_text(
    points: &EntryPoints,
    softcore_template: Text,
    hardcore_template: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (softcore, hardcore) = unsafe { (softcore_template.get(), hardcore_template.get()) };
    let text = page::entry_points_text(points, softcore, hardcore);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// The label of a completion percentage.
///
/// # Safety
/// The template is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_progress_text(
    template: Text,
    percent: i32,
    won: i32,
    total: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let template = unsafe { template.get() };
    let text = page::progress_text(template, percent, won, total);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}
