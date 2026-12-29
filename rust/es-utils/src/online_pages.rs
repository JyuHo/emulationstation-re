//! The pages of ES-ONLINE: avatars and colours of the profiles, the filters of genres, the home, the
//! profile, the key and the states of the services.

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
