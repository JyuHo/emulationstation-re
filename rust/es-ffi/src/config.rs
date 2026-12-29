//! The configuration of the system.

use crate::settings::{to_path, Saved};
use crate::text::{sink, Append, Text};
use es_utils::config;
use std::ffi::c_void;
use std::sync::{Mutex, MutexGuard, PoisonError};

/// The threads of ES share it.
pub struct Config(Mutex<config::Config>);

impl Config {
    fn lock(&self) -> MutexGuard<'_, config::Config> {
        self.0.lock().unwrap_or_else(PoisonError::into_inner)
    }
}

/// `is_read` tells if the file could be read. Without it, nothing has a value yet.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_config_open(file: Text, is_read: &mut bool) -> Box<Config> {
    // SAFETY: guaranteed by the caller
    let (config, result) = config::Config::open(to_path(unsafe { file.get() }));
    *is_read = result.is_ok();
    Box::new(Config(Mutex::new(config)))
}

#[no_mangle]
pub extern "C" fn es_config_close(config: Option<Box<Config>>) {
    drop(config);
}

/// Nothing if it has no value.
///
/// # Safety
/// The key is valid, and `append` accepts `out`. It does not use the configuration.
#[no_mangle]
pub unsafe extern "C" fn es_config_get(
    config: &Config,
    key: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key, mut out) = unsafe { (key.get(), sink(out, append)) };
    out(config.lock().get(key));
}

/// False if it had this value.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_config_set(config: &Config, key: Text, value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (key, value) = unsafe { (key.get(), value.get()) };
    config.lock().set(key, value)
}

/// Gives the keys of the file that start so, in order.
///
/// # Safety
/// The text is valid, and `add` accepts `out`. It does not use the configuration.
#[no_mangle]
pub unsafe extern "C" fn es_config_keys(
    config: &Config,
    start: Text,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (start, out) = unsafe { (start.get(), sink(out, add)) };
    config.lock().keys(start).for_each(out);
}

/// Writes the values that changed. The file must exist.
#[no_mangle]
pub extern "C" fn es_config_save(config: &Config) -> Saved {
    config.lock().save().into()
}
