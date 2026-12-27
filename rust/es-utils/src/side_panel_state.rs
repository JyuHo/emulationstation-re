//! What the panel shown over a game does with the buttons, and what it says.

use crate::settings_page::{tr, Label};
use crate::side_panel::{Content, Layout, Page};
use crate::side_panel_drawing::State;

/// The saves that are seen at the same time.
pub const SEEN_SAVES: i32 = 6;
const VOLUME_STEP: i32 = 5;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Row {
    Volume,
    SaveStates,
    Shortcuts,
    Quit,
    Resume,
}

/// What a button means here. The hotkey is only useful with "start": they quit the game.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Key {
    Up,
    Down,
    Left,
    Right,
    Accept,
    Delete,
    Back,
    QuitGame,
    Other,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Effect {
    Nothing,
    /// The value is the new volume.
    Volume,
    Quit,
    /// The value is the place of the save.
    LoadState,
    DeleteState,
    CreateState,
    /// The emulator makes the save itself, when it gets its own buttons: the game runs until then. The value is 0 when
    /// the player gives up.
    WaitForSave,
}

/// What the program does after a button.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Answer {
    pub effect: Effect,
    pub value: i32,
    pub closes: bool,
    /// The button had a meaning.
    pub is_used: bool,
}

const USED: Answer = Answer {
    effect: Effect::Nothing,
    value: 0,
    closes: false,
    is_used: true,
};

const fn then(effect: Effect, value: i32) -> Answer {
    Answer {
        effect,
        value,
        ..USED
    }
}

const fn closing(effect: Effect, value: i32) -> Answer {
    Answer {
        closes: true,
        ..then(effect, value)
    }
}

/// What the game allows.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Options {
    pub has_volume: bool,
    pub has_saves: bool,
    /// ES can make a save.
    pub can_save: bool,
    /// The emulator can, with its own buttons.
    pub can_ask_save: bool,
}

/// What a row of the page of the saves is.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Save {
    None,
    New,
    At(i32),
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Panel {
    pub options: Options,
    pub volume: i32,
    /// The volume when the sound comes back.
    pub last_volume: i32,
    pub page: Page,
    pub row: i32,
    /// The saves that there are, without the row that makes a new one.
    pub saves: i32,
    pub save_row: i32,
    pub first_save: i32,
    pub first_shortcut: i32,
    pub seen_shortcuts: i32,
    pub is_waiting: bool,
    /// The panel asks if the save is to be deleted.
    pub is_deleting: bool,
}

const fn around(place: i32, step: i32, count: i32) -> i32 {
    (place + step).rem_euclid(count)
}

impl Panel {
    pub fn new(options: Options, volume: i32, saves: i32) -> Self {
        let volume = volume.clamp(0, 100);
        Self {
            options,
            volume,
            last_volume: if volume > 0 { volume } else { 50 },
            saves,
            ..Self::default()
        }
    }

    pub fn rows(&self) -> impl Iterator<Item = Row> {
        let options = self.options;
        let all = [
            (Row::Volume, options.has_volume),
            (Row::SaveStates, options.has_saves),
            (Row::Shortcuts, true),
            (Row::Quit, true),
            (Row::Resume, true),
        ];
        all.into_iter().filter(|row| row.1).map(|row| row.0)
    }

    fn row_count(&self) -> i32 {
        self.rows().count() as i32
    }

    /// Counted from the first one, or -1.
    pub fn place(&self, row: Row) -> i32 {
        self.rows()
            .position(|other| other == row)
            .map_or(-1, |at| at as i32)
    }

    fn has_new_save(&self) -> bool {
        self.options.can_save || self.options.can_ask_save
    }

    fn save_items(&self) -> i32 {
        self.saves + i32::from(self.has_new_save())
    }

    fn save_at(&self, item: i32) -> Save {
        let at = item - i32::from(self.has_new_save());
        match at {
            -1 if self.has_new_save() => Save::New,
            _ if (0..self.saves).contains(&at) => Save::At(at),
            _ => Save::None,
        }
    }

