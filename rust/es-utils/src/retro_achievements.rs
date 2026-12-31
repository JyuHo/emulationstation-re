//! The answers of the RetroAchievements API: reading the JSON of games, players, ranks and login.

use crate::case::lower;
use crate::json::Json;
use crate::json_view::View;
use crate::numbers;
use crate::path::{extension, stem};
use crate::platform_services;

fn children(view: View<'_>) -> Vec<View<'_>> {
    if view.is_array() {
        view.items().collect()
    } else if view.is_object() {
        view.fields().collect()
    } else {
        Vec::new()
    }
}

/// `looseInt`: a text that says a number, or a whole number that an `int` can hold.
fn loose_int(view: View) -> i32 {
    if view.is_text() {
        numbers::to_integer(view.text())
    } else {
        view.integer::<i32>().unwrap_or(0)
    }
}

/// `looseText`: a whole number written as a text, or the text itself.
fn loose_text(view: View) -> Vec<u8> {
    match view.integer::<i64>() {
        Some(number) => number.to_string().into_bytes(),
        None => view.text().to_vec(),
    }
}

pub struct Achievement {
    pub id: Vec<u8>,
    pub num_awarded: Vec<u8>,
    pub num_awarded_hardcore: Vec<u8>,
    pub title: Vec<u8>,
    pub description: Vec<u8>,
    pub points: Vec<u8>,
    pub true_ratio: Vec<u8>,
    pub author: Vec<u8>,
    pub date_modified: Vec<u8>,
    pub date_created: Vec<u8>,
    pub badge_name: Vec<u8>,
    pub display_order: i32,
    pub date_earned: Vec<u8>,
    pub date_earned_hardcore: Vec<u8>,
}

pub struct Game {
    pub id: i32,
    pub title: Vec<u8>,
    pub console_id: i32,
    pub forum_topic_id: i32,
    pub flags: i32,
    pub image_icon: Vec<u8>,
    pub image_title: Vec<u8>,
    pub image_ingame: Vec<u8>,
    pub image_box_art: Vec<u8>,
    pub publisher: Vec<u8>,
    pub developer: Vec<u8>,
    pub genre: Vec<u8>,
    pub released: Vec<u8>,
    pub console_name: Vec<u8>,
    pub num_distinct_players_casual: Vec<u8>,
    pub num_distinct_players_hardcore: Vec<u8>,
    pub num_achievements: i32,
    pub num_awarded_to_user: i32,
    pub num_awarded_to_user_hardcore: i32,
    pub user_completion: Vec<u8>,
    pub user_completion_hardcore: Vec<u8>,
    pub achievements: Vec<Achievement>,
}

impl Achievement {
    fn read(view: View) -> Self {
        Self {
            id: loose_text(view.get("ID")),
            num_awarded: loose_text(view.get("NumAwarded")),
            num_awarded_hardcore: loose_text(view.get("NumAwardedHardcore")),
            title: loose_text(view.get("Title")),
            description: loose_text(view.get("Description")),
            points: loose_text(view.get("Points")),
            true_ratio: loose_text(view.get("TrueRatio")),
            author: loose_text(view.get("Author")),
            date_modified: loose_text(view.get("DateModified")),
            date_created: loose_text(view.get("DateCreated")),
            badge_name: loose_text(view.get("BadgeName")),
            display_order: loose_int(view.get("DisplayOrder")),
            date_earned: loose_text(view.get("DateEarned")),
            date_earned_hardcore: loose_text(view.get("DateEarnedHardcore")),
        }
    }
}

pub fn parse_game(json: &[u8]) -> Option<Game> {
    let document = Json::parse(json).ok()?;
    let doc = View::root(&document);
    let mut achievements: Vec<Achievement> = children(doc.get("Achievements"))
        .into_iter()
        .map(Achievement::read)
        .collect();
    achievements.sort_by(|a, b| {
        let a_earned = !a.date_earned.is_empty();
        let b_earned = !b.date_earned.is_empty();
        let a_hardcore = !a.date_earned_hardcore.is_empty();
        let b_hardcore = !b.date_earned_hardcore.is_empty();
        b_earned
            .cmp(&a_earned)
            .then_with(|| b_hardcore.cmp(&a_hardcore))
            .then_with(|| a.display_order.cmp(&b.display_order))
    });
    Some(Game {
        id: loose_int(doc.get("ID")),
        title: loose_text(doc.get("Title")),
        console_id: loose_int(doc.get("ConsoleID")),
        forum_topic_id: loose_int(doc.get("ForumTopicID")),
        flags: loose_int(doc.get("Flags")),
        image_icon: loose_text(doc.get("ImageIcon")),
        image_title: loose_text(doc.get("ImageTitle")),
        image_ingame: loose_text(doc.get("ImageIngame")),
        image_box_art: loose_text(doc.get("ImageBoxArt")),
        publisher: loose_text(doc.get("Publisher")),
        developer: loose_text(doc.get("Developer")),
        genre: loose_text(doc.get("Genre")),
        released: loose_text(doc.get("Released")),
        console_name: loose_text(doc.get("ConsoleName")),
        num_distinct_players_casual: loose_text(doc.get("NumDistinctPlayersCasual")),
        num_distinct_players_hardcore: loose_text(doc.get("NumDistinctPlayersHardcore")),
        num_achievements: loose_int(doc.get("NumAchievements")),
        num_awarded_to_user: loose_int(doc.get("NumAwardedToUser")),
        num_awarded_to_user_hardcore: loose_int(doc.get("NumAwardedToUserHardcore")),
        user_completion: loose_text(doc.get("UserCompletion")),
        user_completion_hardcore: loose_text(doc.get("UserCompletionHardcore")),
        achievements,
    })
}

pub struct RecentGame {
    pub game_id: Vec<u8>,
    pub console_id: Vec<u8>,
    pub console_name: Vec<u8>,
    pub title: Vec<u8>,
    pub image_icon: Vec<u8>,
    pub last_played: Vec<u8>,
    pub my_vote: Vec<u8>,
}

pub struct Award {
    pub num_possible_achievements: i32,
    pub possible_score: i32,
    pub num_achieved: i32,
    pub score_achieved: i32,
    pub num_achieved_hardcore: i32,
    pub score_achieved_hardcore: i32,
}

pub struct RecentAchievement {
    pub id: Vec<u8>,
    pub game_id: Vec<u8>,
    pub game_title: Vec<u8>,
    pub description: Vec<u8>,
    pub points: Vec<u8>,
    pub badge_name: Vec<u8>,
    pub is_awarded: Vec<u8>,
    pub date_awarded: Vec<u8>,
    pub hardcore_achieved: Vec<u8>,
}

pub struct Summary {
    pub recently_played_count: i32,
    pub member_since: Vec<u8>,
    pub rich_presence_msg: Vec<u8>,
    pub last_game_id: Vec<u8>,
    pub contrib_count: Vec<u8>,
    pub contrib_yield: Vec<u8>,
    pub total_true_points: Vec<u8>,
    pub total_softcore_points: Vec<u8>,
    pub total_points: Vec<u8>,
    pub permissions: Vec<u8>,
    pub untracked: Vec<u8>,
    pub id: Vec<u8>,
    pub user_wall_active: Vec<u8>,
    pub motto: Vec<u8>,
    pub rank: Vec<u8>,
    pub total_ranked: Vec<u8>,
    pub points: Vec<u8>,
    pub user_pic: Vec<u8>,
    pub status: Vec<u8>,
    pub recently_played: Vec<RecentGame>,
    pub awarded: Vec<(Vec<u8>, Award)>,
    pub recent_achievements: Vec<(Vec<u8>, Vec<RecentAchievement>)>,
}

pub fn parse_summary(json: &[u8]) -> Option<Summary> {
    let document = Json::parse(json).ok()?;
    let doc = View::root(&document);
    let recently_played = children(doc.get("RecentlyPlayed"))
        .into_iter()
        .map(|recent| RecentGame {
            game_id: loose_text(recent.get("GameID")),
            console_id: loose_text(recent.get("ConsoleID")),
            console_name: loose_text(recent.get("ConsoleName")),
            title: loose_text(recent.get("Title")),
            image_icon: loose_text(recent.get("ImageIcon")),
            last_played: loose_text(recent.get("LastPlayed")),
            my_vote: loose_text(recent.get("MyVote")),
        })
        .collect();
    let awarded = children(doc.get("Awarded"))
        .into_iter()
        .map(|recent| {
            (
                recent.name().to_vec(),
                Award {
                    num_possible_achievements: loose_int(recent.get("NumPossibleAchievements")),
                    possible_score: loose_int(recent.get("PossibleScore")),
                    num_achieved: loose_int(recent.get("NumAchieved")),
                    score_achieved: loose_int(recent.get("ScoreAchieved")),
                    num_achieved_hardcore: loose_int(recent.get("NumAchievedHardcore")),
                    score_achieved_hardcore: loose_int(recent.get("ScoreAchievedHardcore")),
                },
            )
        })
        .collect();
    let recent_achievements = children(doc.get("RecentAchievements"))
        .into_iter()
        .map(|game| {
            let achievements = children(game)
                .into_iter()
                .map(|recent| RecentAchievement {
                    id: loose_text(recent.get("ID")),
                    game_id: loose_text(recent.get("GameID")),
                    game_title: loose_text(recent.get("GameTitle")),
                    description: loose_text(recent.get("Description")),
                    points: loose_text(recent.get("Points")),
                    badge_name: loose_text(recent.get("BadgeName")),
                    is_awarded: loose_text(recent.get("IsAwarded")),
                    date_awarded: loose_text(recent.get("DateAwarded")),
                    hardcore_achieved: loose_text(recent.get("HardcoreAchieved")),
                })
                .collect();
            (game.name().to_vec(), achievements)
        })
        .collect();
    Some(Summary {
        recently_played_count: loose_int(doc.get("RecentlyPlayedCount")),
        member_since: loose_text(doc.get("MemberSince")),
        rich_presence_msg: loose_text(doc.get("RichPresenceMsg")),
        last_game_id: loose_text(doc.get("LastGameID")),
        contrib_count: loose_text(doc.get("ContribCount")),
        contrib_yield: loose_text(doc.get("ContribYield")),
        total_true_points: loose_text(doc.get("TotalTruePoints")),
        total_softcore_points: loose_text(doc.get("TotalSoftcorePoints")),
        total_points: loose_text(doc.get("TotalPoints")),
        permissions: loose_text(doc.get("Permissions")),
        untracked: loose_text(doc.get("Untracked")),
        id: loose_text(doc.get("ID")),
        user_wall_active: loose_text(doc.get("UserWallActive")),
        motto: loose_text(doc.get("Motto")),
        rank: loose_text(doc.get("Rank")),
        total_ranked: loose_text(doc.get("TotalRanked")),
        points: loose_text(doc.get("Points")),
        user_pic: loose_text(doc.get("UserPic")),
        status: loose_text(doc.get("Status")),
        recently_played,
        awarded,
        recent_achievements,
    })
}

pub struct Rank {
    pub score: i32,
    pub softcore_score: i32,
    pub rank: Vec<u8>,
    pub total_ranked: i32,
}

pub fn parse_rank(json: &[u8]) -> Option<Rank> {
    let document = Json::parse(json).ok()?;
    let doc = View::root(&document);
    Some(Rank {
        score: loose_int(doc.get("Score")),
        softcore_score: loose_int(doc.get("SoftcoreScore")),
        rank: loose_text(doc.get("Rank")),
        total_ranked: loose_int(doc.get("TotalRanked")),
    })
}

/// True when the account is right; the text is the token or why it is refused.
pub fn parse_login(json: &[u8], fallback: &[u8]) -> (bool, Vec<u8>) {
    let Ok(document) = Json::parse(json) else {
        return (false, b"Unable to parse response".to_vec());
    };
    let doc = View::root(&document);
    let success = doc.get("Success");
    if !success.exists() {
        return (false, b"Unable to parse response".to_vec());
    }
    if success.is_true() {
        let token = doc.get("Token");
        (
            true,
            if token.is_text() {
                token.text().to_vec()
            } else {
                fallback.to_vec()
            },
        )
    } else {
        let error = doc.get("Error");
        (
            false,
            if error.is_text() {
                error.text().to_vec()
            } else {
                fallback.to_vec()
            },
        )
    }
}

/// The console at RetroAchievements of the first platform of a system that has one.
pub fn console_for(platforms: &[u32]) -> i32 {
    platforms
        .iter()
        .find_map(|platform| platform_services::console(*platform).filter(|id| *id != 0))
        .unwrap_or(0)
}

/// `RC_CONSOLE_ARCADE`.
const ARCADE_CONSOLE: i32 = 27;

/// How the hash of a game file is computed.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum HashPlan {
    /// The console algorithm hashes the file directly.
    File = 0,
    /// The MD5 of the file (or of the only file of its archive).
    Md5 = 1,
    /// Extract the archive, choose the only non-text file, then hash it.
    Archive = 2,
}

