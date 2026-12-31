//! What the pages of RetroAchievements say: the overview of a player, the achievements of a game, and the
//! account settings.

use crate::case;
use crate::numbers::to_integer;
use crate::settings_page::{tr, Label};
use crate::theme_page::Shown;

/// Takes the pieces of a text, one after the other: some are translated.
pub type Out<'a> = &'a mut dyn FnMut(Shown);

fn say(out: Out, label: Label) {
    out(label.into());
}

fn put(out: Out, text: &[u8]) {
    out(Shown {
        text,
        is_translated: false,
    });
}

/// The answer of the user summary, as the page reads it.
pub struct Recent<'a> {
    pub game_id: &'a [u8],
    pub console_name: &'a [u8],
    pub title: &'a [u8],
    pub image_icon: &'a [u8],
    pub last_played: &'a [u8],
}

pub struct Award<'a> {
    pub game_id: &'a [u8],
    pub possible_achievements: i32,
    pub possible_score: i32,
    pub achieved: i32,
    pub achieved_hardcore: i32,
    pub score_achieved: i32,
    pub score_achieved_hardcore: i32,
}

pub struct Summary<'a> {
    pub username: &'a [u8],
    pub status: &'a [u8],
    pub user_pic: &'a [u8],
    pub rank: &'a [u8],
    pub total_ranked: &'a [u8],
    pub total_points: &'a [u8],
    pub total_true_points: &'a [u8],
    pub total_softcore_points: &'a [u8],
    pub member_since: &'a [u8],
    pub recently_played: &'a [Recent<'a>],
    pub awarded: &'a [Award<'a>],
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Game {
    pub id: Vec<u8>,
    pub name: Vec<u8>,
    pub console_name: Vec<u8>,
    pub achievements: Vec<u8>,
    pub last_played: Vec<u8>,
    pub badge: Vec<u8>,
    pub score_softcore: i32,
    pub score_hardcore: i32,
    pub possible_score: i32,
    pub won_achievements_softcore: i32,
    pub won_achievements_hardcore: i32,
    pub total_achievements: i32,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Overview {
    pub username: Vec<u8>,
    pub points: Vec<u8>,
    pub total_points: Vec<u8>,
    pub soft_points: Vec<u8>,
    pub rank: Vec<u8>,
    pub user_pic: Vec<u8>,
    pub registered: Vec<u8>,
    pub error: Vec<u8>,
    pub games: Vec<Game>,
}

fn joined(prefix: &[u8], rest: &[u8]) -> Vec<u8> {
    [prefix, rest].concat()
}

/// The summary of the player, as the overview screen shows it.
pub fn overview(summary: &Summary) -> Overview {
    let mut info = Overview::default();
    if summary.username.is_empty() && !summary.status.is_empty() {
        info.error = summary.status.to_vec();
        return info;
    }

    info.user_pic = joined(b"https://retroachievements.org", summary.user_pic);
    info.rank = summary.rank.to_vec();
    if !summary.total_ranked.is_empty() && !summary.rank.is_empty() {
        info.rank = [summary.rank, b" / ", summary.total_ranked].concat();
    }
    info.points = summary.total_points.to_vec();
    info.total_points = summary.total_true_points.to_vec();
    info.soft_points = if summary.total_softcore_points.is_empty() {
        to_integer(&info.total_points)
            .wrapping_sub(to_integer(&info.points))
            .to_string()
            .into_bytes()
    } else {
        to_integer(summary.total_softcore_points)
            .to_string()
            .into_bytes()
    };
    info.username = summary.username.to_vec();
    info.registered = summary.member_since.to_vec();

    for played in summary.recently_played {
        let mut game = Game {
            id: played.game_id.to_vec(),
            name: played.title.to_vec(),
            console_name: played.console_name.to_vec(),
            last_played: played.last_played.to_vec(),
            badge: if played.image_icon.is_empty() {
                Vec::new()
            } else {
                joined(b"http://i.retroachievements.org", played.image_icon)
            },
            ..Game::default()
        };

        if let Some(award) = summary
            .awarded
            .iter()
            .find(|award| award.game_id == played.game_id)
        {
            if award.achieved == 0 && award.score_achieved == 0 {
                continue;
            }
            game.won_achievements_softcore = award.achieved;
            game.won_achievements_hardcore = award.achieved_hardcore;
            game.total_achievements = award.possible_achievements;
            game.achievements =
                format!("{} of {}", award.achieved, award.possible_achievements).into_bytes();
            game.score_softcore = award.score_achieved;
            game.score_hardcore = award.score_achieved_hardcore;
            game.possible_score = award.possible_score;
        }

        info.games.push(game);
    }

    info
}

/// The title of the overview: the name of the screen and of the player.
pub fn summary_title(username: &[u8], out: Out) {
    say(out, tr("RETROACHIEVEMENTS"));
    put(out, b" - ");
    put(out, username);
}

/// The subtitle of the overview: the points of the player, and their rank when they have one.
pub fn summary_subtitle(soft_points: &[u8], points: &[u8], rank: &[u8], out: Out) {
    say(out, tr("Softcore points"));
    put(out, b":\t");
    put(out, soft_points);
    put(out, b"\r\n");
    say(out, tr("Points (hardcore)"));
    put(out, b":\t");
    put(out, points);
    if !rank.is_empty() {
        put(out, b"\r\n");
        say(out, tr("Rank"));
        put(out, b":\t");
        put(out, rank);
    }
}

/// Which points are written under the name of a game: the softcore ones when they differ from the
/// hardcore ones, or when there are none, then the hardcore ones when there are some.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct EntryPoints {
    pub has_softcore: bool,
    pub softcore: i32,
    pub softcore_possible: i32,
    pub has_hardcore: bool,
    pub hardcore: i32,
    pub hardcore_possible: i32,
}

