//! The menu to quit, and the quick one, that has it at its end.

use super::{entry, group, own, Action, Entry};
use crate::settings_page::tr;

pub mod fact {
    //! What is true when the menu opens.

    /// Opened from the systems, with more entries.
    pub const QUICK: u32 = 1 << 0;
    /// A song with a name is played.
    pub const SONG: u32 = 1 << 1;
    /// The manual of the machine can be shown.
    pub const MANUAL: u32 = 1 << 2;
    /// ES is not the whole session.
    pub const CAN_EXIT: u32 = 1 << 3;
    pub const CAN_SUSPEND: u32 = 1 << 4;
}
use fact::*;

pub const ENTRIES: &[Entry] = &[
    group(tr("QUICK ACCESS")).when(QUICK),
    own(Action::Song).when(QUICK | SONG),
    entry(tr("LAUNCH SCREENSAVER"), Action::Screensaver)
        .icon("iconScraper")
        .when(QUICK),
    entry(tr("VIEW USER MANUAL"), Action::UserManual)
        .icon("iconManual")
        .when(QUICK | MANUAL),
    group(tr("QUIT")).when(QUICK),
    entry(tr("RESTART EMULATIONSTATION"), Action::Restart)
        .icon("iconRestart")
        .asks(tr("REALLY RESTART EMULATIONSTATION?"))
        .when(CAN_EXIT),
    entry(tr("QUIT EMULATIONSTATION"), Action::Exit)
        .icon("iconQuit")
        .asks(tr("REALLY QUIT?"))
        .when(CAN_EXIT),
    entry(tr("RESTART SYSTEM"), Action::Reboot)
        .icon("iconRestart")
        .asks(tr("REALLY RESTART?")),
    entry(tr("SUSPEND SYSTEM"), Action::Suspend)
        .icon("iconFastShutdown")
        .asks(tr("REALLY SUSPEND ?"))
        .when(CAN_SUSPEND),
    entry(tr("SHUTDOWN SYSTEM"), Action::Shutdown)
        .icon("iconShutdown")
        .asks(tr("REALLY SHUTDOWN?")),
    entry(tr("FAST SHUTDOWN SYSTEM"), Action::FastShutdown)
        .icon("iconFastShutdown")
        .about(tr("Shutdown without saving metadata."))
        .asks(tr("REALLY SHUTDOWN WITHOUT SAVING METADATA?")),
];