    /// What the row `seen` shows, from the first one that is seen.
    pub fn seen_save(&self, seen: i32) -> Save {
        self.save_at(self.first_save + seen)
    }

    /// The selected save stays among the ones that are seen.
    fn follow(&mut self) {
        self.row = self.row.clamp(0, self.row_count() - 1);
        let items = self.save_items();
        self.save_row = self.save_row.clamp(0, (items - 1).max(0));
        let first = self.first_save.min(self.save_row);
        self.first_save = first.max(self.save_row - SEEN_SAVES + 1);
    }

    /// The saves were read again.
    pub fn set_saves(&mut self, saves: i32, has_saves: bool) {
        self.saves = saves;
        self.options.has_saves = has_saves;
        if self.page == Page::SaveStates && !has_saves {
            self.page = Page::Main;
        }
        self.follow();
    }

    /// The emulator made its save: the first one is selected.
    pub fn saved(&mut self, saves: i32, has_saves: bool) {
        self.is_waiting = false;
        self.set_saves(saves, has_saves);
        self.page = Page::SaveStates;
        self.save_row = i32::from(saves > 0);
        self.first_save = 0;
        self.follow();
    }

    pub fn press(&mut self, key: Key) -> Answer {
        let answer = if key == Key::QuitGame {
            closing(Effect::Quit, 0)
        } else if self.is_waiting {
            self.press_while_waiting(key)
        } else {
            match self.page {
                Page::Main => self.press_on_main(key),
                Page::SaveStates if self.is_deleting => self.press_on_question(key),
                Page::SaveStates => self.press_on_saves(key),
                Page::Shortcuts => self.press_on_shortcuts(key),
            }
        };
        self.follow();
        answer
    }

    fn press_while_waiting(&mut self, key: Key) -> Answer {
        if key != Key::Back {
            return USED;
        }
        self.is_waiting = false;
        then(Effect::WaitForSave, 0)
    }

    fn press_on_main(&mut self, key: Key) -> Answer {
        match key {
            Key::Up => self.row = around(self.row, -1, self.row_count()),
            Key::Down => self.row = around(self.row, 1, self.row_count()),
            Key::Left => return self.move_volume(-VOLUME_STEP),
            Key::Right => return self.move_volume(VOLUME_STEP),
            Key::Accept => return self.open_row(),
            Key::Back => return closing(Effect::Nothing, 0),
            _ => return NOT_USED,
        }
        USED
    }

    fn selected_row(&self) -> Row {
        self.rows().nth(self.row as usize).unwrap_or(Row::Resume)
    }

    fn move_volume(&mut self, step: i32) -> Answer {
        if self.selected_row() != Row::Volume {
            return USED;
        }
        self.volume = (self.volume + step).clamp(0, 100);
        if self.volume > 0 {
            self.last_volume = self.volume;
        }
        then(Effect::Volume, self.volume)
    }

    fn open_row(&mut self) -> Answer {
        match self.selected_row() {
            Row::Volume => {
                self.volume = if self.volume > 0 { 0 } else { self.last_volume };
                return then(Effect::Volume, self.volume);
            }
            Row::SaveStates => {
                self.page = Page::SaveStates;
                self.save_row = 0;
            }
            Row::Shortcuts => {
                self.page = Page::Shortcuts;
                self.first_shortcut = 0;
            }
            Row::Quit => return closing(Effect::Quit, 0),
            Row::Resume => return closing(Effect::Nothing, 0),
        }
        USED
    }

    fn press_on_saves(&mut self, key: Key) -> Answer {
        let items = self.save_items().max(1);
        match key {
            Key::Up => self.save_row = around(self.save_row, -1, items),
            Key::Down => self.save_row = around(self.save_row, 1, items),
            Key::Accept => return self.open_save(),
            Key::Delete => self.is_deleting = matches!(self.save_at(self.save_row), Save::At(_)),
            Key::Back => self.page = Page::Main,
            _ => return NOT_USED,
        }
        USED
    }

