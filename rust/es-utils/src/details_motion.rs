//! How the details of a game come and go: the storyboards of the theme, or a fade.

/// The storyboards for the details. The numbers are those of `EsStory` in `es_rust_details_motion.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Story {
    None,
    Activate,
    ActivateNext,
    ActivatePrevious,
    Deactivate,
    DeactivateNext,
    DeactivatePrevious,
    Open,
    /// The one that a theme gives without a name
    Unnamed,
}

/// Those that a component has.
#[derive(Clone, Copy, Default)]
#[repr(C)]
pub struct Stories {
    pub activate: bool,
    pub activate_next: bool,
    pub activate_previous: bool,
    pub deactivate: bool,
    pub deactivate_next: bool,
    pub deactivate_previous: bool,
    pub open: bool,
    pub unnamed: bool,
    /// The one without a name is already the one of the component.
    pub is_unnamed_chosen: bool,
}

impl Stories {
    pub fn has_activation(&self) -> bool {
        self.activate || self.activate_next || self.activate_previous
    }

    pub fn has_deactivation(&self) -> bool {
        self.deactivate || self.deactivate_next || self.deactivate_previous
    }

    /// The one to play when the game comes, or goes. `by`: the rows between this game and the last one, 0 when the list
    /// did not move.
    pub fn choose(&self, comes: bool, by: i32) -> Story {
        let choices = if by == 0 {
            [
                (self.open && comes, Story::Open),
                (
                    self.unnamed && !self.is_unnamed_chosen && comes,
                    Story::Unnamed,
                ),
                (self.activate && comes, Story::Activate),
            ]
        } else if comes {
            [
                (self.activate_next && by > 0, Story::ActivateNext),
                (self.activate_previous && by < 0, Story::ActivatePrevious),
                (self.activate, Story::Activate),
            ]
        } else {
            [
                (self.deactivate_next && by > 0, Story::DeactivateNext),
                (
                    self.deactivate_previous && by < 0,
                    Story::DeactivatePrevious,
                ),
                (self.deactivate, Story::Deactivate),
            ]
        };
        let chosen = choices.into_iter().find(|(is_possible, _)| *is_possible);
        chosen.map_or(Story::None, |(_, story)| story)
    }
}

/// What the details do after a change.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Change {
    /// The storyboards of the new game start.
    pub starts_stories: bool,
    /// All is hidden at once.
    pub clears: bool,
    /// The details come or go.
    pub moves: bool,
}

/// `is_shown`: the details were there before. `is_only_media`: the game is the same, one of its pictures changed.
pub fn change(is_shown: bool, has_game: bool, is_clearing: bool, is_only_media: bool) -> Change {
    let clears = !has_game && is_clearing;
    Change {
        starts_stories: has_game && !is_clearing && !is_only_media,
        clears,
        moves: !clears && has_game != is_shown,
    }
}

/// How a component comes or goes.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Motion {
    Fade,
    /// Its storyboard hides it.
    Story,
    /// At once
    Hide,
}

/// `is_replaced`: the details of another game are already there.
pub fn motion(stories: &Stories, comes: bool, is_replaced: bool) -> Motion {
    if comes || !is_replaced {
        Motion::Fade
    } else if stories.has_deactivation() {
        Motion::Story
    } else if stories.has_activation() {
        Motion::Fade
    } else {
        Motion::Hide
    }
}

/// In milliseconds.
pub fn fade_time(comes: bool, is_replaced: bool) -> i32 {
    if !comes && is_replaced {
        500
    } else {
        250
    }
}

/// What the selection of a game does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Selected {
    /// The same details show another game.
    Update,
    /// The game is already there.
    Keep,
    /// Other details come while these ones go.
    Replace,
}

/// `has_activation`: a storyboard shows the details when the list moves.
pub fn select(has_activation: bool, has_game: bool, by: i32, is_same: bool) -> Selected {
    if !has_activation || !has_game || by == 0 {
        Selected::Update
    } else if is_same {
        Selected::Keep
    } else {
        Selected::Replace
    }
}

/// The details of an old game are deleted when nothing moves any more, or when there are too many of them. `newer`: how
/// many went after these ones.
pub fn is_over(is_moving: bool, newer: usize) -> bool {
    const MOST: usize = 4;
    !is_moving || newer >= MOST
}

#[cfg(test)]
mod tests {
    use super::*;

    const ALL: Stories = Stories {
        activate: true,
        activate_next: true,
        activate_previous: true,
        deactivate: true,
        deactivate_next: true,
        deactivate_previous: true,
        open: true,
        unnamed: true,
        is_unnamed_chosen: false,
    };

    #[test]
    fn stories_follow_the_way_of_the_list() {
        assert_eq!(ALL.choose(true, 1), Story::ActivateNext);
        assert_eq!(ALL.choose(true, -3), Story::ActivatePrevious);
        assert_eq!(ALL.choose(false, 1), Story::DeactivateNext);
        assert_eq!(ALL.choose(true, 0), Story::Open);
        assert_eq!(ALL.choose(false, 0), Story::None);
        let simple = Stories {
            activate: true,
            ..Stories::default()
        };
        assert_eq!(simple.choose(true, 1), Story::Activate);
        assert_eq!(simple.choose(true, 0), Story::Activate);
        assert_eq!(simple.choose(false, 1), Story::None);
    }

    #[test]
    fn details_only_move_when_they_come_or_go() {
        assert!(change(false, true, false, false).moves);
        assert!(!change(true, true, false, false).moves);
        let cleared = change(true, false, true, false);
        assert!(cleared.clears && !cleared.moves);
        assert!(!change(true, true, false, true).starts_stories);
    }

    #[test]
    fn a_component_that_is_replaced_does_not_stay() {
        assert_eq!(motion(&ALL, false, true), Motion::Story);
        assert_eq!(motion(&Stories::default(), false, true), Motion::Hide);
        assert_eq!(motion(&Stories::default(), false, false), Motion::Fade);
        assert_eq!(motion(&ALL, true, false), Motion::Fade);
        assert_eq!((fade_time(false, true), fade_time(true, false)), (500, 250));
    }

    #[test]
    fn the_same_game_is_not_shown_twice() {
        assert_eq!(select(true, true, 1, false), Selected::Replace);
        assert_eq!(select(true, true, 1, true), Selected::Keep);
        assert_eq!(select(true, true, 0, true), Selected::Update);
        assert_eq!(select(false, true, 1, false), Selected::Update);
        assert!(is_over(false, 0) && !is_over(true, 3) && is_over(true, 4));
    }
}
