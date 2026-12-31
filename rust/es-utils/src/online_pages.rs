//! The pages of ES-ONLINE: avatars and colours of the profiles, the filters of genres, the home, the
//! profile, the key and the states of the services.

use crate::animation::mix_colors;
use crate::online_versus::RankingFormat;
use crate::settings_page::{tr, Label};
use crate::text::{self, until_zero};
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

const AVATARS: [&str; 12] = [
    "ninja", "boxer", "karateka", "punk", "pirate", "monk", "wrestler", "robot", "alien",
    "skeleton", "cat", "knight",
];

pub fn avatar_name(avatar: usize) -> &'static str {
    AVATARS.get(avatar).copied().unwrap_or("")
}

pub fn avatar_find(name: &[u8]) -> usize {
    AVATARS
        .iter()
        .position(|avatar| avatar.as_bytes() == name)
        .unwrap_or(0)
}

pub fn avatar_file(name: &[u8]) -> Vec<u8> {
    if !AVATARS.iter().any(|avatar| avatar.as_bytes() == name) {
        return Vec::new();
    }
    [b":/online/".as_slice(), name, b".png"].concat()
}

pub const AVATAR_LABELS: [Label; 12] = [
    tr("NINJA"),
    tr("BOXER"),
    tr("KARATEKA"),
    tr("PUNK"),
    tr("PIRATE"),
    tr("MONK"),
    tr("WRESTLER"),
    tr("ROBOT"),
    tr("ALIEN"),
    tr("SKELETON"),
    tr("CAT"),
    tr("KNIGHT"),
];

const COLORS: [u32; 6] = [
    0x4F74_EEFF,
    0xE23B_43FF,
    0x1FA8_9AFF,
    0xF2B8_4BFF,
    0x8A4F_D0FF,
    0x5C62_75FF,
];

pub fn profile_color(value: i32) -> usize {
    value.clamp(0, COLORS.len() as i32 - 1) as usize
}

pub fn profile_background(color: usize) -> u32 {
    COLORS.get(color).copied().unwrap_or(COLORS[0])
}

pub fn profile_color_count() -> usize {
    COLORS.len()
}

/// The filter of genres of a page: all of them, then those that a game has.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Filter {
    games: Vec<Vec<u8>>,
    genres: Vec<Vec<u8>>,
    chosen: usize,
}

impl Filter {
    pub fn new(games: Vec<Vec<u8>>) -> Self {
        let mut genres = vec![Vec::new()];
        for genre in [b"fight".as_slice(), b"race", b"action"] {
            if games.iter().any(|game| game == genre) {
                genres.push(genre.to_vec());
            }
        }
        Self {
            games,
            genres,
            chosen: 0,
        }
    }

    pub fn genre_count(&self) -> usize {
        self.genres.len()
    }

    pub fn genre(&self, index: usize) -> &[u8] {
        self.genres.get(index).map_or(&[], Vec::as_slice)
    }

    pub fn chosen(&self) -> usize {
        self.chosen
    }

    pub fn is_useful(&self) -> bool {
        self.genres.len() > 2
    }

    pub fn choose(&mut self, genre: usize) {
        self.chosen = genre.min(self.genres.len() - 1);
    }

    pub fn next(&self, step: i32) -> usize {
        let count = self.genres.len() as i32;
        (self.chosen as i32 + step).rem_euclid(count) as usize
    }

    pub fn shows(&self, game: usize) -> bool {
        self.chosen == 0
            || self
                .games
                .get(game)
                .is_some_and(|game| game == &self.genres[self.chosen])
    }

    pub fn shown(&self) -> Vec<usize> {
        (0..self.games.len())
            .filter(|game| self.shows(*game))
            .collect()
    }
}

/// The label of a genre at the top of a page.
pub fn genre_name(genre: &[u8]) -> Label {
    match genre {
        b"fight" => tr("FIGHTING"),
        b"race" => tr("RACING"),
        b"action" => tr("ACTION"),
        _ => tr("ALL KINDS"),
    }
}

fn host(url: &[u8]) -> &[u8] {
    let rest = match text::find(url, b"://", 0) {
        Some(scheme) => &url[scheme + 3..],
        None => url,
    };
    match rest.iter().position(|byte| *byte == b'/') {
        Some(slash) => &rest[..slash],
        None => rest,
    }
}

/// How the service of ES-ONLINE is set: the player, or nothing.
pub fn service_online(has_profile: bool, name: &[u8], friend_code: &[u8], out: Out) {
    if !has_profile {
        say(out, tr("NOT CONFIGURED"));
        return;
    }
    put(out, name);
    put(out, " · ".as_bytes());
    put(out, friend_code);
}

/// The game server of the challenges, as its address shows it.
pub fn service_challenges(url: &[u8], out: Out) {
    let url = text::trim(until_zero(url));
    let host = host(url);
    if host.is_empty() {
        say(out, tr("NOT CONFIGURED"));
    } else {
        put(out, host);
    }
}