/// The hash to compute for a console and a file.
pub fn hash_plan(console_id: i32, from_zip_contents: bool, file_extension: &[u8]) -> HashPlan {
    if console_id == ARCADE_CONSOLE {
        return HashPlan::File;
    }
    if console_id == 0 || platform_services::uses_md5(console_id) {
        return HashPlan::Md5;
    }
    let extension = lower(file_extension);
    if extension != b".zip" && extension != b".7z" {
        return HashPlan::File;
    }
    if from_zip_contents {
        HashPlan::Archive
    } else {
        HashPlan::File
    }
}

/// The only file of an extracted archive that is not a text file, when there is exactly one.
pub fn archive_content_file<'a>(files: &[&'a [u8]]) -> Option<&'a [u8]> {
    let mut found = None;
    for file in files {
        if extension(file, true) == b".txt" {
            continue;
        }
        if found.is_some() {
            return None;
        }
        found = Some(*file);
    }
    found
}

/// The folder where an archive is extracted.
pub fn archive_temp_folder(temp: &[u8], file: &[u8]) -> Vec<u8> {
    crate::path::combine(temp, stem(file))
}

/// The user agent of the RetroAchievements API, from the login of the developer or of the user.
pub fn user_agent(login: &[u8], version: &[u8]) -> Option<Vec<u8>> {
    if login.is_empty() {
        return None;
    }
    let mut key = Vec::new();
    crate::text::extract(login, b"z=", b"&", false, |part| {
        if key.is_empty() {
            key = part.to_vec();
        }
    });
    Some([key.as_slice(), b"/", version].concat())
}