    fn open_save(&mut self) -> Answer {
        match self.save_at(self.save_row) {
            Save::None => USED,
            Save::At(at) => closing(Effect::LoadState, at),
            Save::New if self.options.can_save => closing(Effect::CreateState, 0),
            Save::New => {
                self.is_waiting = true;
                then(Effect::WaitForSave, 1)
            }
        }
    }

    fn press_on_question(&mut self, key: Key) -> Answer {
        if key != Key::Accept && key != Key::Back {
            return USED;
        }
        self.is_deleting = false;
        match self.save_at(self.save_row) {
            Save::At(at) if key == Key::Accept => then(Effect::DeleteState, at),
            _ => USED,
        }
    }

    fn press_on_shortcuts(&mut self, key: Key) -> Answer {
        let last = (SHORTCUTS.len() as i32 - self.seen_shortcuts).max(0);
        match key {
            Key::Up => self.first_shortcut = (self.first_shortcut - 1).max(0),
            Key::Down => self.first_shortcut = (self.first_shortcut + 1).min(last),
            Key::Back => self.page = Page::Main,
            _ => return NOT_USED,
        }
        USED
    }

    pub fn words(&self) -> Words {
        if self.is_waiting {
            return WAITING;
        }
        match self.page {
            Page::Main if self.options.has_volume => MAIN,
            Page::Main => MAIN_WITHOUT_VOLUME,
            Page::Shortcuts => ON_SHORTCUTS,
            Page::SaveStates if self.is_deleting => DELETING,
            Page::SaveStates => ON_SAVES,
        }
    }

    /// The buttons that ES shows at the bottom of the screen.
    pub fn help(&self) -> &'static [Help] {
        match self.page {
            Page::Main if self.options.has_volume => HELP_ON_MAIN,
            Page::Main => HELP_WITHOUT_VOLUME,
            Page::Shortcuts => HELP_ON_SHORTCUTS,
            Page::SaveStates if self.is_waiting => HELP_WHILE_WAITING,
            Page::SaveStates => HELP_ON_SAVES,
        }
    }

    /// What the layout of the panel needs to know. The rest is the size of the screen and of the fonts.
    pub fn fill_content(&self, content: &mut Content) {
        content.page = self.page;
        content.hint_lines = self.words().hint.text.lines().count() as i32;
        content.rows = match self.page {
            Page::SaveStates => self.save_items().clamp(3, SEEN_SAVES),
            _ => self.row_count(),
        };
        content.shortcuts = SHORTCUTS.len() as i32;
        content.first_shortcut = self.first_shortcut;
    }

    pub fn follow_layout(&mut self, layout: &Layout) {
        self.first_shortcut = layout.first_shortcut;
        self.seen_shortcuts = layout.seen_shortcuts;
    }

    /// What is drawn needs. The rest is the colors and the memory.
    pub fn fill_state(&self, state: &mut State) {
        let items = self.save_items();
        state.page = self.page;
        state.volume = self.volume;
        state.volume_row = self.place(Row::Volume);
        state.saves = items.min(SEEN_SAVES);
        state.has_new_save = self.seen_save(0) == Save::New;
        state.is_deleting = self.is_deleting;
        state.selected_row = match self.page {
            Page::Main => self.row,
            Page::SaveStates if items > 0 => self.save_row - self.first_save,
            _ => -1,
        };
    }
}

const NOT_USED: Answer = Answer {
    is_used: false,
    ..USED
};

/// The top and the bottom of the panel.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Words {
    pub title: Label,
    pub hint: Label,
    pub is_warning: bool,
}

const fn words(title: Label, hint: Label) -> Words {
    Words {
        title,
        hint,
        is_warning: false,
    }
}