pub fn service_achievements(username: &[u8], enabled: bool, out: Out) {
    let player = text::trim(until_zero(username));
    if player.is_empty() {
        say(out, tr("NOT CONFIGURED"));
    } else if enabled {
        put(out, player);
    } else {
        say(out, tr("DISABLED"));
    }
}

pub fn service_netplay(enabled: bool, out: Out) {
    say(
        out,
        if enabled {
            tr("ENABLED")
        } else {
            tr("DISABLED")
        },
    );
}

pub fn service_romm(url: &[u8], enabled: bool, paired: bool, username: &[u8], out: Out) {
    if url.is_empty() {
        say(out, tr("NOT CONFIGURED"));
    } else if !enabled {
        say(out, tr("DISABLED"));
    } else if !paired {
        say(out, tr("NOT PAIRED"));
    } else if username.is_empty() {
        say(out, tr("PAIRED"));
    } else {
        say(out, tr("PAIRED AS"));
        put(out, b" ");
        put(out, username);
    }
}

/// The four panels of the home.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum PanelKind {
    Versus,
    Coop,
    Challenges,
    Profile,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PanelInfo {
    pub kind: PanelKind,
    pub name: Label,
    pub details: Label,
    pub color: u32,
}

pub const PANELS: [PanelInfo; 4] = [
    PanelInfo {
        kind: PanelKind::Versus,
        name: tr("VERSUS"),
        details: tr("One against one, fights and races"),
        color: 0xE23B_43FF,
    },
    PanelInfo {
        kind: PanelKind::Coop,
        name: tr("CO-OP"),
        details: tr("Two players, on the same side"),
        color: 0x1FA8_9AFF,
    },
    PanelInfo {
        kind: PanelKind::Challenges,
        name: tr("CHALLENGES"),
        details: tr("One credit, the best score"),
        color: 0xF2B8_4BFF,
    },
    PanelInfo {
        kind: PanelKind::Profile,
        name: tr("PROFILE"),
        details: tr("Your name and your avatar"),
        color: 0x4F74_EEFF,
    },
];

pub fn home_move(cursor: usize, x: i32, y: i32, count: usize) -> usize {
    if count == 0 {
        return 0;
    }
    (cursor as i32 + x + y).rem_euclid(count as i32) as usize
}