pub fn entry_points(softcore: i32, hardcore: i32, possible: i32) -> EntryPoints {
    EntryPoints {
        has_softcore: hardcore != softcore || hardcore == 0,
        softcore,
        softcore_possible: possible,
        has_hardcore: hardcore != 0,
        hardcore,
        hardcore_possible: possible,
    }
}

/// How a game of the overview is shown: its badge, its opacity and whether the game is not in the
/// library of this computer.
pub struct EntryLook {
    pub badge: Vec<u8>,
    pub active_opacity: &'static str,
    pub extra_opacity: &'static str,
    pub is_dimmed: bool,
}

pub fn entry_look(has_file: bool, badge: &[u8]) -> EntryLook {
    EntryLook {
        badge: if badge.is_empty() {
            b":/cartridge.svg".to_vec()
        } else {
            badge.to_vec()
        },
        active_opacity: if has_file { "1" } else { "0.6" },
        extra_opacity: if has_file { "0.7" } else { "0.3" },
        is_dimmed: !has_file,
    }
}

/// The address of the picture of a game.
pub fn image_url(image: &[u8], icon: &[u8]) -> Vec<u8> {
    joined(
        b"http://i.retroachievements.org",
        if image.is_empty() { icon } else { image },
    )
}

pub fn is_unlocked(earned: &[u8], earned_hardcore: &[u8]) -> bool {
    !earned.is_empty() || !earned_hardcore.is_empty()
}

/// The address of the badge of an achievement, locked while it is not earned.
pub fn badge_url(name: &[u8], is_earned: bool) -> Vec<u8> {
    let suffix: &[u8] = if is_earned { b".png" } else { b"_lock.png" };
    [
        b"http://i.retroachievements.org/Badge/".as_slice(),
        name,
        suffix,
    ]
    .concat()
}

/// What is written under the name of an achievement: its description, its points, and when it was
/// earned.
pub fn achievement_text(
    description: &[u8],
    points: &[u8],
    earned: &[u8],
    earned_hardcore: &[u8],
    out: Out,
) {
    put(out, description);
    put(out, b" - ");
    say(out, tr("Points"));
    put(out, b": ");
    put(out, points);
    if !earned_hardcore.is_empty() {
        put(out, "  \u{F091}  ".as_bytes());
        say(out, tr("Unlocked on"));
        put(out, b": ");
        put(out, earned_hardcore);
        put(out, b" - ");
        say(out, tr("HARDCORE MODE"));
    } else if !earned.is_empty() {
        put(out, "  \u{F091}  ".as_bytes());
        say(out, tr("Unlocked on"));
        put(out, b": ");
        put(out, earned);
    }
}

/// The labels above the achievements of a game.
pub fn game_labels(out: Out) {
    say(out, tr("Achievements (softcore)"));
    put(out, b"\n");
    say(out, tr("Achievements (hardcore)"));
    put(out, b"\n");
    say(out, tr("Points"));
}