/// The address of a RetroAchievements API method.
pub fn api_url(method: &[u8], login: &[u8], parameters: &[u8]) -> Vec<u8> {
    let start = [
        b"https://retroachievements.org/API/".as_slice(),
        method,
        b".php?",
    ]
    .concat();
    if login.is_empty() {
        [start, parameters.to_vec()].concat()
    } else {
        [start, login.to_vec(), b"&".to_vec(), parameters.to_vec()].concat()
    }
}

/// The name of the player: the one given, or the one of the settings when it is empty.
pub fn username<'a>(given: &'a [u8], setting: &'a [u8]) -> &'a [u8] {
    if given.is_empty() {
        setting
    } else {
        given
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_game_sorts_its_achievements() {
        let game = parse_game(br#"{"ID":"7","Title":"Sonic","Achievements":{"1":{"ID":"a","DisplayOrder":2},"2":{"ID":"b","DisplayOrder":1,"DateEarned":"2024"},"3":{"ID":"c","DisplayOrder":0,"DateEarned":"2024","DateEarnedHardcore":"2024"}}}"#).unwrap();
        assert_eq!(game.id, 7);
        assert_eq!(game.title, b"Sonic");
        let ids: Vec<_> = game.achievements.iter().map(|a| a.id.as_slice()).collect();
        assert_eq!(ids, [b"c"[..].as_ref(), b"b", b"a"]);
        assert!(parse_game(b"{").is_none());
    }

    #[test]
    fn a_summary_reads_its_maps() {
        let summary = parse_summary(br#"{"RecentlyPlayedCount":"2","RecentlyPlayed":[{"Title":"A"}],"Awarded":{"10":{"ScoreAchieved":"5"}},"RecentAchievements":{"10":{"x":{"ID":7}}}}"#).unwrap();
        assert_eq!(summary.recently_played_count, 2);
        assert_eq!(summary.recently_played[0].title, b"A");
        assert_eq!(summary.awarded[0].0, b"10");
        assert_eq!(summary.awarded[0].1.score_achieved, 5);
        assert_eq!(summary.recent_achievements[0].1[0].id, b"7");
    }

    #[test]
    fn rank_and_login() {
        let rank =
            parse_rank(br#"{"Score":"10","SoftcoreScore":2,"Rank":"3","TotalRanked":4}"#).unwrap();
        assert_eq!(
            (
                rank.score,
                rank.softcore_score,
                rank.rank.as_slice(),
                rank.total_ranked
            ),
            (10, 2, b"3".as_slice(), 4)
        );
        assert_eq!(
            parse_login(br#"{"Success":true,"Token":"abc"}"#, b"old"),
            (true, b"abc".to_vec())
        );
        assert_eq!(
            parse_login(br#"{"Success":false,"Error":"bad"}"#, b"old"),
            (false, b"bad".to_vec())
        );
        assert_eq!(
            parse_login(br#"{"Success":true}"#, b"old"),
            (true, b"old".to_vec())
        );
        assert_eq!(
            parse_login(b"{}", b"old"),
            (false, b"Unable to parse response".to_vec())
        );
    }
    #[test]
    fn hash_sources_and_api_addresses() {
        let nintendo = crate::platforms::Platform::SuperNintendo as u32;
        assert_eq!(console_for(&[0, nintendo]), 3);
        assert_eq!(console_for(&[0]), 0);
        assert_eq!(hash_plan(27, false, b".zip"), HashPlan::File);
        assert_eq!(hash_plan(0, false, b".zip"), HashPlan::Md5);
        assert_eq!(hash_plan(4, true, b".zip"), HashPlan::Md5);
        assert_eq!(hash_plan(3, false, b".sfc"), HashPlan::File);
        assert_eq!(hash_plan(3, false, b".ZIP"), HashPlan::File);
        assert_eq!(hash_plan(3, true, b".ZIP"), HashPlan::Archive);
        assert_eq!(hash_plan(3, true, b".7z"), HashPlan::Archive);
        assert_eq!(hash_plan(3, true, b".sfc"), HashPlan::File);
        assert_eq!(
            archive_content_file(&[b"/a.txt", b"/b.bin", b"/c.txt"]),
            Some(&b"/b.bin"[..])
        );
        assert_eq!(archive_content_file(&[b"/a.bin", b"/b.bin"]), None);
        assert_eq!(archive_content_file(&[b"/a.txt"]), None);
        assert_eq!(archive_temp_folder(b"/tmp", b"/roms/a.zip"), b"/tmp/a");
        assert_eq!(user_agent(b"", b"1.0"), None);
        assert_eq!(
            user_agent(b"u=me&z=dev&a=1", b"1.0"),
            Some(b"dev/1.0".to_vec())
        );
        assert_eq!(user_agent(b"u=me", b"1.0"), Some(b"/1.0".to_vec()));
        assert_eq!(
            api_url(b"M", b"z=d", b"u=x"),
            b"https://retroachievements.org/API/M.php?z=d&u=x"
        );
        assert_eq!(
            api_url(b"M", b"", b"u=x"),
            b"https://retroachievements.org/API/M.php?u=x"
        );
        assert_eq!(username(b"", b"setting"), b"setting");
        assert_eq!(username(b"given", b"setting"), b"given");
    }
}
