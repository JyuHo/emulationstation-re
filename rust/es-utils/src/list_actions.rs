//! What the buttons, the themes and the help bar do in the lists of the games.

/// The numbers are those of `EsGameListAction` in `es_rust_game_list.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Action {
    /// The input is for another component.
    None,
    /// The input is for the list, but it does nothing.
    Nothing,
    Back,
    Launch,
    Search,
    ListOptions,
    GameOptions,
    SaveStates,
    FilterFavorites,
    Random,
    Video,
    Manual,
    Map,
    Medias,
    Achievements,
    Favorite,
    NextSystem,
    PreviousSystem,
    NextLetter,
    PreviousLetter,
}

/// The buttons that do another thing when they are held.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Button {
    Ok,
    Select,
    Y,
    X,
}

#[derive(Clone, Copy)]
#[repr(C)]
pub struct State {
    /// The settings `GameOptionsAtNorth`, `QuickSystemSelect` and `QuickJumpLetter`
    pub options_at_north: bool,
    pub quick_system: bool,
    pub quick_letter: bool,
    pub is_kid: bool,
    /// The selected game can have saved states.
    pub has_saves: bool,
    /// The list is not the one of the tools.
    pub is_of_games: bool,
    /// The list was opened over another view.
    pub is_popup: bool,
}

/// The directions and the other buttons that are pressed. One can be several of them.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Keys {
    /// One of those of [`Button`]
    pub is_button: bool,
    pub is_released: bool,
    pub l3: bool,
    pub back: bool,
    /// The buttons of the next and of the previous system
    pub next: bool,
    pub previous: bool,
    pub l2: bool,
    pub r2: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum PromptButton {
    LeftRight,
    UpDown,
    Back,
    Ok,
    Select,
    X,
    Y,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum PromptText {
    None,
    System,
    Choose,
    Back,
    SaveStatesHold,
    GameOptionsHold,
    Options,
    GameOptions,
    SaveStates,
    Favorite,
    Search,
    Random,
}

/// An entry of the help bar.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Prompt {
    pub button: PromptButton,
    /// The second one is for the button when it is held.
    pub text: PromptText,
    pub held: PromptText,
    /// Of a click
    pub action: Action,
}

/// The action that a theme names.
pub fn named(name: &[u8]) -> Action {
    match name {
        b"back" => Action::Back,
        b"options" => Action::ListOptions,
        b"gameoptions" => Action::GameOptions,
        b"launch" => Action::Launch,
        b"search" => Action::Search,
        b"savestates" => Action::SaveStates,
        b"favorite" => Action::FilterFavorites,
        b"random" => Action::Random,
        b"video" => Action::Video,
        b"manual" => Action::Manual,
        b"map" => Action::Map,
        b"medias" => Action::Medias,
        b"cheevos" => Action::Achievements,
        _ => Action::None,
    }
}

impl State {
    /// The action of X, and the one of the long press on OK.
    fn north_and_hold(&self) -> (Action, Action) {
        if self.options_at_north {
            (Action::GameOptions, Action::SaveStates)
        } else {
            (Action::SaveStates, Action::GameOptions)
        }
    }

    pub fn pressed(&self, button: Button) -> Action {
        match button {
            Button::Ok => Action::Launch,
            Button::Select => Action::ListOptions,
            Button::Y => Action::Search,
            Button::X => self.north_and_hold().0,
        }
    }

    pub fn held(&self, button: Button) -> Action {
        match button {
            Button::Ok => self.north_and_hold().1,
            Button::Select => Action::FilterFavorites,
            Button::Y => Action::Random,
            Button::X if self.is_kid && self.has_saves => self.north_and_hold().0,
            Button::X if !self.is_kid && self.is_of_games => Action::Favorite,
            Button::X => Action::Nothing,
        }
    }

    pub fn moved(&self, keys: &Keys) -> Action {
        let turn = |action| {
            if self.is_popup {
                Action::Nothing
            } else {
                action
            }
        };
        if keys.is_button {
            Action::Nothing
        } else if keys.is_released {
            Action::None
        } else if keys.l3 {
            Action::SaveStates
        } else if keys.back {
            Action::Back
        } else if (self.quick_system && keys.next) || (!self.quick_letter && keys.r2) {
            turn(Action::NextSystem)
        } else if (self.quick_system && keys.previous) || (!self.quick_letter && keys.l2) {
            turn(Action::PreviousSystem)
        } else if self.quick_letter && keys.l2 {
            Action::PreviousLetter
        } else if self.quick_letter && keys.r2 {
            Action::NextLetter
        } else {
            Action::None
        }
    }

