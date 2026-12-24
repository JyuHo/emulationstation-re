//! The platforms of the systems, and their numbers at the services. The texts that these functions give are constants.

use crate::text::Text;
use es_utils::platform_services::{self as services, Service};
use es_utils::platforms::{self, ARCADE_SYSTEMS};

#[repr(C)]
pub struct ArcadeSystem {
    number: u16,
    short_name: Text,
    name: Text,
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_platform_from_name(name: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    platforms::from_name(unsafe { name.get() })
}

#[no_mangle]
pub extern "C" fn es_platform_name(platform: u32) -> Text {
    platforms::name(platform).as_bytes().into()
}

/// An empty text if the service does not know the platform. `service` is a `PlatformIds::Service`.
#[no_mangle]
pub extern "C" fn es_platform_numbers(service: i32, platform: u32) -> Text {
    let service = match service {
        0 => Service::Igdb,
        1 => Service::HfsDb,
        2 => Service::GamesDb,
        _ => Service::ScreenScraper,
    };
    let numbers = services::numbers(service, platform);
    numbers.unwrap_or_default().as_bytes().into()
}

/// 0 if there is none
#[no_mangle]
pub extern "C" fn es_platform_console(platform: u32) -> i32 {
    services::console(platform).unwrap_or_default()
}

#[no_mangle]
pub extern "C" fn es_console_uses_md5(console: i32) -> bool {
    services::uses_md5(console)
}

#[no_mangle]
pub extern "C" fn es_hfsdb_is_home_system(system: i32) -> bool {
    services::is_home_system(system)
}

/// False if there are not so many of them
///
/// # Safety
/// `system` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_system(index: usize, system: *mut ArcadeSystem) -> bool {
    let Some((number, short_name, name)) = ARCADE_SYSTEMS.get(index) else {
        return false;
    };
    let found = ArcadeSystem {
        number: *number,
        short_name: short_name.as_bytes().into(),
        name: name.as_bytes().into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { system.write(found) };
    true
}