/// Advances the opening of the chosen panel and the closing of the others.
pub fn home_openness_update(openness: &mut [f32], cursor: usize, delta: i32) {
    let step = delta as f32 / 180.0;
    for (index, value) in openness.iter_mut().enumerate() {
        let change = if index == cursor { step } else { -step };
        *value = (*value + change).clamp(0.0, 1.0);
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ProfilePlace {
    Name,
    Key,
    Avatars,
    Colors,
    Save,
}

pub fn profile_initial_place(name_empty: bool) -> ProfilePlace {
    if name_empty {
        ProfilePlace::Name
    } else {
        ProfilePlace::Avatars
    }
}

pub fn profile_after_name(cleaned: &[u8], place: ProfilePlace) -> ProfilePlace {
    if cleaned.is_empty() {
        place
    } else {
        ProfilePlace::Avatars
    }
}

pub fn profile_can_save(name: &[u8]) -> bool {
    !name.is_empty()
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ProfileChoice {
    TypeName,
    OpenKey,
    Colors,
    SavePlace,
    Save,
}

pub fn profile_choose(place: ProfilePlace) -> ProfileChoice {
    match place {
        ProfilePlace::Name => ProfileChoice::TypeName,
        ProfilePlace::Key => ProfileChoice::OpenKey,
        ProfilePlace::Avatars => ProfileChoice::Colors,
        ProfilePlace::Colors => ProfileChoice::SavePlace,
        ProfilePlace::Save => ProfileChoice::Save,
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ProfileMove {
    pub place: ProfilePlace,
    pub avatar: usize,
    pub color: usize,
}

const COLUMNS: i32 = 4;

pub fn profile_move(
    mut place: ProfilePlace,
    mut avatar: usize,
    mut color: usize,
    x: i32,
    y: i32,
    avatar_count: usize,
    color_count: usize,
) -> ProfileMove {
    match place {
        ProfilePlace::Name | ProfilePlace::Key => {
            if x > 0 {
                place = if place == ProfilePlace::Key {
                    ProfilePlace::Colors
                } else {
                    ProfilePlace::Avatars
                };
            } else if y != 0 {
                place = if y > 0 {
                    ProfilePlace::Key
                } else {
                    ProfilePlace::Name
                };
            }
        }
        ProfilePlace::Avatars => {
            let at = avatar as i32;
            let count = avatar_count as i32;
            let column = at % COLUMNS + x;
            let next = at + x + y * COLUMNS;
            if column < 0 {
                place = ProfilePlace::Name;
            } else if next >= count && y > 0 {
                place = ProfilePlace::Colors;
            } else if column < COLUMNS && next >= 0 && next < count {
                avatar = next as usize;
            }
        }
        ProfilePlace::Colors => {
            let next = color as i32 + x;
            if y < 0 {
                place = ProfilePlace::Avatars;
            } else if next < 0 {
                place = ProfilePlace::Key;
            } else if next >= color_count as i32 {
                place = ProfilePlace::Save;
            } else {
                color = next as usize;
            }
        }
        ProfilePlace::Save => {
            if x < 0 {
                place = ProfilePlace::Colors;
            } else if y < 0 {
                place = ProfilePlace::Avatars;
            }
        }
    }
    ProfileMove {
        place,
        avatar,
        color,
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum KeyActionKind {
    Type,
    Replace,
    Delete,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct KeyActionInfo {
    pub kind: KeyActionKind,
    pub name: Label,
    pub details: Label,
}

pub fn key_actions(has_profile: bool) -> Vec<KeyActionInfo> {
    let mut actions = vec![KeyActionInfo {
        kind: KeyActionKind::Type,
        name: tr("TYPE MY KEY"),
        details: tr("You already have a profile on another computer"),
    }];
    if has_profile {
        actions.push(KeyActionInfo {
            kind: KeyActionKind::Replace,
            name: tr("REPLACE MY KEY"),
            details: tr("Somebody else may know it"),
        });
        actions.push(KeyActionInfo {
            kind: KeyActionKind::Delete,
            name: tr("DELETE MY PROFILE"),
            details: tr("From the server and from this computer"),
        });
    }
    actions
}

pub fn key_move(cursor: usize, y: i32, count: usize) -> usize {
    if count == 0 {
        return 0;
    }
    (cursor as i32 + y).clamp(0, count as i32 - 1) as usize
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum KeyUse {
    Invalid,
    Use,
    Confirm,
}

pub fn key_use(cleaned: &[u8], own_key: &[u8], has_profile: bool) -> KeyUse {
    if cleaned.is_empty() {
        KeyUse::Invalid
    } else if cleaned == own_key || !has_profile {
        KeyUse::Use
    } else {
        KeyUse::Confirm
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Message {
    MissingName,
    InvalidKey,
    ConfirmUseKey,
    ConfirmDeleteProfile,
    ConfirmReplaceKey,
    NewKey,
}

pub fn message(message: Message) -> Label {
    match message {
        Message::MissingName => tr("CHOOSE A NAME FIRST: 3 TO 12 LETTERS OR DIGITS."),
        Message::InvalidKey => tr("This is not a key. It has 20 letters or digits."),
        Message::ConfirmUseKey => tr(
            "The key shown on this page will be replaced. Without a copy of it, its profile is lost. Continue?",
        ),
        Message::ConfirmDeleteProfile => tr(
            "Your name, your avatar, your friend code and your key will be deleted. This cannot be undone. Continue?",
        ),
        Message::ConfirmReplaceKey => tr(
            "You keep your ranking, with a new key and a new friend code. The old key will not work anymore. Continue?",
        ),
        Message::NewKey => tr(
            "Here is your new key. Write it down, and type it on your other computers.",
        ),
    }
}

/// A rectangle of an online page, in the 1920 x 1080 coordinates of `OnlineCanvas`.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Area {
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
}

impl Area {
    pub fn inside(self, margin: f32) -> Self {
        Self {
            x: self.x + margin,
            y: self.y + margin,
            w: self.w - 2.0 * margin,
            h: self.h - 2.0 * margin,
        }
    }
}

fn between(closed: f32, open: f32, openness: f32) -> f32 {
    closed + (open - closed) * openness
}

fn smooth(value: f32) -> f32 {
    value * value * (3.0 - 2.0 * value)
}

pub const GROUND: u32 = 0x0B0C_10FF;

/// How the details of a panel of the home are shown.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum DetailsKind {
    None,
    Closed,
    Open,
}

/// The place and the sizes of everything that one panel of the home draws.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct HomePanel {
    pub area: Area,
    pub body: Area,
    pub openness: f32,
    pub shade: u32,
    pub picture: Area,
    pub margin: f32,
    pub room: f32,
    pub name: Area,
    pub name_size: f32,
    pub is_open: bool,
    pub details_kind: DetailsKind,
    pub details: Area,
    pub details_size: f32,
    pub waiting_shown: bool,
    pub waiting_dot: Area,
    pub waiting_text: Area,
}

/// The panels of the home of ES-ONLINE: the chosen one takes the most room, and every one fills the screen.
pub fn home_panels(
    screen: Area,
    colors: &[u32],
    openness: &[f32],
    has_waiting: bool,
) -> Vec<HomePanel> {
    let count = colors.len().min(openness.len());
    if count == 0 {
        return Vec::new();
    }
    let widths: Vec<f32> = openness[..count]
        .iter()
        .map(|value| between(360.0, 840.0, smooth(*value)))
        .collect();
    let total: f32 = widths.iter().sum();
    let ratio = screen.w / total;
    let mut left = screen.x;
    let mut panels = Vec::with_capacity(count);
    for index in 0..count {
        let width = widths[index] * ratio;
        let area = Area {
            x: left,
            y: screen.y,
            w: width,
            h: screen.h,
        };
        left += width;
        let value = smooth(openness[index]);
        let shade = mix_colors(colors[index], GROUND, between(0.45, 0.0, value));
        let floor = 690.0 - 30.0;
        let body = Area {
            x: area.x,
            y: area.y,
            w: area.w,
            h: floor - area.y,
        };
        let picture_width = between(270.0, 640.0, value);
        let picture_height = between(260.0, 400.0, value);
        let picture = Area {
            x: area.x + (area.w - picture_width) / 2.0,
            y: floor - picture_height,
            w: picture_width,
            h: picture_height,
        };
        let margin = between(30.0, 80.0, value);
        let room = area.w - 2.0 * margin;
        let is_open = value > 0.5;
        let name_size = if is_open { 110.0 } else { 46.0 };
        let name = Area {
            x: area.x + margin,
            y: 690.0,
            w: room,
            h: if is_open { 130.0 } else { 60.0 },
        };
        let (details_kind, details, details_size) = if value == 0.0 {
            (
                DetailsKind::Closed,
                Area {
                    x: area.x + margin,
                    y: 754.0,
                    w: room,
                    h: 90.0,
                },
                29.0,
            )
        } else if value == 1.0 {
            (
                DetailsKind::Open,
                Area {
                    x: area.x + margin,
                    y: 828.0,
                    w: room,
                    h: 50.0,
                },
                38.0,
            )
        } else {
            (DetailsKind::None, Area::default(), 0.0)
        };
        let waiting_shown = index == 0 && has_waiting && value == 1.0;
        let waiting_dot = if waiting_shown {
            Area {
                x: area.x + margin,
                y: 898.0,
                w: 20.0,
                h: 20.0,
            }
        } else {
            Area::default()
        };
        let waiting_text = if waiting_shown {
            Area {
                x: area.x + margin + 36.0,
                y: 886.0,
                w: room - 36.0,
                h: 44.0,
            }
        } else {
            Area::default()
        };
        panels.push(HomePanel {
            area,
            body,
            openness: value,
            shade,
            picture,
            margin,
            room,
            name,
            name_size,
            is_open,
            details_kind,
            details,
            details_size,
            waiting_shown,
            waiting_dot,
            waiting_text,
        });
    }
    panels
}

/// The place of the avatar `index` in the grid of the profile page.
pub fn profile_avatar_area(index: usize) -> Area {
    let column = (index % 4) as f32;
    let line = (index / 4) as f32;
    Area {
        x: 720.0 + column * 284.0,
        y: 150.0 + line * 234.0,
        w: 268.0,
        h: 220.0,
    }
}

pub fn profile_avatar_sprite(index: usize) -> Area {
    let area = profile_avatar_area(index);
    Area {
        x: area.x,
        y: area.y + 14.0,
        w: area.w,
        h: 152.0,
    }
}

pub fn profile_avatar_label(index: usize) -> Area {
    let area = profile_avatar_area(index);
    Area {
        x: area.x + 10.0,
        y: area.y + 168.0,
        w: area.w - 20.0,
        h: 46.0,
    }
}

pub fn profile_color_area(index: usize) -> Area {
    Area {
        x: 890.0 + index as f32 * 100.0,
        y: 866.0,
        w: 80.0,
        h: 64.0,
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct ColorAreas {
    pub inner: Area,
    pub frame: Area,
}

pub fn profile_color_areas(index: usize, is_chosen: bool) -> ColorAreas {
    let area = profile_color_area(index);
    ColorAreas {
        inner: area.inside(if is_chosen { 2.0 } else { 0.0 }),
        frame: area.inside(-6.0),
    }
}

pub fn key_action_area(index: usize) -> Area {
    Area {
        x: 460.0,
        y: 650.0 + index as f32 * 124.0,
        w: 1000.0,
        h: 108.0,
    }
}

/// A line of the ranking of a game, `index` from the first one that is seen.
pub fn ranking_line_area(index: usize) -> Area {
    Area {
        x: 80.0,
        y: 170.0 + index as f32 * (84.0 + 10.0),
        w: 1096.0,
        h: 84.0,
    }
}

pub fn ranking_place_format(missing: i64) -> RankingFormat {
    if missing == 1 {
        RankingFormat::MatchBeforeOne
    } else {
        RankingFormat::MatchBeforeMany
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ChallengeButton {
    MissingGame,
    Play,
    Over,
}

pub fn challenge_button(has_game: bool, is_running: bool) -> ChallengeButton {
    if !has_game {
        ChallengeButton::MissingGame
    } else if is_running {
        ChallengeButton::Play
    } else {
        ChallengeButton::Over
    }
}

pub fn challenge_row_area(index: usize) -> Area {
    Area {
        x: 790.0,
        y: 170.0 + 96.0 + index as f32 * 64.0,
        w: 1010.0,
        h: 58.0,
    }
}

pub fn challenge_result_x(index: usize) -> f32 {
    790.0 + index as f32 * 345.0
}

/// The card of a game of the page of Versus, `place` from the first one that is seen.
pub fn versus_card_area(place: usize) -> Area {
    let column = (place % 3) as f32;
    let line = (place / 3) as f32;
    Area {
        x: 80.0 + column * (352.0 + 20.0),
        y: 170.0 + line * (362.0 + 20.0),
        w: 352.0,
        h: 362.0,
    }
}

/// The action `index` of the list of the details of the page of Versus.
pub fn versus_action_area(details: Area, index: usize, count: usize) -> Area {
    let top = details.y + details.h - 24.0 - count as f32 * 111.0;
    Area {
        x: details.x + 40.0,
        y: top + index as f32 * 111.0,
        w: details.w - 80.0,
        h: 101.0,
    }
}

/// Whether a player who cannot change the settings sees the page of the services.
pub fn services_allowed(is_kid: bool, is_kiosk: bool) -> bool {
    !is_kid && !is_kiosk
}

/// What puts an online account in the name of the menu entry of the main menu.
pub fn main_menu_marker(
    online_enabled: bool,
    achievements_menu: bool,
    achievements_global: bool,
    username: &[u8],
) -> Vec<u8> {
    let mut marker = if online_enabled {
        b"o".to_vec()
    } else {
        Vec::new()
    };
    if achievements_menu && achievements_global {
        marker.extend_from_slice(username);
    }
    marker
}

pub mod service_flag {
    pub const ONLINE: u8 = 1;
    pub const CHALLENGES: u8 = 2;
    pub const ACHIEVEMENTS: u8 = 4;
    pub const NETPLAY: u8 = 8;
    pub const ROMM: u8 = 16;
    pub const SCRAPER: u8 = 32;
}

/// Which accounts and services the page offers.
pub fn services_mask(
    has_achievements_script: bool,
    has_netplay_script: bool,
    netplay_activated: bool,
) -> u8 {
    let mut mask = service_flag::ONLINE | service_flag::CHALLENGES;
    if has_achievements_script {
        mask |= service_flag::ACHIEVEMENTS;
    }
    if netplay_activated && has_netplay_script {
        mask |= service_flag::NETPLAY;
    }
    mask | service_flag::ROMM | service_flag::SCRAPER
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

    #[test]
    fn avatars_and_colors() {
        assert_eq!(avatar_name(0), "ninja");
        assert_eq!(avatar_name(11), "knight");
        assert_eq!(avatar_name(12), "");
        assert_eq!(avatar_find(b"cat"), 10);
        assert_eq!(avatar_find(b"unknown"), 0);
        assert_eq!(avatar_file(b"robot"), b":/online/robot.png");
        assert!(avatar_file(b"../robot").is_empty());
        assert_eq!(AVATAR_LABELS.len(), 12);
        assert_eq!(profile_color(-3), 0);
        assert_eq!(profile_color(99), 5);
        assert_eq!(profile_color_count(), 6);
        assert_eq!(profile_background(1), 0xE23B_43FF);
        assert_eq!(profile_background(99), 0x4F74_EEFF);
    }

    #[test]
    fn the_genres_filter_the_games() {
        let games = vec![
            b"fight".to_vec(),
            b"race".to_vec(),
            b"action".to_vec(),
            b"fight".to_vec(),
            b"other".to_vec(),
        ];
        let mut filter = Filter::new(games);
        assert_eq!(
            (0..filter.genre_count())
                .map(|i| filter.genre(i).to_vec())
                .collect::<Vec<_>>(),
            [
                b"".to_vec(),
                b"fight".to_vec(),
                b"race".to_vec(),
                b"action".to_vec()
            ]
        );
        assert!(filter.is_useful());
        assert_eq!(filter.shown(), [0, 1, 2, 3, 4]);
        filter.choose(1);
        assert_eq!(filter.shown(), [0, 3]);
        assert!(filter.shows(0) && !filter.shows(1));
        assert_eq!(filter.next(1), 2);
        assert_eq!(filter.next(-1), 0);
        filter.choose(99);
        assert_eq!(filter.chosen(), 3);
        assert_eq!(filter.next(1), 0);
        let simple = Filter::new(vec![b"fight".to_vec()]);
        assert!(!simple.is_useful());
        assert_eq!(simple.genre_count(), 2);
        assert!(Filter::new(vec![]).chosen() == 0);
        assert_eq!(genre_name(b"fight"), tr("FIGHTING"));
        assert_eq!(genre_name(b"race"), tr("RACING"));
        assert_eq!(genre_name(b"action"), tr("ACTION"));
        assert_eq!(genre_name(b"other"), tr("ALL KINDS"));
    }

    #[test]
    fn the_states_of_the_services() {
        assert_eq!(
            text(|out| service_online(false, b"ann", b"code", out)),
            b"NOT CONFIGURED"
        );
        assert_eq!(
            text(|out| service_online(true, b"ann", b"code", out)),
            "ann · code".as_bytes()
        );
        assert_eq!(
            text(|out| service_challenges(b"  https://scores.example.org/es  ", out)),
            b"scores.example.org"
        );
        assert_eq!(
            text(|out| service_challenges(b"/only/path", out)),
            b"NOT CONFIGURED"
        );
        assert_eq!(text(|out| service_challenges(b"", out)), b"NOT CONFIGURED");
        assert_eq!(
            text(|out| service_challenges(b"host.example", out)),
            b"host.example"
        );
        assert_eq!(
            text(|out| service_achievements(b"  ann  ", true, out)),
            b"ann"
        );
        assert_eq!(
            text(|out| service_achievements(b"ann", false, out)),
            b"DISABLED"
        );
        assert_eq!(
            text(|out| service_achievements(b"   ", true, out)),
            b"NOT CONFIGURED"
        );
        assert_eq!(text(|out| service_netplay(true, out)), b"ENABLED");
        assert_eq!(text(|out| service_netplay(false, out)), b"DISABLED");
        assert_eq!(
            text(|out| service_romm(b"", true, true, b"ann", out)),
            b"NOT CONFIGURED"
        );
        assert_eq!(
            text(|out| service_romm(b"url", false, true, b"ann", out)),
            b"DISABLED"
        );
        assert_eq!(
            text(|out| service_romm(b"url", true, true, b"ann", out)),
            b"PAIRED AS ann"
        );
        assert_eq!(
            text(|out| service_romm(b"url", true, false, b"ann", out)),
            b"NOT PAIRED"
        );
    }

    #[test]
    fn the_home_moves_and_opens() {
        assert_eq!(PANELS.len(), 4);
        assert_eq!(PANELS[0].kind, PanelKind::Versus);
        assert_eq!(PANELS[2].name, tr("CHALLENGES"));
        assert_eq!(PANELS[3].color, 0x4F74_EEFF);
        assert_eq!(home_move(0, -1, 0, 4), 3);
        assert_eq!(home_move(3, 1, 0, 4), 0);
        assert_eq!(home_move(0, 0, -1, 4), 3);
        assert_eq!(home_move(0, 0, 0, 0), 0);
        let mut openness = [0.0, 1.0, 0.0];
        home_openness_update(&mut openness, 0, 90);
        assert_eq!(openness, [0.5, 0.5, 0.0]);
        home_openness_update(&mut openness, 0, 1000);
        assert_eq!(openness, [1.0, 0.0, 0.0]);
    }

    #[test]
    fn the_profile_navigation() {
        assert_eq!(profile_initial_place(true), ProfilePlace::Name);
        assert_eq!(profile_initial_place(false), ProfilePlace::Avatars);
        assert_eq!(
            profile_after_name(b"ann", ProfilePlace::Name),
            ProfilePlace::Avatars
        );
        assert_eq!(
            profile_after_name(b"", ProfilePlace::Name),
            ProfilePlace::Name
        );
        assert!(profile_can_save(b"ann") && !profile_can_save(b""));
        assert_eq!(profile_choose(ProfilePlace::Name), ProfileChoice::TypeName);
        assert_eq!(profile_choose(ProfilePlace::Key), ProfileChoice::OpenKey);
        assert_eq!(profile_choose(ProfilePlace::Avatars), ProfileChoice::Colors);
        assert_eq!(
            profile_choose(ProfilePlace::Colors),
            ProfileChoice::SavePlace
        );
        assert_eq!(profile_choose(ProfilePlace::Save), ProfileChoice::Save);

        assert_eq!(
            profile_move(ProfilePlace::Name, 0, 0, 1, 0, 12, 6),
            ProfileMove {
                place: ProfilePlace::Avatars,
                avatar: 0,
                color: 0
            }
        );
        assert_eq!(
            profile_move(ProfilePlace::Key, 0, 0, 1, 0, 12, 6).place,
            ProfilePlace::Colors
        );
        assert_eq!(
            profile_move(ProfilePlace::Name, 0, 0, 0, 1, 12, 6).place,
            ProfilePlace::Key
        );
        assert_eq!(
            profile_move(ProfilePlace::Name, 0, 0, 0, -1, 12, 6).place,
            ProfilePlace::Name
        );
        assert_eq!(
            profile_move(ProfilePlace::Avatars, 0, 0, -1, 0, 12, 6).place,
            ProfilePlace::Name
        );
        assert_eq!(
            profile_move(ProfilePlace::Avatars, 9, 0, 0, 1, 12, 6).place,
            ProfilePlace::Colors
        );
        assert_eq!(
            profile_move(ProfilePlace::Avatars, 2, 0, 1, 0, 12, 6).avatar,
            3
        );
        assert_eq!(
            profile_move(ProfilePlace::Avatars, 2, 0, 0, 1, 12, 6).avatar,
            6
        );
        assert_eq!(
            profile_move(ProfilePlace::Colors, 0, 0, 0, -1, 12, 6).place,
            ProfilePlace::Avatars
        );
        assert_eq!(
            profile_move(ProfilePlace::Colors, 0, 0, -1, 0, 12, 6).place,
            ProfilePlace::Key
        );
        assert_eq!(
            profile_move(ProfilePlace::Colors, 0, 5, 1, 0, 12, 6).place,
            ProfilePlace::Save
        );
        assert_eq!(
            profile_move(ProfilePlace::Colors, 0, 2, 1, 0, 12, 6).color,
            3
        );
        assert_eq!(
            profile_move(ProfilePlace::Save, 0, 0, -1, 0, 12, 6).place,
            ProfilePlace::Colors
        );
        assert_eq!(
            profile_move(ProfilePlace::Save, 0, 0, 0, -1, 12, 6).place,
            ProfilePlace::Avatars
        );
    }

    #[test]
    fn the_actions_and_messages_of_the_key() {
        assert_eq!(key_actions(false).len(), 1);
        assert_eq!(key_actions(true).len(), 3);
        let actions = key_actions(true);
        assert_eq!(actions[0].kind, KeyActionKind::Type);
        assert_eq!(actions[1].name, tr("REPLACE MY KEY"));
        assert_eq!(actions[2].kind, KeyActionKind::Delete);
        assert_eq!(key_move(0, -1, 3), 0);
        assert_eq!(key_move(2, 1, 3), 2);
        assert_eq!(key_move(0, 1, 3), 1);
        assert_eq!(key_move(0, 0, 0), 0);
        assert_eq!(key_use(b"", b"own", true), KeyUse::Invalid);
        assert_eq!(key_use(b"own", b"own", true), KeyUse::Use);
        assert_eq!(key_use(b"other", b"own", false), KeyUse::Use);
        assert_eq!(key_use(b"other", b"own", true), KeyUse::Confirm);
        assert_eq!(
            message(Message::InvalidKey),
            tr("This is not a key. It has 20 letters or digits.")
        );
        assert_eq!(
            message(Message::NewKey),
            tr("Here is your new key. Write it down, and type it on your other computers.")
        );
        assert_eq!(
            message(Message::MissingName),
            tr("CHOOSE A NAME FIRST: 3 TO 12 LETTERS OR DIGITS.")
        );
    }
}

#[cfg(test)]
mod layout_tests {
    use super::*;

    const SCREEN: Area = Area {
        x: 0.0,
        y: 0.0,
        w: 1920.0,
        h: 1080.0,
    };
    const RED: u32 = 0xE23B_43FF;
    const TEAL: u32 = 0x1FA8_9AFF;
    const AMBER: u32 = 0xF2B8_4BFF;
    const BLUE: u32 = 0x4F74_EEFF;

    #[test]
    fn the_home_panels_share_the_width_by_their_opening() {
        let panels = home_panels(
            SCREEN,
            &[RED, TEAL, AMBER, BLUE],
            &[1.0, 0.0, 0.0, 0.0],
            true,
        );
        assert_eq!(panels.len(), 4);
        // The open one takes 840 of 1920, the three closed ones share the rest equally
        assert_eq!(panels[0].area.x, 0.0);
        assert_eq!(panels[0].area.w, 1920.0 * 840.0 / (840.0 + 3.0 * 360.0));
        assert_eq!(panels[0].area.y, 0.0);
        assert_eq!(panels[0].area.h, 1080.0);
        assert_eq!(panels[0].shade, RED);
        assert_eq!(panels[0].body.h, 660.0);
        assert_eq!(
            panels[0].picture,
            Area {
                x: (panels[0].area.w - 640.0) / 2.0,
                y: 260.0,
                w: 640.0,
                h: 400.0
            }
        );
        assert_eq!(panels[0].margin, 80.0);
        assert_eq!(panels[0].room, panels[0].area.w - 160.0);
        assert_eq!(panels[0].name_size, 110.0);
        assert!(panels[0].is_open);
        assert_eq!(panels[0].details_kind, DetailsKind::Open);
        assert_eq!(panels[0].details.y, 828.0);
        assert!(panels[0].waiting_shown);
        assert_eq!(panels[0].waiting_dot.y, 898.0);
        assert!(!panels[1].waiting_shown);

        let closed = &panels[1];
        assert_eq!(closed.openness, 0.0);
        assert_eq!(closed.details_kind, DetailsKind::Closed);
        assert_eq!(closed.name_size, 46.0);
        assert_eq!(closed.name.h, 60.0);
        assert_eq!(closed.picture.w, 270.0);
        assert_eq!(closed.picture.h, 260.0);
        assert_eq!(closed.margin, 30.0);
        assert_eq!(closed.details.y, 754.0);
        assert_eq!(closed.shade, mix_colors(TEAL, GROUND, 0.45));
        let sum: f32 = panels.iter().map(|panel| panel.area.w).sum();
        assert!((sum - 1920.0).abs() < 0.01);
    }

    #[test]
    fn a_panel_between_open_and_closed_hides_its_details() {
        let panels = home_panels(SCREEN, &[RED, TEAL], &[0.5, 0.25], true);
        assert_eq!(panels[0].openness, 0.5);
        assert_eq!(panels[0].details_kind, DetailsKind::None);
        assert!(!panels[0].is_open);
        assert_eq!(panels[0].name_size, 46.0);
        assert_eq!(panels[0].picture.w, 455.0);
        assert_eq!(panels[0].margin, 55.0);
        assert_eq!(panels[0].shade, mix_colors(RED, GROUND, 0.45 * 0.5));
        assert!(!panels[0].waiting_shown);
        assert_eq!(panels[1].openness, 0.25 * 0.25 * (3.0 - 0.5));
        assert_eq!(panels[1].details_kind, DetailsKind::None);
        assert!(home_panels(SCREEN, &[], &[], true).is_empty());
        let no_waiting = home_panels(SCREEN, &[RED], &[1.0], false);
        assert!(!no_waiting[0].waiting_shown);
    }

    #[test]
    fn the_profile_grid_and_the_keys_keep_their_places() {
        let first = profile_avatar_area(0);
        assert_eq!(
            (first.x, first.y, first.w, first.h),
            (720.0, 150.0, 268.0, 220.0)
        );
        let last = profile_avatar_area(11);
        assert_eq!((last.x, last.y), (720.0 + 3.0 * 284.0, 150.0 + 2.0 * 234.0));
        assert_eq!(profile_avatar_sprite(5).y, last.y - 234.0 + 14.0);
        assert_eq!(profile_avatar_label(0).x, 730.0);
        assert_eq!(profile_avatar_label(0).w, 248.0);
        let color = profile_color_area(2);
        assert_eq!(
            (color.x, color.y, color.w, color.h),
            (1090.0, 866.0, 80.0, 64.0)
        );
        let chosen = profile_color_areas(2, true);
        assert_eq!(chosen.inner.inside(0.0), color.inside(2.0));
        assert_eq!(chosen.frame, color.inside(-6.0));
        assert_eq!(profile_color_areas(2, false).inner, color);
        assert_eq!(
            key_action_area(2),
            Area {
                x: 460.0,
                y: 898.0,
                w: 1000.0,
                h: 108.0
            }
        );
    }

    #[test]
    fn the_ranking_challenges_and_versus_place_their_lines() {
        assert_eq!(
            ranking_line_area(3),
            Area {
                x: 80.0,
                y: 170.0 + 3.0 * 94.0,
                w: 1096.0,
                h: 84.0
            }
        );
        assert_eq!(ranking_place_format(1), RankingFormat::MatchBeforeOne);
        assert_eq!(ranking_place_format(0), RankingFormat::MatchBeforeMany);
        assert_eq!(ranking_place_format(2), RankingFormat::MatchBeforeMany);
        assert_eq!(challenge_button(false, true), ChallengeButton::MissingGame);
        assert_eq!(challenge_button(true, true), ChallengeButton::Play);
        assert_eq!(challenge_button(true, false), ChallengeButton::Over);
        assert_eq!(
            challenge_row_area(2),
            Area {
                x: 790.0,
                y: 394.0,
                w: 1010.0,
                h: 58.0
            }
        );
        assert_eq!(challenge_result_x(2), 790.0 + 690.0);
        assert_eq!(
            versus_card_area(4),
            Area {
                x: 80.0 + 372.0,
                y: 170.0 + 382.0,
                w: 352.0,
                h: 362.0
            }
        );
        let details = Area {
            x: 1210.0,
            y: 170.0,
            w: 630.0,
            h: 744.0,
        };
        assert_eq!(
            versus_action_area(details, 0, 2),
            Area {
                x: 1250.0,
                y: 170.0 + 744.0 - 24.0 - 222.0,
                w: 550.0,
                h: 101.0
            }
        );
        assert_eq!(
            versus_action_area(details, 1, 2).y,
            170.0 + 744.0 - 24.0 - 111.0
        );
    }

    #[test]
    fn the_services_follow_what_is_installed() {
        assert!(services_allowed(false, false));
        assert!(!services_allowed(true, false));
        assert!(!services_allowed(false, true));
        assert_eq!(
            services_mask(false, false, false),
            service_flag::ONLINE
                | service_flag::CHALLENGES
                | service_flag::ROMM
                | service_flag::SCRAPER
        );
        assert_eq!(
            services_mask(true, true, true),
            service_flag::ONLINE
                | service_flag::CHALLENGES
                | service_flag::ACHIEVEMENTS
                | service_flag::NETPLAY
                | service_flag::ROMM
                | service_flag::SCRAPER
        );
        assert_eq!(
            services_mask(true, true, false),
            service_flag::ONLINE
                | service_flag::CHALLENGES
                | service_flag::ACHIEVEMENTS
                | service_flag::ROMM
                | service_flag::SCRAPER
        );
    }

    #[test]
    fn the_main_menu_marker_has_the_two_accounts() {
        assert_eq!(main_menu_marker(false, false, false, b"Ann"), b"");
        assert_eq!(main_menu_marker(true, false, false, b"Ann"), b"o");
        assert_eq!(main_menu_marker(false, true, false, b"Ann"), b"");
        assert_eq!(main_menu_marker(false, true, true, b"Ann"), b"Ann");
        assert_eq!(main_menu_marker(true, true, true, b"Ann"), b"oAnn");
        assert_eq!(main_menu_marker(true, true, true, b""), b"o");
    }
}