    /// The help bar. `is_left`: the systems are changed with left and right.
    pub fn prompts(&self, is_wide: bool, is_left: bool) -> Vec<Prompt> {
        use PromptText as Text;
        let prompt = |button, text, held, action| Prompt {
            button,
            text,
            held,
            action,
        };
        let mut prompts = Vec::new();
        if is_wide {
            if !self.is_popup && self.quick_system && is_left {
                prompts.push(prompt(
                    PromptButton::LeftRight,
                    Text::System,
                    Text::None,
                    Action::None,
                ));
            }
            prompts.push(prompt(
                PromptButton::UpDown,
                Text::Choose,
                Text::None,
                Action::None,
            ));
        }
        prompts.push(prompt(
            PromptButton::Back,
            Text::Back,
            Text::None,
            Action::Back,
        ));

        let (north, hold) = self.north_and_hold();
        let (north_text, hold_text) = if self.options_at_north {
            (Text::GameOptions, Text::SaveStatesHold)
        } else {
            (Text::SaveStates, Text::GameOptionsHold)
        };
        prompts.push(prompt(PromptButton::Ok, hold_text, Text::None, hold));
        if !self.is_kid {
            prompts.push(prompt(
                PromptButton::Select,
                Text::Options,
                Text::None,
                Action::ListOptions,
            ));
        }
        if self.has_saves {
            let held = if self.is_kid {
                Text::None
            } else {
                Text::Favorite
            };
            prompts.push(prompt(PromptButton::X, north_text, held, north));
        } else if !self.is_kid {
            prompts.push(prompt(
                PromptButton::X,
                Text::Favorite,
                Text::None,
                Action::None,
            ));
        }
        prompts.push(prompt(
            PromptButton::Y,
            Text::Search,
            Text::Random,
            Action::Search,
        ));
        prompts
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const STATE: State = State {
        options_at_north: false,
        quick_system: true,
        quick_letter: true,
        is_kid: false,
        has_saves: true,
        is_of_games: true,
        is_popup: false,
    };
    const KEYS: Keys = Keys {
        is_button: false,
        is_released: false,
        l3: false,
        back: false,
        next: false,
        previous: false,
        l2: false,
        r2: false,
    };

    #[test]
    fn the_north_button_and_the_long_press_are_swapped() {
        let north = State {
            options_at_north: true,
            ..STATE
        };
        assert_eq!(STATE.pressed(Button::X), Action::SaveStates);
        assert_eq!(STATE.held(Button::Ok), Action::GameOptions);
        assert_eq!(north.pressed(Button::X), Action::GameOptions);
        assert_eq!(north.held(Button::Ok), Action::SaveStates);
    }

    #[test]
    fn a_child_has_no_favorites() {
        let kid = State {
            is_kid: true,
            ..STATE
        };
        assert_eq!(STATE.held(Button::X), Action::Favorite);
        assert_eq!(kid.held(Button::X), Action::SaveStates);
        let prompts = kid.prompts(false, true);
        assert!(prompts.iter().all(|prompt| {
            prompt.held != PromptText::Favorite && prompt.button != PromptButton::Select
        }));
    }

    #[test]
    fn l2_and_r2_change_the_letter_or_the_system() {
        let keys = Keys { r2: true, ..KEYS };
        assert_eq!(STATE.moved(&keys), Action::NextLetter);
        let systems = State {
            quick_letter: false,
            ..STATE
        };
        assert_eq!(systems.moved(&keys), Action::NextSystem);
        let popup = State {
            is_popup: true,
            ..systems
        };
        assert_eq!(popup.moved(&keys), Action::Nothing);
        assert_eq!(STATE.moved(&KEYS), Action::None);
    }

    #[test]
    fn unknown_names_do_nothing() {
        assert_eq!(named(b"cheevos"), Action::Achievements);
        assert_eq!(named(b"Back"), Action::None);
    }
}