const MAIN: Words = words(
    tr("CONTROL CENTER"),
    tr("UP/DOWN  NAVIGATE\nLEFT/RIGHT  VOLUME\nA  SELECT   B  RESUME"),
);
const MAIN_WITHOUT_VOLUME: Words = words(
    tr("CONTROL CENTER"),
    tr("UP/DOWN  NAVIGATE\nA  SELECT   B  RESUME"),
);
const ON_SHORTCUTS: Words = words(tr("SHORTCUTS"), tr("UP/DOWN  SCROLL\nB  BACK"));
const ON_SAVES: Words = words(
    tr("SAVE STATES"),
    tr("UP/DOWN  SELECT\nA  LOAD/CREATE\nY  DELETE   B  BACK"),
);
const WAITING: Words = words(tr("SAVE STATE"), tr("PRESS HOTKEY + Y TO SAVE\nB  CANCEL"));
const DELETING: Words = Words {
    is_warning: true,
    ..words(tr("DELETE SAVE STATE?"), tr("A  DELETE   B  CANCEL"))
};

/// The name of a button, and what it does.
pub type Help = (&'static str, Label);

const HELP_ON_MAIN: &[Help] = &[
    ("up/down", tr("NAVIGATE")),
    ("left/right", tr("VOLUME")),
    ("a", tr("SELECT")),
    ("b", tr("RESUME")),
];
const HELP_WITHOUT_VOLUME: &[Help] = &[
    ("up/down", tr("NAVIGATE")),
    ("a", tr("SELECT")),
    ("b", tr("RESUME")),
];
const HELP_ON_SHORTCUTS: &[Help] = &[("b", tr("BACK"))];
const HELP_WHILE_WAITING: &[Help] = &[("b", tr("CANCEL"))];
const HELP_ON_SAVES: &[Help] = &[
    ("up/down", tr("SELECT")),
    ("a", tr("LOAD STATE")),
    ("y", tr("DELETE")),
    ("b", tr("BACK")),
];

/// The picture of a button: a file, or the name of a button whose picture depends on the pad.
const HOTKEY: &str = ":/help/button_hotkey.svg";

/// What the emulators do when several buttons are held: their generators write the same ones.
pub const SHORTCUTS: &[(Label, &[&str])] = &[
    (tr("CONTROL CENTER"), &[HOTKEY, ":/help/button_select.svg"]),
    (tr("QUIT GAME"), &[HOTKEY, ":/help/button_start.svg"]),
    (tr("MENU / PAUSE"), &[HOTKEY, "b"]),
    (tr("RESET GAME"), &[HOTKEY, "a"]),
    (tr("LOAD STATE"), &[HOTKEY, "x"]),
    (tr("SAVE STATE"), &[HOTKEY, "y"]),
    (tr("STATE SLOT"), &[HOTKEY, ":/help/dpad_updown.svg"]),
    (tr("REWIND"), &[HOTKEY, ":/help/dpad_left.svg"]),
    (tr("FAST FORWARD"), &[HOTKEY, ":/help/dpad_right.svg"]),
    (tr("SCREENSHOT"), &[HOTKEY, ":/help/button_l.svg"]),
    (
        tr("SHADERS"),
        &[HOTKEY, ":/help/button_lt.svg", ":/help/button_rt.svg"],
    ),
];

#[cfg(test)]
mod tests {
    use super::*;

    const ALL: Options = Options {
        has_volume: true,
        has_saves: true,
        can_save: false,
        can_ask_save: true,
    };

    fn press(panel: &mut Panel, keys: &[Key]) -> Answer {
        let mut answer = USED;
        for key in keys {
            answer = panel.press(*key);
        }
        answer
    }

    fn on_saves(options: Options, saves: i32) -> Panel {
        let mut panel = Panel::new(options, 50, saves);
        press(&mut panel, &[Key::Down, Key::Accept]);
        assert_eq!(panel.page, Page::SaveStates);
        panel
    }

    #[test]
    fn the_sound_comes_back_at_its_volume() {
        let mut panel = Panel::new(ALL, 98, 0);
        assert_eq!(panel.press(Key::Right), then(Effect::Volume, 100));
        assert_eq!(panel.press(Key::Left), then(Effect::Volume, 95));
        assert_eq!(panel.press(Key::Accept), then(Effect::Volume, 0));
        assert_eq!(panel.press(Key::Accept), then(Effect::Volume, 95));
        press(&mut panel, &[Key::Down]);
        assert_eq!(panel.press(Key::Left), USED);
        assert_eq!(Panel::new(ALL, 0, 0).press(Key::Accept).value, 50);
    }

    #[test]
    fn the_rows_go_around() {
        let mut panel = Panel::new(Options::default(), 50, 0);
        assert_eq!(panel.rows().count(), 3);
        assert_eq!(panel.press(Key::Up), USED);
        assert_eq!(panel.press(Key::Accept), closing(Effect::Nothing, 0));
        press(&mut panel, &[Key::Up]);
        assert_eq!(panel.press(Key::Accept), closing(Effect::Quit, 0));
        assert_eq!(panel.press(Key::Delete), NOT_USED);
    }

    #[test]
    fn the_selected_save_is_seen() {
        let mut panel = on_saves(ALL, 9);
        assert_eq!(panel.seen_save(0), Save::New);
        press(&mut panel, &[Key::Up]);
        assert_eq!((panel.save_row, panel.first_save), (9, 4));
        assert_eq!(panel.seen_save(5), Save::At(8));
        assert_eq!(panel.press(Key::Accept), closing(Effect::LoadState, 8));
        press(&mut panel, &[Key::Down]);
        assert_eq!((panel.save_row, panel.first_save), (0, 0));
    }

    #[test]
    fn a_save_is_deleted_after_a_question() {
        let mut panel = on_saves(ALL, 2);
        press(&mut panel, &[Key::Delete]);
        assert!(!panel.is_deleting);
        press(&mut panel, &[Key::Up, Key::Delete]);
        assert!(panel.words().is_warning);
        press(&mut panel, &[Key::Down, Key::Back]);
        assert_eq!((panel.is_deleting, panel.save_row), (false, 2));
        press(&mut panel, &[Key::Delete]);
        assert_eq!(panel.press(Key::Accept), then(Effect::DeleteState, 1));
        panel.set_saves(1, true);
        assert_eq!(panel.save_row, 1);
        panel.set_saves(0, false);
        assert_eq!(panel.page, Page::Main);
    }

    #[test]
    fn the_emulator_makes_the_save() {
        let mut panel = on_saves(ALL, 0);
        assert_eq!(panel.press(Key::Accept), then(Effect::WaitForSave, 1));
        assert_eq!(panel.press(Key::Accept), USED);
        assert_eq!(panel.press(Key::Back), then(Effect::WaitForSave, 0));
        press(&mut panel, &[Key::Accept]);
        panel.saved(1, true);
        assert_eq!((panel.is_waiting, panel.save_row), (false, 1));

        let options = Options {
            can_save: true,
            ..ALL
        };
        let mut panel = on_saves(options, 0);
        assert_eq!(panel.press(Key::Accept), closing(Effect::CreateState, 0));
    }

    #[test]
    fn a_page_without_saves_has_no_selected_row() {
        let options = Options {
            can_ask_save: false,
            ..ALL
        };
        let mut panel = on_saves(options, 0);
        for key in [Key::Up, Key::Down, Key::Accept, Key::Delete] {
            assert_eq!(panel.press(key), USED);
        }
        assert_eq!(panel.seen_save(0), Save::None);
        assert_eq!((panel.save_row, panel.is_deleting), (0, false));
    }

    #[test]
    fn the_shortcuts_scroll_to_the_last_one() {
        let mut panel = Panel::new(ALL, 50, 0);
        press(&mut panel, &[Key::Down, Key::Down, Key::Accept]);
        panel.seen_shortcuts = SHORTCUTS.len() as i32 - 2;
        press(&mut panel, &[Key::Down; 5]);
        assert_eq!(panel.first_shortcut, 2);
        assert_eq!(panel.press(Key::Left), NOT_USED);
        press(&mut panel, &[Key::Back]);
        assert_eq!((panel.page, panel.row), (Page::Main, 2));
    }
}