/// The values under those labels: how many achievements the player has, and their points.
pub fn game_values(
    won_softcore: i32,
    won_hardcore: i32,
    total: i32,
    user_points: i32,
    total_points: i32,
) -> Vec<u8> {
    format!("{won_softcore}/{total}\n{won_hardcore}/{total}\n{user_points}/{total_points}")
        .into_bytes()
}

/// The points that the player earned and the points of all the achievements of a game.
pub fn points_sum<'a>(achievements: impl IntoIterator<Item = (&'a [u8], bool)>) -> (i32, i32) {
    achievements
        .into_iter()
        .fold((0, 0), |(user, total), (points, earned)| {
            let points = to_integer(points);
            let user = if earned {
                user.wrapping_add(points)
            } else {
                user
            };
            (user, total.wrapping_add(points))
        })
}

/// What the page of the settings does when the account is saved.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum AccountSave {
    Nothing,
    ClearToken,
    TestAccount,
}

pub fn account_save(
    was_enabled: bool,
    enabled: bool,
    username: &[u8],
    password: &[u8],
    new_username: &[u8],
    new_password: &[u8],
    token: &[u8],
) -> AccountSave {
    if enabled
        && (!was_enabled
            || username != new_username
            || password != new_password
            || token.is_empty())
    {
        AccountSave::TestAccount
    } else if !enabled {
        AccountSave::ClearToken
    } else {
        AccountSave::Nothing
    }
}

/// One choice of the unlock sound: its label, its value, and whether it is the current one.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SoundChoice {
    pub label: Vec<u8>,
    pub is_translated: bool,
    pub value: Vec<u8>,
    pub selected: bool,
}

/// The choices of the unlock sound, or nothing when no sound is installed.
pub fn sounds(installed: &[&[u8]], current: &[u8]) -> Option<Vec<SoundChoice>> {
    if installed.is_empty() {
        return None;
    }

    let mut choices = Vec::with_capacity(installed.len() + 1);
    choices.push(SoundChoice {
        label: b"none".to_vec(),
        is_translated: true,
        value: b"none".to_vec(),
        selected: current.is_empty() || current == b"none",
    });
    for sound in installed {
        let mut label = sound.to_vec();
        let length = case::make_upper(&mut label);
        label.truncate(length);
        choices.push(SoundChoice {
            label,
            is_translated: true,
            value: sound.to_vec(),
            selected: current == *sound,
        });
    }
    if !choices.iter().any(|choice| choice.selected) {
        choices[0].selected = true;
    }
    Some(choices)
}

/// The `%d` and `%%` of a translated template, filled with the numbers in order.
pub fn format_ints(template: &[u8], values: &[i32]) -> Vec<u8> {
    let mut numbers = values.iter().map(i32::to_string);
    let mut out = Vec::with_capacity(template.len() + 16);
    let mut at = 0;
    while at < template.len() {
        if template[at] == b'%' && at + 1 < template.len() {
            match template[at + 1] {
                b'%' => {
                    out.push(b'%');
                    at += 2;
                    continue;
                }
                b'd' => {
                    if let Some(number) = numbers.next() {
                        out.extend_from_slice(number.as_bytes());
                    } else {
                        out.extend_from_slice(b"%d");
                    }
                    at += 2;
                    continue;
                }
                _ => {}
            }
        }
        out.push(template[at]);
        at += 1;
    }
    out
}

/// The points written under the name of a game of the overview.
pub fn entry_points_text(
    points: &EntryPoints,
    softcore_template: &[u8],
    hardcore_template: &[u8],
) -> Vec<u8> {
    let mut text = Vec::new();
    if points.has_softcore {
        text.extend(format_ints(
            softcore_template,
            &[points.softcore, points.softcore_possible],
        ));
    }
    if points.has_hardcore {
        if !text.is_empty() {
            text.extend_from_slice(b" - ");
        }
        text.extend(format_ints(
            hardcore_template,
            &[points.hardcore, points.hardcore_possible],
        ));
    }
    text
}

/// The label of a completion percentage.
pub fn progress_text(template: &[u8], percent: i32, won: i32, total: i32) -> Vec<u8> {
    format_ints(template, &[percent, won, total])
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(out: impl FnOnce(Out)) -> Vec<u8> {
        let mut result = Vec::new();
        let mut append = |piece: Shown| result.extend_from_slice(piece.text);
        out(&mut append);
        result
    }

    fn recent<'a>(id: &'a [u8], title: &'a [u8], icon: &'a [u8]) -> Recent<'a> {
        Recent {
            game_id: id,
            console_name: b"Nintendo",
            title,
            image_icon: icon,
            last_played: b"today",
        }
    }

    fn award(id: &[u8], achieved: i32, score: i32) -> Award<'_> {
        Award {
            game_id: id,
            possible_achievements: 10,
            possible_score: 100,
            achieved,
            achieved_hardcore: achieved / 2,
            score_achieved: score,
            score_achieved_hardcore: score / 2,
        }
    }

    fn summary<'a>(username: &'a [u8], status: &'a [u8]) -> Summary<'a> {
        Summary {
            username,
            status,
            user_pic: b"/UserPic.png",
            rank: b"12",
            total_ranked: b"345",
            total_points: b"500",
            total_true_points: b"620",
            total_softcore_points: b"",
            member_since: b"2010",
            recently_played: &[],
            awarded: &[],
        }
    }

    #[test]
    fn an_unknown_player_keeps_the_error() {
        let info = overview(&summary(b"", b"Invalid user"));
        assert_eq!(info.error, b"Invalid user");
        assert!(info.username.is_empty() && info.games.is_empty());
        let info = overview(&summary(b"", b""));
        assert!(info.error.is_empty());
    }

    #[test]
    fn the_summary_of_a_player() {
        let recents = [
            recent(b"1", b"Game one", b"/Badge/1.png"),
            recent(b"2", b"Game two", b""),
            recent(b"3", b"Game three", b"/Badge/3.png"),
        ];
        let awards = [award(b"1", 4, 40), award(b"2", 0, 0), award(b"3", 0, 5)];
        let mut value = summary(b"Ann", b"error");
        value.recently_played = &recents;
        value.awarded = &awards;
        let info = overview(&value);
        assert_eq!(info.error, b"");
        assert_eq!(info.username, b"Ann");
        assert_eq!(info.user_pic, b"https://retroachievements.org/UserPic.png");
        assert_eq!(info.rank, b"12 / 345");
        assert_eq!(info.points, b"500");
        assert_eq!(info.total_points, b"620");
        assert_eq!(info.soft_points, b"120");
        assert_eq!(info.games.len(), 2);
        assert_eq!(info.games[0].id, b"1");
        assert_eq!(
            info.games[0].badge,
            b"http://i.retroachievements.org/Badge/1.png"
        );
        assert_eq!(info.games[0].achievements, b"4 of 10");
        assert_eq!(
            (
                info.games[0].won_achievements_softcore,
                info.games[0].won_achievements_hardcore,
                info.games[0].total_achievements,
                info.games[0].score_softcore,
                info.games[0].score_hardcore,
                info.games[0].possible_score
            ),
            (4, 2, 10, 40, 20, 100)
        );
        assert_eq!(info.games[1].id, b"3");
        assert_eq!(info.games[1].achievements, b"0 of 10");
        assert_eq!(info.games[1].score_softcore, 5);
        assert!(info.games[1].badge.ends_with(b"/Badge/3.png"));

        let mut with_soft = value;
        with_soft.total_softcore_points = b"77";
        with_soft.rank = b"";
        assert_eq!(overview(&with_soft).soft_points, b"77");
        with_soft.total_ranked = b"";
        with_soft.rank = b"12";
        assert_eq!(overview(&with_soft).rank, b"12");
    }

    #[test]
    fn the_texts_of_the_summary() {
        let mut title = text(|out| summary_title(b"Ann", out));
        assert_eq!(title, b"RETROACHIEVEMENTS - Ann");
        title.clear();
        assert_eq!(
            text(|out| summary_subtitle(b"12", b"34", b"5 / 6", out)),
            b"Softcore points:\t12\r\nPoints (hardcore):\t34\r\nRank:\t5 / 6"
        );
        assert_eq!(
            text(|out| summary_subtitle(b"12", b"34", b"", out)),
            b"Softcore points:\t12\r\nPoints (hardcore):\t34"
        );
    }

    #[test]
    fn the_points_of_a_game() {
        assert_eq!(
            entry_points(10, 0, 100),
            EntryPoints {
                has_softcore: true,
                softcore: 10,
                softcore_possible: 100,
                has_hardcore: false,
                hardcore: 0,
                hardcore_possible: 100,
            }
        );
        assert!(!entry_points(10, 10, 100).has_softcore);
        assert!(entry_points(10, 10, 100).has_hardcore);
        assert!(entry_points(20, 10, 100).has_softcore);
        assert!(entry_points(20, 10, 100).has_hardcore);
        assert!(entry_points(0, 0, 100).has_softcore);
        assert!(!entry_points(0, 0, 100).has_hardcore);
    }

    #[test]
    fn the_look_of_a_game() {
        let missing = entry_look(false, b"");
        assert_eq!(missing.badge, b":/cartridge.svg");
        assert_eq!(
            (missing.active_opacity, missing.extra_opacity),
            ("0.6", "0.3")
        );
        assert!(missing.is_dimmed);
        let here = entry_look(true, b"/badge.png");
        assert_eq!(here.badge, b"/badge.png");
        assert_eq!((here.active_opacity, here.extra_opacity), ("1", "0.7"));
        assert!(!here.is_dimmed);
    }

    #[test]
    fn the_addresses_of_the_pictures() {
        assert_eq!(
            image_url(b"", b"/Icon.png"),
            b"http://i.retroachievements.org/Icon.png"
        );
        assert_eq!(
            image_url(b"/Image.png", b"/Icon.png"),
            b"http://i.retroachievements.org/Image.png"
        );
        assert_eq!(
            badge_url(b"badge", true),
            b"http://i.retroachievements.org/Badge/badge.png"
        );
        assert_eq!(
            badge_url(b"badge", false),
            b"http://i.retroachievements.org/Badge/badge_lock.png"
        );
        assert!(!is_unlocked(b"", b""));
        assert!(is_unlocked(b"1", b""));
        assert!(is_unlocked(b"", b"1"));
    }

    #[test]
    fn what_an_achievement_says() {
        let plain = text(|out| achievement_text(b"Win", b"5", b"", b"", out));
        assert_eq!(plain, "Win - Points: 5".as_bytes());
        let soft = text(|out| achievement_text(b"Win", b"5", b"yesterday", b"", out));
        assert_eq!(
            soft,
            "Win - Points: 5  \u{F091}  Unlocked on: yesterday".as_bytes()
        );
        let hard = text(|out| achievement_text(b"Win", b"5", b"day", b"today", out));
        assert_eq!(
            hard,
            "Win - Points: 5  \u{F091}  Unlocked on: today - HARDCORE MODE".as_bytes()
        );
    }

    #[test]
    fn the_totals_of_a_game() {
        assert_eq!(
            points_sum([(&b"10"[..], true), (b"5", false), (b"abc", true)]),
            (10, 15)
        );
        assert_eq!(
            text(|out| game_labels(out)),
            b"Achievements (softcore)\nAchievements (hardcore)\nPoints"
        );
        assert_eq!(game_values(4, 2, 10, 50, 100), b"4/10\n2/10\n50/100");
    }

    #[test]
    fn the_account_is_tested_when_needed() {
        let save = |was, on, user, new_user, token| {
            account_save(was, on, user, b"p", new_user, b"p", token)
        };
        assert_eq!(
            save(false, true, b"a", b"a", b"t"),
            AccountSave::TestAccount
        );
        assert_eq!(save(true, true, b"a", b"a", b""), AccountSave::TestAccount);
        assert_eq!(save(true, true, b"a", b"b", b"t"), AccountSave::TestAccount);
        assert_eq!(save(true, true, b"a", b"a", b"t"), AccountSave::Nothing);
        assert_eq!(save(true, false, b"a", b"a", b"t"), AccountSave::ClearToken);
        assert_eq!(
            save(false, false, b"a", b"a", b"t"),
            AccountSave::ClearToken
        );
        assert_eq!(
            account_save(true, true, b"a", b"p", b"a", b"q", b"t"),
            AccountSave::TestAccount
        );
    }

    #[test]
    fn the_choices_of_the_unlock_sound() {
        assert!(sounds(&[], b"").is_none());
        let choices = sounds(&[b"Beep", "café".as_bytes()], b"").unwrap();
        assert_eq!(choices.len(), 3);
        assert_eq!(
            (
                &choices[0].label[..],
                choices[0].is_translated,
                &choices[0].value[..],
                choices[0].selected
            ),
            (&b"none"[..], true, &b"none"[..], true)
        );
        assert_eq!(
            (
                &choices[1].label[..],
                &choices[1].value[..],
                choices[1].selected
            ),
            (&b"BEEP"[..], &b"Beep"[..], false)
        );
        assert_eq!(
            (
                &choices[2].label[..],
                &choices[2].value[..],
                choices[2].selected
            ),
            ("CAFÉ".as_bytes(), b"caf\xc3\xa9".as_slice(), false)
        );
        let chosen = sounds(&[b"Beep", "café".as_bytes()], "café".as_bytes()).unwrap();
        assert!(!chosen[0].selected && !chosen[1].selected && chosen[2].selected);
        let unknown = sounds(&[b"Beep"], b"gone").unwrap();
        assert!(unknown[0].selected && !unknown[1].selected);
        let none = sounds(&[b"Beep"], b"none").unwrap();
        assert!(none[0].selected && !none[1].selected);
    }
    #[test]
    fn achievement_progress_texts() {
        assert_eq!(
            format_ints(b"%d%% (%d of %d)", &[42, 21, 50]),
            b"42% (21 of 50)"
        );
        assert_eq!(format_ints(b"100%%", &[7]), b"100%");
        assert_eq!(format_ints(b"%s %d", &[7]), b"%s 7");
        assert_eq!(format_ints(b"%d %d", &[7]), b"7 %d");
        let both = EntryPoints {
            has_softcore: true,
            softcore: 12,
            softcore_possible: 100,
            has_hardcore: true,
            hardcore: 7,
            hardcore_possible: 100,
        };
        assert_eq!(
            entry_points_text(
                &both,
                b"%d of %d softcore points",
                b"%d of %d hardcore points"
            ),
            b"12 of 100 softcore points - 7 of 100 hardcore points"
        );
        let only_soft = EntryPoints {
            has_hardcore: false,
            ..both
        };
        assert_eq!(
            entry_points_text(
                &only_soft,
                b"%d of %d softcore points",
                b"%d of %d hardcore points"
            ),
            b"12 of 100 softcore points"
        );
        let none = EntryPoints {
            has_softcore: false,
            has_hardcore: false,
            ..both
        };
        assert_eq!(
            entry_points_text(
                &none,
                b"%d of %d softcore points",
                b"%d of %d hardcore points"
            ),
            b""
        );
        assert_eq!(progress_text(b"%d%% complete", 75, 0, 0), b"75% complete");
        assert_eq!(
            progress_text(b"%d%% (%d of %d)", 50, 25, 50),
            b"50% (25 of 50)"
        );
    }
}

/// Where the menu of a page of achievements is placed: full screen, or a wide panel in the middle.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Placement {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
}

pub fn center(screen_width: f32, screen_height: f32, full_screen: bool) -> Placement {
    let (width, height) = if full_screen {
        (screen_width, screen_height)
    } else {
        let by_height = screen_height * 1.125;
        let by_width = screen_width * 0.90;
        (
            if by_height < by_width {
                by_height
            } else {
                by_width
            },
            screen_height * 0.901,
        )
    };
    Placement {
        width,
        height,
        x: (screen_width - width) / 2.0,
        y: (screen_height - height) / 2.0,
    }
}

#[cfg(test)]
mod placement_tests {
    use super::*;

    #[test]
    fn the_menu_is_centered_and_fills_the_screen_in_full_screen() {
        let full = center(1920.0, 1080.0, true);
        assert_eq!(
            full,
            Placement {
                width: 1920.0,
                height: 1080.0,
                x: 0.0,
                y: 0.0
            }
        );
        let normal = center(1920.0, 1080.0, false);
        assert_eq!(normal.width, 1215.0);
        assert_eq!(normal.height, 1080.0 * 0.901);
        assert_eq!(normal.x, (1920.0 - 1215.0) / 2.0);
        assert_eq!(normal.y, (1080.0 - 1080.0 * 0.901) / 2.0);
        let narrow = center(1000.0, 2000.0, false);
        assert_eq!(narrow.width, 900.0);
        assert_eq!(narrow.height, 1802.0);
        assert_eq!(narrow.x, 50.0);
        assert_eq!(narrow.y, 99.0);
    }
}
